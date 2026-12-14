# SPDX-License-Identifier: 0BSD
"""Survey wip/ functions for __not_perfect_bin_ promotion.
usage: nearsurvey.py wip/file.c Func [Func...]
If the WIP comment says 'from src/X.c', the wip text is appended to that src file (as a temporary
wip/_near_<name>.c) so the shared declarations are there. Runs nearcheck (same operations?) and
regmap (whole-function proof) and prints one line per function. The temp file is left for review."""
import os as _os, sys as _sys
_sys.path.insert(1, _os.path.dirname(_os.path.dirname(_os.path.abspath(__file__))))   # firmware/tools: me3k.py and the build tools
import pathlib, re, subprocess, sys
wip = pathlib.Path(sys.argv[1])
s = wip.read_text().replace('\r\n', '\n')
m = re.search(r'from (src/[\w/]+\.c)', s[:600])
if m:
    host = pathlib.Path(m.group(1)).read_text().replace('\r\n', '\n')
    body = re.sub(r'^/\* WIP.*?\*/\n', '', s, flags=re.S)
    tmp = wip.parent / ('_near_' + wip.name)
    tmp.write_text(host.rstrip('\n') + '\n\n' + body)
    path = str(tmp)
else:
    path = str(wip)
for fn in sys.argv[2:]:
    nc = subprocess.run([sys.executable, 'tools/initial_decompilation/nearcheck.py', path, fn], capture_output=True, text=True).stdout.strip().splitlines()
    dr = subprocess.run([sys.executable, 'tools/initial_decompilation/regmap.py', path, fn], capture_output=True, text=True).stdout.strip().splitlines()
    print('%-28s %-34s | %s' % (fn, nc[-1] if nc else '?', dr[-1] if dr else '?'))
