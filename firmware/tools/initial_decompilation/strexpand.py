# SPDX-License-Identifier: 0BSD
"""Expand @S"text" lines of a C template into APPEND(c); lines (char-by-char CSV writers).
usage: strexpand.py template.c out.c"""
import os as _os, sys as _sys
_sys.path.insert(1, _os.path.dirname(_os.path.dirname(_os.path.abspath(__file__))))   # firmware/tools: me3k.py and the build tools
import re, sys

src = open(sys.argv[1], encoding='utf-8').read().splitlines()
out = []
for line in src:
    m = re.match(r'^(\s*)@S"(.*)"\s*$', line)
    if not m:
        out.append(line)
        continue
    ind, text = m.group(1), m.group(2)
    text = text.encode().decode('unicode_escape')
    for ch in text:
        o = ord(ch)
        if 32 <= o < 127 and ch not in "'\\":
            out.append("%sAPPEND('%s');" % (ind, ch))
        else:
            out.append("%sAPPEND(0x%x);" % (ind, o))
open(sys.argv[2], 'w', newline='\n').write('\n'.join(out) + '\n')
