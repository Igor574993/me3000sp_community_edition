# SPDX-License-Identifier: 0BSD
"""Prints every call chain from a function up to a root (a function nobody calls, e.g. a task
entry, an interrupt handler or main). Indirect calls (function pointers, callbacks) end a chain.

usage: python tools/initial_decompilation/callchain.py <name|0xaddr> [max_depth]
"""
import os as _os, sys as _sys
_sys.path.insert(1, _os.path.dirname(_os.path.dirname(_os.path.abspath(__file__))))   # firmware/tools: me3k.py and the build tools
import sys

import calls


def main():
    funcs, name_at, entry_of, callers, callees = calls.load()
    start = calls.resolve(sys.argv[1], name_at, entry_of)
    depth = int(sys.argv[2]) if len(sys.argv) > 2 else 8
    chains = []

    def walk(n, path):
        ups = callers.get(n, ())
        if not ups or len(path) >= depth:
            chains.append(path)
            return
        for u in sorted(ups):
            if u in path:
                continue
            walk(u, path + [u])

    walk(start, [start])
    for c in chains:
        print(" <- ".join(c))


if __name__ == "__main__":
    main()
