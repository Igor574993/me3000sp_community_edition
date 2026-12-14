# SPDX-License-Identifier: 0BSD
"""Move a reviewed not-1:1 function from wip/ to src/ and mark its status in a comment.
usage: promote_near.py wip/file.c src/app/file.c FuncName 0xADDR "what is not 1:1" [--append] [--same]
The function keeps its name; the comment directly above its definition holds the status:
  /* NOT 1:1 (FuncName): <why> */                   (regmap-PROVEN, verify.py reports NEAR)
  /* NO BIN MATCH, SAME EFFECT (FuncName): <why> */ (--same: tools/equiv.py tested, verify.py SAME)
A leading '/* WIP ... */' comment is dropped.
--append: append the function text (everything after the WIP comment) to an existing src file."""
import os as _os, sys as _sys
_sys.path.insert(1, _os.path.dirname(_os.path.dirname(_os.path.abspath(__file__))))   # firmware/tools: me3k.py and the build tools
import re, sys, pathlib
wip, dst, name, addr, why = sys.argv[1:6]
append = '--append' in sys.argv
# safety: never overwrite an existing src file, never replace a function that already matches
if pathlib.Path(dst).exists() and not append:
    sys.exit('REFUSED: %s exists - use --append (or another file name)' % dst)
rep = pathlib.Path('build/verify_report.txt')
if rep.exists():
    for line in rep.read_text().splitlines():
        if re.match(r'(MATCH|LIB)\s+\S+\s+%s\b' % re.escape('0x%05X' % int(addr, 16)), line):
            sys.exit('REFUSED: 0x%X is already matched 1:1: %s' % (int(addr, 16), line.split('(')[-1]))
s = pathlib.Path(wip).read_text().replace('\r\n', '\n')
m = re.match(r'/\* WIP.*?\*/\n', s, re.S)
if m:
    s = s[m.end():]
same = '--same' in sys.argv
note = '/* %s (%s): %s */\n' % ('NO BIN MATCH, SAME EFFECT' if same else 'NOT 1:1', name, why.replace('*/', '* /'))
# the status comment goes directly above the definition
d = re.search(r'^[A-Za-z_][\w \*]*\b%s\s*\([^;]*$' % re.escape(name), s, re.M)
if not d:
    sys.exit('definition of %s not found in %s' % (name, wip))
s2 = s[:d.start()] + note + s[d.start():]
p = pathlib.Path(dst)
if append:
    p.write_text(p.read_text().replace('\r\n', '\n').rstrip('\n') + '\n\n' + s2)
else:
    p.write_text(s2)
print('promoted', name, '->', dst, '(%s)' % ('SAME' if same else 'NEAR'))
