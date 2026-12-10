"""
DESCRIPTION:
    Copies files to build-tree destinations (creating parent directories) and writes
    a completion stamp so Meson custom_targets have a declared output.

USAGE:
    CopyFile.py <stamp> <source> <destination> [<source> <destination> ...]
"""

import shutil
import sys
from pathlib import Path


def Main() -> int:
    if len(sys.argv) < 4 or len(sys.argv) % 2 != 0:
        print("CopyFile: error: expected <stamp> followed by <source> <destination> pairs", file=sys.stderr)
        return 1

    Stamp = Path(sys.argv[1])
    Arguments = sys.argv[2:]
    for Index in range(0, len(Arguments), 2):
        Destination = Path(Arguments[Index + 1])
        Destination.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(Arguments[Index], Destination)

    Stamp.parent.mkdir(parents=True, exist_ok=True)
    Stamp.write_text("ok\n", encoding="utf-8", newline="\n")
    return 0


if __name__ == "__main__":
    raise SystemExit(Main())
