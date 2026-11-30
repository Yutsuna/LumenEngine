"""
DESCRIPTION:
    RGlob all sources files in a given directory

USAGE:
    MesonRGlobSourceFiles.py <directory> [base_directory]

When <base_directory> is supplied the paths are printed relative to it.
Meson's files() resolves paths relative to the meson.build calling it; giving
it absolute paths makes Meson hash them into long object names that GNU ar
cannot open on Windows (MAX_PATH).
"""

import os 
import sys
from pathlib import Path


def Main() -> int:

    Directory = Path(sys.argv[1])
    BaseDirectory = Path(sys.argv[2]) if len(sys.argv) > 2 else None

    for SourceFile in Directory.rglob("*"):
        if SourceFile.suffix in (".c", ".cpp"):
            if BaseDirectory is None:
                print(SourceFile.as_posix())
            else:
                print(os.path.relpath(SourceFile, BaseDirectory).replace(os.sep, "/"))

    return 0


if __name__ == "__main__":
    raise SystemExit(Main())
