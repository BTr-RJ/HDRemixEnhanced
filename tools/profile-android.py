"""Record and analyze a gameplay window on an Android device connected over ADB."""

import argparse
from bisect import bisect_right
from collections import defaultdict
import csv
import re
import shlex
import subprocess
import time
import uuid
from pathlib import Path


ANDROID_ROOT = Path(__file__).resolve().parents[1]
DEFAULT_ADB = ANDROID_ROOT / "out/toolchain/android-sdk/platform-tools/adb.exe"
DEFAULT_PACKAGE = "org.ssf2t.hdremix.dev"
GUEST_SWAP = "SSF2T::VdSwap"
FIGHT_STEP = "SSF2T::FightStep"
FRAME_BUDGET_MS = 1000 / 60
PENDING_TIMESTAMP = 2**63 - 1
GPU_PASSES = {
    "raster": "Rasterização",
    "transfers": "Transferências de render targets",
    "edram_dump": "Cópia para o eDRAM",
    "resolve": "Resolve",
    "gamma": "Gamma e saída do jogo",
    "other": "Outros comandos",
}


def write_frame_budget(directory, filename, boundaries, timed_stages, gpu_submissions):
    if len(boundaries) < 2:
        return
    timestamps = [stamp for _, stamp in boundaries]
    rows = []
    for previous, (frame, end) in zip(boundaries, boundaries[1:]):
        start = previous[1]
        duration = (end - start) / 1e6
        row = {
            "frame": frame, "start_boottime_ns": start, "interval_ms": duration,
            "budget_ms": FRAME_BUDGET_MS, "over_budget_ms": max(0, duration - FRAME_BUDGET_MS),
        }
        if gpu_submissions is not None:
            samples = gpu_submissions.get(frame, [])
            row["gpu_timed_submissions"] = len(samples)
            row["gpu_submission_spans_ms"] = sum(samples) / 1e6 if samples else None
            row["longest_gpu_submission_ms"] = max(samples) / 1e6 if samples else None
        row.update(dict.fromkeys(timed_stages, 0.0))
        rows.append(row)

    for stage, spans in timed_stages.items():
        for start, end in spans:
            first = max(0, bisect_right(timestamps, start) - 1)
            for index in range(first, len(rows)):
                if timestamps[index] >= end:
                    break
                overlap = min(end, timestamps[index + 1]) - max(start, timestamps[index])
                rows[index][stage] += max(0, overlap) / 1e6

    with (directory / filename).open("w", encoding="utf-8", newline="") as output:
        writer = csv.DictWriter(output, fieldnames=tuple(rows[0]))
        writer.writeheader()
        writer.writerows(rows)
    return rows


def collect(args):
    if args.seconds < 5:
        raise ValueError("Capture at least five seconds")

    def adb(*command):
        return subprocess.check_output([str(args.adb), *command])

    def read_presentations(layer):
        command = f"dumpsys SurfaceFlinger --latency {shlex.quote(layer)}"
        rows = adb("shell", command).decode().splitlines()
        frames = {}
        for row in rows[1:]:
            fields = row.split()
            if len(fields) != 3:
                continue
            desired, actual, ready = map(int, fields)
            if 0 < actual < PENDING_TIMESTAMP:
                frames[actual] = (desired, actual, ready)
        return int(rows[0]), frames

    def record_device_state(suffix):
        for service in ("display", "thermalservice", "battery"):
            (args.directory / f"{service}-{suffix}.txt").write_bytes(adb("shell", "dumpsys", service))

    layer_list = adb("shell", "dumpsys SurfaceFlinger --list").decode()
    layer = re.search(
        rf"(?:^|\{{)([^\n{{]*SurfaceView\[{re.escape(args.package)}/[^\n]*?\(BLAST\)#\d+)",
        layer_list, re.MULTILINE,
    )
    if not layer:
        raise RuntimeError("Start a fight and keep the Android SurfaceView visible.")
    layer_name = layer[1].strip()
    app_pid = int(adb("shell", "pidof", "-s", args.package).decode().strip())
    args.directory.mkdir(parents=True)
    (args.directory / "app-pid.txt").write_text(f"{app_pid}\n", encoding="ascii")
    for name, command in {
        "start.png": ("exec-out", "screencap", "-p"),
        "thermal-start.txt": ("shell", "dumpsys", "thermalservice"),
        "device.txt": ("shell", "getprop", "ro.product.model"),
    }.items():
        (args.directory / name).write_bytes(adb(*command))

    streaming_config = ""
    if args.seconds > 30:
        streaming_config = "write_into_file: true\nfile_write_period_ms: 5000\nflush_period_ms: 5000\n"
    diagnostic_events = ""
    if not args.lightweight:
        diagnostic_events = '''ftrace_events: "sched/sched_switch"
      ftrace_events: "sched/sched_waking"
      ftrace_events: "power/cpu_frequency"
      ftrace_events: "power/cpu_idle"
      ftrace_events: "power/gpu_frequency"
      atrace_categories: "gfx"'''
    config = f'''buffers {{ size_kb: 65536 fill_policy: RING_BUFFER }}
duration_ms: {args.seconds * 1000}
{streaming_config}
data_sources {{
  config {{
    name: "linux.ftrace"
    ftrace_config {{
      {diagnostic_events}
      atrace_apps: "{args.package}"
    }}
  }}
}}
data_sources {{ config {{ name: "linux.process_stats" process_stats_config {{ scan_all_processes_on_start: true }} }} }}
'''
    (args.directory / "capture.pbtxt").write_text(config, encoding="ascii")
    remote_trace = f"/data/misc/perfetto-traces/ssf2t-{uuid.uuid4().hex}.perfetto-trace"
    refresh_period_ns, previous_frames = read_presentations(layer_name)
    cutoff = max(previous_frames, default=0)
    frames = {}
    refresh_periods = {refresh_period_ns}
    refresh_changes = [(0.0, refresh_period_ns)]
    gap_count = 0
    snapshot_failures = 0
    record_device_state("start")
    start_time = time.monotonic()
    next_device_sample = start_time + 60
    with (args.directory / "perfetto-log.txt").open("wb") as log:
        with subprocess.Popen(
            [str(args.adb), "shell", "perfetto", "--txt", "-c", "-", "-o", remote_trace],
            stdin=subprocess.PIPE, stdout=log, stderr=subprocess.STDOUT,
        ) as trace:
            trace.stdin.write(config.encode("ascii"))
            trace.stdin.close()
            while trace.poll() is None:
                time.sleep(0.9)
                try:
                    refresh_period_ns, current_frames = read_presentations(layer_name)
                except subprocess.CalledProcessError:
                    snapshot_failures += 1
                    continue
                now = time.monotonic()
                if refresh_period_ns != refresh_changes[-1][1]:
                    refresh_changes.append((now - start_time, refresh_period_ns))
                    refresh_periods.add(refresh_period_ns)
                if len(current_frames) >= 120 and previous_frames and not previous_frames.keys() & current_frames.keys():
                    gap_count += 1
                frames.update((ts, row) for ts, row in current_frames.items() if ts > cutoff)
                previous_frames = current_frames
                if now >= next_device_sample:
                    record_device_state(f"{round(now - start_time):03d}s")
                    next_device_sample += 60
            if trace.returncode:
                raise RuntimeError("Perfetto failed. See perfetto-log.txt.")

    adb("pull", remote_trace, str(args.directory / "gameplay.perfetto-trace"))
    adb("shell", "rm", remote_trace)
    with (args.directory / "presentation.csv").open("w", encoding="utf-8", newline="") as output:
        writer = csv.writer(output)
        writer.writerow(("desired_present_ns", "actual_present_ns", "frame_ready_ns"))
        writer.writerows(frames[timestamp] for timestamp in sorted(frames))
    (args.directory / "surface.txt").write_text(
        f"{layer_name}\nSnapshots with a missing overlap: {gap_count}\n"
        f"Failed ADB snapshots: {snapshot_failures}\n"
        f"Reported display periods in ns: {', '.join(map(str, sorted(refresh_periods)))}\n"
        + "".join(f"At {elapsed:.2f}s: {period} ns\n" for elapsed, period in refresh_changes),
        encoding="utf-8",
    )
    (args.directory / "end.png").write_bytes(adb("exec-out", "screencap", "-p"))
    (args.directory / "thermal-end.txt").write_bytes(adb("shell", "dumpsys", "thermalservice"))
    record_device_state("end")
    (args.directory / "logcat.txt").write_bytes(
        adb("logcat", "-d", f"--pid={app_pid}", "-s", "ReXGlue:I", "AndroidRuntime:E")
    )
    print(f"Saved {len(frames)} SurfaceFlinger presentation timestamps in {args.directory}")


def analyze(args):
    import json

    import matplotlib
    import numpy as np
    from perfetto.trace_processor import TraceProcessor

    matplotlib.use("Agg")
    from matplotlib import pyplot as plt

    report = {}
    pid_file = args.directory / "app-pid.txt"
    if pid_file.exists():
        process_filter = f"process.pid = {int(pid_file.read_text(encoding='ascii'))}"
    else:
        process_filter = f"process.name = '{args.package}'"
    with TraceProcessor(trace=str((args.directory / "gameplay.perfetto-trace").resolve())) as trace:
        def query(sql):
            return [vars(row) for row in trace.query(sql)]

        bounds, = query("SELECT start_ts, end_ts FROM trace_bounds")
        report["trace_seconds"] = (bounds["end_ts"] - bounds["start_ts"]) / 1e9
        marks = query("""
            SELECT name, ts, dur FROM slice
            WHERE dur >= 0 AND (name GLOB 'SSF2T::*' OR name GLOB 'ReXGlue::*')
            ORDER BY ts
        """)
        guest_swap = [mark["ts"] for mark in marks if mark["name"] == GUEST_SWAP]
        fight_step = [mark["ts"] for mark in marks if mark["name"] == FIGHT_STEP]
        report["trace_errors"] = query(
            "SELECT name, idx, value FROM stats WHERE severity IN ('error', 'data_loss') AND value > 0"
        )
        report["queue_wait"] = {}
        for section, child in (
            ("SubmitGuestCommands", "vkQueueSubmitGuest"),
            ("Present", "vkQueuePresent"),
        ):
            waits = query(f"""
                SELECT (child.ts - parent.ts) / 1e6 AS ms
                FROM slice child JOIN slice parent ON child.parent_id = parent.id
                WHERE parent.name = 'ReXGlue::{section}' AND child.name = 'ReXGlue::{child}'
                AND parent.dur >= 0 AND child.dur >= 0
            """)
            if waits:
                samples = [wait["ms"] for wait in waits]
                report["queue_wait"][section] = {
                    "calls": len(samples), "total_ms": sum(samples),
                    "median_ms": np.median(samples), "p95_ms": np.percentile(samples, 95),
                }
        report["thread_states"] = query(f"""
            SELECT thread.name, thread.tid, state, ROUND(SUM(thread_state.dur) / 1e6, 2) AS ms
            FROM thread_state JOIN thread USING(utid) JOIN process USING(upid)
            WHERE {process_filter} AND thread_state.dur > 0
            GROUP BY thread.utid, state ORDER BY ms DESC
        """)
        timed_stages = {
            "render_queue_lock_ms": [],
            "render_submit_ms": [], "render_fence_wait_ms": [], "present_call_ms": [],
        }
        for row in query(f"""
            SELECT thread.name, s.ts, s.ts + s.dur AS end_ts
            FROM sched s JOIN thread USING(utid) JOIN process USING(upid)
            WHERE {process_filter} AND s.dur > 0
            AND (thread.name GLOB 'Main XThread*' OR thread.name GLOB 'GPU Commands*')
        """):
            stage = "guest_main_cpu_ms" if row["name"].startswith("Main XThread") else "render_thread_cpu_ms"
            timed_stages.setdefault(stage, []).append((row["ts"], row["end_ts"]))
        for row in query("""
            SELECT parent.ts, child.ts AS end_ts
            FROM slice child JOIN slice parent ON child.parent_id = parent.id
            WHERE parent.name = 'ReXGlue::SubmitGuestCommands'
            AND child.name = 'ReXGlue::vkQueueSubmitGuest' AND parent.dur >= 0 AND child.dur >= 0
        """):
            timed_stages["render_queue_lock_ms"].append((row["ts"], row["end_ts"]))
        stage_names = {
            "ReXGlue::vkQueueSubmitGuest": "render_submit_ms",
            "ReXGlue::WaitForGuestFence": "render_fence_wait_ms",
            "ReXGlue::vkQueuePresent": "present_call_ms",
        }
        render_frames = []
        gpu_submissions = defaultdict(list)
        gpu_pass_submissions = defaultdict(dict)
        for mark in marks:
            name = mark["name"]
            if name in stage_names:
                timed_stages[stage_names[name]].append((mark["ts"], mark["ts"] + mark["dur"]))
            elif name.startswith("ReXGlue::GpuFrame/"):
                render_frames.append((int(name.rsplit("/", 1)[-1]), mark["ts"]))
            elif name.startswith("ReXGlue::GpuSubmission/"):
                _, frame, _, nanoseconds = name.split("/")
                gpu_submissions[int(frame)].append(int(nanoseconds))
            elif name.startswith("ReXGlue::GpuPass/"):
                _, frame, submission, stage, nanoseconds = name.split("/")
                stages = gpu_pass_submissions[int(frame)].setdefault(int(submission), {})
                stages[stage] = int(nanoseconds)
        with (args.directory / "sections.csv").open("w", encoding="utf-8", newline="") as output:
            writer = csv.DictWriter(output, fieldnames=("name", "ts", "dur"))
            writer.writeheader()
            writer.writerows(marks)

    budgets = {}
    for filename, boundaries, measurements in (
        ("guest_frame_budget.csv", list(enumerate(guest_swap, start=1)), None),
        ("render_frame_budget.csv", render_frames, gpu_submissions),
    ):
        rows = write_frame_budget(args.directory, filename, boundaries, timed_stages, measurements)
        if rows:
            budgets[filename] = {
                field: {
                    "samples": len(samples), "median_ms": np.median(samples),
                    "p95_ms": np.percentile(samples, 95),
                }
                for field in rows[0] if field.endswith("_ms")
                if (samples := [row[field] for row in rows if row[field] is not None])
            }
    report["frame_budgets"] = budgets

    # Keep only sampled frames with a pass breakdown for every measured submission.
    pass_rows = []
    render_intervals = {
        end[0]: (end[1] - start[1]) / 1e6 for start, end in zip(render_frames, render_frames[1:])
    }
    for frame, submissions in sorted(gpu_pass_submissions.items()):
        if frame not in render_intervals or len(submissions) != len(gpu_submissions[frame]):
            continue
        row = {"frame": frame, "interval_ms": render_intervals[frame]}
        for stage in GPU_PASSES:
            row[f"{stage}_ms"] = sum(values.get(stage, 0) for values in submissions.values()) / 1e6
        pass_rows.append(row)
    if pass_rows:
        with (args.directory / "gpu_pass_budget.csv").open("w", encoding="utf-8", newline="") as output:
            writer = csv.DictWriter(output, fieldnames=tuple(pass_rows[0]))
            writer.writeheader()
            writer.writerows(pass_rows)
        report["gpu_passes"] = {}
        for stage in GPU_PASSES:
            times = [row[f"{stage}_ms"] for row in pass_rows]
            report["gpu_passes"][stage] = {
                "samples": len(times), "median_ms": np.median(times),
                "mean_ms": np.mean(times), "p95_ms": np.percentile(times, 95),
            }

    with (args.directory / "presentation.csv").open(encoding="utf-8", newline="") as source:
        presented = [int(row["actual_present_ns"]) for row in csv.DictReader(source)]

    presentation_intervals = np.diff(presented) / 1e6
    if len(presentation_intervals):
        surface = (args.directory / "surface.txt").read_text(encoding="utf-8")
        periods_line = next((line for line in surface.splitlines()
                             if line.startswith("Reported display periods in ns: ")), None)
        periods = [int(value) for value in re.findall(r"\d+", periods_line or "")]
        presentation = {"seconds": (presented[-1] - presented[0]) / 1e9,
                        "display_periods_ns": periods,
                        "deficit_vs_60fps": max(0, round(np.sum(presentation_intervals) /
                                                         FRAME_BUDGET_MS) - len(presentation_intervals))}
        if periods and all(abs(period / 1e6 - FRAME_BUDGET_MS) < 0.1 for period in periods):
            missed_slots = np.maximum(0, np.rint(presentation_intervals / FRAME_BUDGET_MS) - 1)
            presentation["missed_refresh_slots"] = int(np.sum(missed_slots))
            presentation["intervals_with_missed_slots"] = int(np.count_nonzero(missed_slots))
        report["presentation_60hz"] = presentation
    timestamps = {
        "Atualizações da luta": fight_step,
        "Quadros enviados pelo jogo": guest_swap,
        "Apresentações do SurfaceFlinger": presented,
    }
    intervals = {label: np.diff(stamps) / 1e6 for label, stamps in timestamps.items()
                 if len(stamps) >= 2}
    if not intervals:
        raise RuntimeError("The trace and SurfaceFlinger contained no frame intervals.")
    report["intervals"] = {
        label: {
            "samples": len(values),
            "fps": 1000 / np.mean(values),
            "seconds": float(np.sum(values) / 1000),
            "median_ms": np.median(values),
            "p95_ms": np.percentile(values, 95),
            "p99_ms": np.percentile(values, 99),
            "within_60_fps_budget_pct": 100 * np.mean(values <= FRAME_BUDGET_MS + 0.05),
        }
        for label, values in intervals.items()
    }
    report["complete_minute_fps"] = {}
    minute_ns = 60_000_000_000
    for label in intervals:
        stamps = timestamps[label]
        minute_count = (stamps[-1] - stamps[0]) // minute_ns
        if minute_count:
            edges = np.arange(1, minute_count + 1, dtype=np.int64) * minute_ns + stamps[0]
            boundary_indices = np.searchsorted(stamps, edges, side="right")
            report["complete_minute_fps"][label] = (np.diff(boundary_indices, prepend=1) / 60).tolist()
    sections = {}
    for mark in marks:
        sections.setdefault(mark["name"], []).append(mark["dur"] / 1e6)
    report["sections"] = {
        name: {
            "calls": len(durations), "total_ms": np.sum(durations),
            "median_ms": np.median(durations), "p95_ms": np.percentile(durations, 95),
        }
        for name, durations in sections.items()
    }
    (args.directory / "summary.json").write_text(
        json.dumps(report, indent=2, ensure_ascii=False), encoding="utf-8"
    )

    right_edge = max(100, 5 * np.ceil(max(np.percentile(v, 99) for v in intervals.values()) / 5))
    bins = np.arange(0, right_edge + 5, 5)
    fig, axes = plt.subplots(len(intervals), 1, figsize=(9, 2.7 * len(intervals)), sharex=True, layout="constrained")
    for ax, (label, values), color in zip(
        np.atleast_1d(axes), intervals.items(), ("#275DA8", "#15705E", "#A5681E"), strict=False
    ):
        stats = report["intervals"][label]
        ax.hist(values, bins=bins, color=color, edgecolor="white", linewidth=0.5)
        ax.axvline(FRAME_BUDGET_MS, color="#A03F1D", linestyle="--", label="Meta de 60 FPS · 16,7 ms")
        excluded = int(np.sum(values > bins[-1]))
        ax.set_title(
            f"{label} · {stats['fps']:.1f} FPS · p95 {stats['p95_ms']:.1f} ms"
            + (f" · {excluded} acima do eixo" if excluded else ""),
            loc="left", fontsize=10,
        )
        ax.set_ylabel("Intervalos")
        ax.spines[["top", "right"]].set_visible(False)
        ax.legend(loc="upper right", frameon=False, fontsize=8)
    np.atleast_1d(axes)[-1].set_xlabel("Intervalo entre quadros (ms)")
    fig.savefig(args.directory / "histogram.png", dpi=180)
    plt.close(fig)

    budget = budgets.get("render_frame_budget.csv") or budgets.get("guest_frame_budget.csv")
    if budget:
        stage_labels = {
            "interval_ms": "Intervalo entre quadros",
            "gpu_submission_spans_ms": "GPU · comandos do jogo",
            "present_call_ms": "Vulkan · apresentação",
            "render_queue_lock_ms": "Vulkan · espera pela fila",
            "guest_main_cpu_ms": "CPU · thread principal do jogo",
            "render_thread_cpu_ms": "CPU · thread de renderização",
        }
        fields = [field for field in stage_labels if field in budget]
        pos = np.arange(len(fields))
        figure, axis = plt.subplots(figsize=(9, 4.6), layout="constrained")
        axis.barh(pos + 0.18, [budget[field]["p95_ms"] for field in fields], height=0.32,
                  color="#B0C8E8", label="p95")
        axis.barh(pos - 0.18, [budget[field]["median_ms"] for field in fields], height=0.32,
                  color="#275DA8", label="Mediana")
        axis.axvline(FRAME_BUDGET_MS, color="#A03F1D", linestyle="--", label="Meta · 16,7 ms")
        axis.set_yticks(pos, [stage_labels[field] for field in fields])
        axis.invert_yaxis()
        axis.set_xlabel("Tempo por intervalo (ms) · as etapas podem se sobrepor")
        axis.spines[["top", "right"]].set_visible(False)
        axis.legend(frameon=False, ncols=3)
        figure.savefig(args.directory / "frame-budget.png", dpi=180)
        plt.close(figure)

    if pass_rows:
        figure, axis = plt.subplots(figsize=(9, 4.6), layout="constrained")
        stages = sorted(GPU_PASSES, key=lambda stage: report["gpu_passes"][stage]["mean_ms"])
        axis.barh([GPU_PASSES[stage] for stage in stages],
                  [report["gpu_passes"][stage]["mean_ms"] for stage in stages], color="#275DA8")
        axis.set_xlabel(f"Tempo médio de GPU por quadro (ms) · {len(pass_rows)} quadros amostrados")
        axis.spines[["top", "right"]].set_visible(False)
        figure.savefig(args.directory / "gpu-pass-budget.png", dpi=180)
        plt.close(figure)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--package", default=DEFAULT_PACKAGE)
    actions = parser.add_subparsers(dest="action", required=True)
    capture = actions.add_parser("capture")
    capture.add_argument("directory", type=Path)
    capture.add_argument("--adb", type=Path, default=DEFAULT_ADB)
    capture.add_argument("--seconds", type=int, default=24)
    capture.add_argument("--lightweight", action="store_true", help="Skip scheduler and frequency tracing")
    analysis = actions.add_parser("analyze")
    analysis.add_argument("directory", type=Path)
    args = parser.parse_args()
    if not re.fullmatch(r"[a-zA-Z0-9_.]+", args.package):
        parser.error("Invalid Android package name")
    if args.action == "capture":
        collect(args)
    else:
        analyze(args)


if __name__ == "__main__":
    main()
