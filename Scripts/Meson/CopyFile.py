"""
DESCRIPTION:
    Copies files to build-tree destinations (creating parent directories) and writes
    a completion stamp so Meson custom_targets have a declared output. The stamp lists
    the destinations: a file whose source is gone is removed by the next run, since a
    consumer that scans its directory (the shader programs) would still find it.

USAGE:
    CopyFile.py <stamp> <source> <destination> [<source> <destination> ...]
"""

import shutil
import sys
from pathlib import Path


def ReadStamp(Stamp: Path) -> set[Path]:
    if not Stamp.is_file():
        return set()
    return {Path(Line) for Line in Stamp.read_text(encoding="utf-8").splitlines() if Line and Line != "ok"}


def Main() -> int:
    if len(sys.argv) < 4 or len(sys.argv) % 2 != 0:
        print("CopyFile: error: expected <stamp> followed by <source> <destination> pairs", file=sys.stderr)
        return 1

    Stamp = Path(sys.argv[1])
    Arguments = sys.argv[2:]
    Destinations = [Path(Argument) for Argument in Arguments[1::2]]
    for Obsolete in ReadStamp(Stamp) - set(Destinations):
        Obsolete.unlink(missing_ok=True)

    for Index in range(0, len(Arguments), 2):
        Destination = Destinations[Index // 2]
        Destination.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(Arguments[Index], Destination)

    Stamp.parent.mkdir(parents=True, exist_ok=True)
    Stamp.write_text("".join(f"{Destination.as_posix()}\n" for Destination in Destinations), encoding="utf-8", newline="\n")
    return 0


if __name__ == "__main__":
    raise SystemExit(Main())
