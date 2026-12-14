# SPDX-License-Identifier: 0BSD
"""Review a not-1:1 function: are the differing instructions only register renames / reordering?
usage: nearcheck.py file.c FuncName
Runs compare.py, takes the '*' lines, normalises both sides (registers -> R, literal loads and
branch targets -> placeholders, .w suffixes dropped) and compares the two multisets. Prints the
instructions that do not pair up; empty output + 'OK' means: same operations, same constants and
offsets, only register numbers / order differ. A human still has to confirm the data flow."""
import os as _os, sys as _sys
_sys.path.insert(1, _os.path.dirname(_os.path.dirname(_os.path.abspath(__file__))))   # firmware/tools: me3k.py and the build tools
import re, subprocess, sys
from collections import Counter

out = subprocess.run([sys.executable, 'tools/initial_decompilation/compare.py', sys.argv[1], sys.argv[2]],
                     capture_output=True, text=True).stdout.splitlines()

def norm(s):
    s = s.strip().lower()
    if not s:
        return None
    s = re.sub(r'^([a-z]+)\.w\b', r'\1', s)
    s = re.sub(r'\s+', ' ', s)
    s = re.sub(r'ldr (r\d+),=\S+', r'ldr \1,=LIT', s)
    s = re.sub(r'ldr (r\d+),\[0x[0-9a-f]+\]', r'ldr \1,=LIT', s)
    s = re.sub(r'adr (r\d+),\S+', r'adr \1,LIT', s)
    s = re.sub(r'^(b|beq|bne|bgt|blt|bge|ble|bcs|bcc|bhi|bls|bl|cbz|cbnz)( r\d+,)? ?\S+', lambda m: m.group(1) + (m.group(2) or '') + ' T', s)
    s = re.sub(r'#0x([0-9a-f]+)', lambda m: '#%d' % int(m.group(1), 16), s)
    s = re.sub(r'\b(r\d+|r1[0-2]|sp_unused)\b', 'R', s)
    s = s.replace('lsl #', 'lsl #').replace(' ', '')
    return s

ours, orig = Counter(), Counter()
for l in out:
    if not l.startswith('*'):
        continue
    left, _, right = l[1:].partition('|')
    lm = re.match(r'\s*\+\w+\s+[0-9a-f]+\s+(.*)$', left)
    rm = re.match(r'\s*[0-9a-f]+\s+(.*)$', right)
    a = norm(lm.group(1)) if lm else None
    b = norm(rm.group(1)) if rm else None
    if a: ours[a] += 1
    if b: orig[b] += 1
extra_ours = ours - orig
extra_orig = orig - ours
for k, v in extra_ours.items():
    print('only compiled:', v, k)
for k, v in extra_orig.items():
    print('only original:', v, k)
n = sum(1 for l in out if l.startswith('*'))
print('OK' if not extra_ours and not extra_orig else 'REVIEW', '(%d differing lines)' % n)
