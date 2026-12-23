"""Check a single recorded Casual transition. Never print raw game logs.

Use one session per file, with both clocks synchronized to the same time zone.
Trim the session with --start/--end. Supply --round-end from a timestamped
KO capture. Check the stars, names and lobby totals in the captures separately.
--promoted requires the former viewer to connect before the next fight.
--departure checks a fighter leaving a three-person lobby without a fight.
"""
import argparse
from pathlib import Path
import re


def events(path, start, end):
    with path.open(encoding="utf-8", errors="replace") as stream:
        for line in stream:
            time = re.search(r"\b(\d\d:\d\d:\d\d\.\d{3})\b", line)
            if time and start <= time[1] < end:
                yield time[1], line


def expect(stream, pattern, label, reject=None):
    for time, line in stream:
        if reject and re.search(reject, line):
            raise ValueError(f"{time} conflicting event before {label}")
        match = re.search(pattern, line)
        if match:
            return time, match
    raise ValueError(f"missing {label}")


def check(args):
    player = events(args.player, args.start, args.end)
    fault = r"netplay (?:disconnect|fault)|players value=[01]\b|mismatches=[1-9]"
    if args.departure:
        expect(player, r"GameLobby players value=3\b", "third participant")
        expect(player, r"GameLobby players value=2\b", "two survivors", fault)
        expect(player, r"netplay session started role=", "new assignment", fault)
        at, _ = expect(player, r"netplay connected role=", "new connection", fault)
        print(f"PASS handoff at {at}")
        return

    begin, _ = expect(player, "netplay takeover started", "fight")
    joined, _ = expect(player, r"GameLobby players value=3\b", "late join",
                       fault + "|takeover stopped")
    finish, result = expect(player, r"checksums=([1-9]\d*) mismatches=0\b",
                            "matching checksums", fault + "|takeover stopped")
    if not begin < joined < finish:
        raise ValueError("viewer did not join during the selected fight")
    if args.round_end and not begin < args.round_end < joined:
        raise ValueError("first round must end before the late join")
    viewer = events(args.viewer, args.start, args.end)
    entered, _ = expect(viewer, "spectator entered Player Match", "spectator entry")
    if not begin < entered < finish or (args.round_end and entered <= args.round_end):
        raise ValueError("spectator entry outside expected interval")
    expect(viewer, "Player Match frame zero accepted", "frame zero", "spectator stopped")
    frames = []
    for time, line in viewer:
        found = re.search(r"Player Match verified frame=(\d+)", line)
        if found:
            frames.append(int(found[1]))
        if "spectator stopped" in line:
            stop = re.search(r"frame=(\d+) reason=(assignment changed|result)", line)
            if not stop:
                raise ValueError("viewer interrupted")
            break
    else:
        raise ValueError("viewer never finished")
    last = int(stop[1])
    if not frames or frames[0] != 30 or frames != sorted(set(frames)) or \
            any(b-a > 300 for a, b in zip(frames, frames[1:])) or not 0 <= last-frames[-1] <= 300:
        raise ValueError("incomplete viewer checkpoints")
    print(f"PASS replay to frame {last}, {result[1]} matching checksums")
    if args.promoted:
        conflict = fault + "|spectator entered|GGPO fight started|match left"
        expect(viewer, "netplay session started role=", "promotion", conflict)
        at, _ = expect(viewer, "netplay connected role=", "promoted player link", conflict)
        print(f"PASS promoted player connected at {at}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("player", type=Path)
    parser.add_argument("--viewer", type=Path)
    parser.add_argument("--start", required=True)
    parser.add_argument("--end", required=True)
    parser.add_argument("--round-end")
    parser.add_argument("--promoted", action="store_true")
    parser.add_argument("--departure", action="store_true")
    args = parser.parse_args()
    if args.departure and (args.viewer or args.promoted or args.round_end):
        parser.error("departure checks use only the surviving player's log")
    if not args.departure and not args.viewer:
        parser.error("supply --viewer for the late join")
    try:
        check(args)
    except ValueError as error:
        parser.exit(1, f"FAIL {error}\n")
