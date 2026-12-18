# SPDX-License-Identifier: 0BSD
"""Compiler launcher for the CMake build (gcc/CMakeLists.txt, CMAKE_C_COMPILER_LAUNCHER): runs the
compiler as given and, for an object built with -fmerge-constants (the Community Edition's own
files), clears the merge flags of its text sections as tools/gccbuild.py does (gccbuild.unmerge).

usage: gcc_launch.py <compiler> <arguments...>
"""
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
import gccbuild


def main():
    args = sys.argv[1:]
    r = subprocess.run(args)
    if r.returncode == 0 and "-fmerge-constants" in args and "-o" in args:
        gccbuild.unmerge(Path(args[args.index("-o") + 1]))
    return r.returncode


if __name__ == "__main__":
    sys.exit(main())
