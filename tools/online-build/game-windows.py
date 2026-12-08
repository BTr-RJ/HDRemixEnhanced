"""Build the native Windows work copy incrementally with its existing CMake cache."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess


def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def sync_file(source, destination, source_hash):
    if destination.is_file() and digest(destination) == source_hash:
        return
    destination.parent.mkdir(parents=True, exist_ok=True)
    # A changed source gets a fresh mtime even when the checkout preserved an old one.
    shutil.copyfile(source, destination)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--work", type=Path, default=Path.home() / "ssf2t-build" / "work-windows")
    parser.add_argument("--git", default="git")
    parser.add_argument("--git-dir", type=Path)
    parser.add_argument("--vs-dev-cmd", type=Path, required=True)
    parser.add_argument("--llvm-bin", type=Path)
    parser.add_argument("--jobs", type=int)
    parser.add_argument("--cmake-option", action="append", default=[])
    parser.add_argument("targets", nargs="*", default=["ssf2t_hd_remix", "trg-updater"])
    args = parser.parse_args()

    root = Path(__file__).resolve().parents[2]
    work = args.work.resolve()
    if work == root or root in work.parents or work in root.parents:
        parser.error("the native build needs a separate work copy")
    build = work / "out/build/win-amd64-release"
    cache = build / "CMakeCache.txt"
    if not cache.is_file():
        parser.error(f"configure the native Windows work copy once: {cache}")
    settings = dict(line.split("=", 1) for line in cache.read_text(encoding="utf-8").splitlines()
                    if line.startswith(("CMAKE_COMMAND:INTERNAL=", "CMAKE_HOME_DIRECTORY:INTERNAL=")))
    if Path(settings["CMAKE_HOME_DIRECTORY:INTERNAL"]).resolve() != work:
        parser.error("CMakeCache.txt belongs to a different work copy")

    git = [args.git, "--no-pager", "-C", str(root)]
    if args.git_dir:
        git.extend([f"--git-dir={args.git_dir.resolve()}", f"--work-tree={root}"])
    revision = subprocess.check_output([*git, "rev-parse", "HEAD"], text=True).strip()
    tracked = subprocess.check_output([*git, "ls-files", "--cached", "-z"]).decode("utf-8").split("\0")
    source_dirs = ["assets/launcher", "cmake", "config", "packaging", "src", "tests", "third_party"]
    added = subprocess.check_output(
        [*git, "ls-files", "--others", "--exclude-standard", "-z", "--", *source_dirs]
    ).decode("utf-8").split("\0")
    inventory = build / "source-inventory.json"
    old = json.loads(inventory.read_text(encoding="utf-8")) if inventory.is_file() else {}
    files = {}
    for name in sorted(set(filter(None, tracked + added))):
        source = root / name
        if source.is_file():
            files[name] = digest(source)
            sync_file(source, work / name, files[name])
        elif (work / name).is_file():
            (work / name).unlink()
    for name in old.keys() - files.keys():
        obsolete = (work / name).resolve()
        if work in obsolete.parents:
            obsolete.unlink(missing_ok=True)
    inventory.write_text(json.dumps(files, indent=2) + "\n", encoding="utf-8")

    guest = {}
    for variant in ("base", "tu"):
        relative = Path("generated") / variant
        source = root / relative
        output = work / relative
        stamp = Path("ssf2t-guest.stamp")
        guest[variant] = digest(source / stamp)
        if not (output / stamp).is_file() or digest(output / stamp) != guest[variant]:
            for path in source.iterdir():
                if path.is_file():
                    sync_file(path, output / path.name, digest(path))

    stamp = build / "build-source.json"
    stamp.unlink(missing_ok=True)
    env = os.environ.copy()
    env["SSF2T_VS_DEV_CMD"] = str(args.vs_dev_cmd.resolve())
    setup = subprocess.check_output(
        'cmd.exe /d /c call "%SSF2T_VS_DEV_CMD%" -arch=x64 -host_arch=x64 -no_logo >nul && set',
        env=env, text=True, errors="replace",
    )
    for line in setup.splitlines():
        if line.find("=") > 0:
            key, value = line.split("=", 1)
            env[key.upper()] = value
    if not env.get("VCTOOLSVERSION"):
        parser.error("VsDevCmd failed to set up the x64 environment")
    llvm = args.llvm_bin or work.parent / "llvm/bin"
    env["PATH"] = str(llvm.resolve()) + os.pathsep + env["PATH"]
    cmake = settings["CMAKE_COMMAND:INTERNAL"]
    if args.cmake_option:
        subprocess.run([cmake, "-S", str(work), "-B", str(build), *args.cmake_option], env=env, check=True)
    command = [cmake, "--build", str(build), "--target", *args.targets]
    if args.jobs:
        command.extend(["--parallel", str(args.jobs)])
    print(f"Building {revision} from {root}", flush=True)
    subprocess.run(command, env=env, check=True)
    fingerprint = hashlib.sha256(json.dumps(files, sort_keys=True).encode()).hexdigest()
    stamp.write_text(json.dumps({"commit": revision, "sources_sha256": fingerprint,
                                "guest_stamps": guest, "targets": args.targets}, indent=2) + "\n",
                     encoding="utf-8")


if __name__ == "__main__":
    main()
