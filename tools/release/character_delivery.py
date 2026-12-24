"""Stage and verify the exact local character resources selected for the release."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import stat
import zipfile

ROOT = Path(__file__).resolve().parents[2]
TABLE = ROOT / "src/character/character_packages.h"
PREFIX = {"windows": "assets/characters/", "linux": "usr/bin/assets/characters/",
          "android": "assets/characters/"}

# The release owner authorized inclusion of the existing local resources.
# Keep this inventory independent of the runtime table to detect accidental changes.
REVIEWED = {item["sha256"]: ("packaging/characters-v065.json", item["platforms"])
            for item in json.loads((ROOT / "packaging/characters-v065.json").read_text(encoding="utf8"))["files"]}


def required():
    rows = re.findall(r'\{"([\w]+\.bin)", (\d+), "([0-9a-f]{64})", PackageOwner::\w+, PackageNeed::k(?:Required|Optional)\}',
                      TABLE.read_text(encoding="utf8"))
    result = {name: (int(size), digest) for name, size, digest in rows}
    if len(result) != 16 or len(rows) != len(result):
        raise ValueError("Unexpected character package table")
    return result


def cleared(platform):
    entries = required()
    missing = []
    for name, (_, digest) in entries.items():
        reference, platforms = REVIEWED.get(digest, ("", ()))
        if not reference.strip() or platform not in platforms:
            missing.append(name)
    if missing:
        raise ValueError("No documented distribution coverage for " + platform + " — " + ", ".join(missing))
    return entries


def checked(data, expected, name):
    size, digest = expected
    if len(data) != size or hashlib.sha256(data).hexdigest() != digest:
        raise ValueError("Character package mismatch — " + name)
    return data


def regular(path):
    info = path.lstat()
    return stat.S_ISREG(info.st_mode) and not (getattr(info, "st_file_attributes", 0) & 0x400)


def read_local(path, expected):
    if not regular(path):
        raise ValueError("Unexpected character package link or directory")
    with path.open("rb") as stream:
        return checked(stream.read(expected[0] + 1), expected, path.name)


def stage(root, platform):
    entries = cleared(platform)
    # No scan of user profiles, previous builds or downloads.
    source = os.environ.get("HDREMIX_REVIEWED_CHARACTER_DIR")
    if not source or not Path(source).is_absolute():
        raise ValueError("A reviewed local input directory is required")
    dest = root / PREFIX[platform]
    if not root.is_dir() or dest.exists() or dest.resolve() != root.resolve() / PREFIX[platform]:
        raise ValueError("Expected a new character package stage")
    pending = {n: read_local(Path(source) / n, spec) for n, spec in entries.items()}
    dest.mkdir(parents=True)
    for name, data in pending.items():
        with (dest / name).open("xb") as output:
            output.write(data)
    verify(root, platform)


def verify(path, platform):
    entries = cleared(platform)
    prefix = PREFIX[platform]
    expected = {prefix + name for name in entries}
    # Reject misplaced copies as well as optional files outside the approved set.
    known = set(entries) | set(re.findall(r'\{"([\w]+\.bin)",', TABLE.read_text(encoding="utf8")))

    def validate_names(names):
        keys = [key for key in names if "/characters/" in "/" + key.replace("\\", "/").casefold()
                or Path(key.replace("\\", "/")).name.casefold() in known]
        if len(keys) != len(expected) or set(keys) != expected:
            raise ValueError("Missing, duplicate or unexpected character resources")
    if path.is_dir():
        validate_names(p.relative_to(path).as_posix() for p in path.rglob("*") if not p.is_dir() or p.is_symlink())
        for name, spec in entries.items():
            read_local(path / prefix / name, spec)
    else:
        with zipfile.ZipFile(path) as archive:
            validate_names(item.filename for item in archive.infolist() if not item.is_dir())
            for name, spec in entries.items():
                item = archive.getinfo(prefix + name)
                if item.file_size != spec[0] or stat.S_ISLNK(item.external_attr >> 16):
                    raise ValueError("Incorrect archived character package")
                with archive.open(item) as stream:
                    checked(stream.read(spec[0] + 1), spec, name)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=["review", "stage", "verify"])
    parser.add_argument("platform", choices=PREFIX)
    parser.add_argument("path", type=Path, nargs="?")
    args = parser.parse_args()
    try:
        if args.action == "review":
            cleared(args.platform)
        elif args.path is None:
            parser.error("missing path")
        else:
            {"stage": stage, "verify": verify}[args.action](args.path, args.platform)
    except (ValueError, OSError, zipfile.BadZipFile) as error:
        parser.exit(1, str(error) + "\n")


if __name__ == "__main__":
    main()
