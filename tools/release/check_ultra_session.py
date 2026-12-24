"""Check two logs from a controlled Casual match with Evil Ryu on side 1.

For one client disable Violent Ken and play Ken. Then enable him on both
clients and play Violent Ken. Keep client 1 open across the two tests.
Accept an individual log or an excerpt containing only the relevant match.
No IDs, credentials, raw states or game files are required.
"""
import argparse
from pathlib import Path
import re


def check(path, violent):
    text = path.read_text(encoding="utf8", errors="replace")
    if "EOS GGPO desync" in text:
        raise ValueError("Desync reported")
    required = ("online secret-cap effective akuma=1 evil=1 violent=" + str(int(violent)),
                "online fighter side=1 base=Ryu variant=EvilRyu",
                "online fighter side=2 base=Ken variant=" + ("ViolentKen" if violent else "none"))
    for line in required:
        if line not in text:
            raise ValueError("Missing evidence for " + line)
    samples = re.findall(r"EOS GGPO fight closed frames=(\d+) restores=\d+ replay=\d+ checksums=(\d+) mismatches=(\d+)", text)
    if len(samples) != 1:
        raise ValueError("Provide exactly one closed fight from each client")
    frames, checksums, mismatches = map(int, samples[0])
    if frames <= 1200 or checksums <= 40 or mismatches:
        raise ValueError("Failed to pass the original desync point with matching checksums")
    return frames, checksums


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("first", type=Path)
    p.add_argument("second", type=Path)
    p.add_argument("--violent-ken", action="store_true")
    args = p.parse_args()
    if args.first.samefile(args.second):
        p.error("Two independent logs are required")
    left = check(args.first, args.violent_ken)
    right = check(args.second, args.violent_ken)
    if left != right:
        p.error("Clients disagree on fight length or checksum count")
    print(f"Both clients confirmed {left[0]} frames, {left[1]} checksums and no mismatches")


if __name__ == "__main__":
    main()
