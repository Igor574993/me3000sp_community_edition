# SPDX-License-Identifier: 0BSD
"""Turn a dis listing of a char-by-char CSV writer into C statements.
usage: csvgen.py dis.txt BUF LEN SRC
Recognises: const char append, BCD high/low digit append of SRC[n]; prints other lines as comments."""
import os as _os, sys as _sys
_sys.path.insert(1, _os.path.dirname(_os.path.dirname(_os.path.abspath(__file__))))   # firmware/tools: me3k.py and the build tools
import re, sys

lines = [l for l in open(sys.argv[1], encoding='utf-8-sig').read().splitlines() if re.match(r'^\s*>?\+', l)]
BUF, LEN, SRC = sys.argv[2], sys.argv[3], sys.argv[4]
ins = [re.sub(r'^\s*>?\+\w+\s+', '', l).split(';')[0].strip() for l in lines]
# drop branch islands: an unconditional b whose target is the next listed instruction
offs = [int(re.match(r'^\s*>?\+(\w+)', l).group(1), 16) for l in lines]
keep = []
for k, l in enumerate(lines):
    m = re.search(r'\bb 0x\w+\s*;\s*-> \+(\w+)', l)
    if m and re.match(r'^\s*>?\+\w+\s+b 0x', l) and k + 1 < len(lines) and int(m.group(1), 16) == offs[k + 1]:
        continue
    keep.append(k)
lines = [lines[k] for k in keep]
ins = [ins[k] for k in keep]
out = []
i = 0
def tail_ok(j):
    # ldr rX,=buf; ldr r2,=len; ldrb r2; strb; ldr r0,=len; ldrb; adds; ldr r1,=len; strb
    return j + 8 < len(ins) and ins[j + 3].startswith('strb') and ins[j + 6].startswith('adds r0,r0,#0x1') and ins[j + 8].startswith('strb r0,[r1')
run = []
def flush():
    global run
    if run:
        out.append('\tAPPEND_STR("%s");' % ''.join(run).replace('\\', '\\\\').replace('"', '\\"'))
        run = []
while i < len(ins):
    m = re.match(r'movs r[01],#(0x[0-9a-f]+|\d+)$', ins[i])
    if m and tail_ok(i + 1):
        v = int(m.group(1), 0)
        out.append("\tAPPEND(%s);" % (repr(chr(v)) if 32 <= v < 127 and chr(v) not in "'\\" else hex(v)))
        i += 10
        continue
    m = re.match(r'add\.w r0,r4,#0x30$', ins[i])
    if m and tail_ok(i + 1):
        out.append("\tAPPEND(ph + '0');")
        i += 10
        continue
    m = re.match(r'ldr r0,\[0x\w+\]$', ins[i])
    sym = re.search(r'&(\w+)', lines[i])
    if m and sym and i + 4 < len(ins):
        m2 = re.match(r'ldrb(?:\.w)? r0,\[r0,#(0x[0-9a-f]+)\]', ins[i + 1])
        if m2 and ins[i + 2].startswith('movs r1,#0x30') and re.match(r'add\.w r[01],r1,r0, (lsr|asr) #0x4', ins[i + 3]) and tail_ok(i + 4):
            sh = 'lsr' if 'lsr' in ins[i + 3] else 'asr'
            out.append("\tAPPEND('0' + (%s[%d] >> 4));%s" % (sym.group(1), int(m2.group(1), 0), '' if sh == 'asr' else '   /* lsr */'))
            i += 13
            continue
        if m2 and ins[i + 2].startswith('and r0,r0,#0xf') and ins[i + 3].startswith('adds r0,#0x30') and tail_ok(i + 4):
            out.append("\tAPPEND((%s[%d] & 0x0F) + '0');" % (sym.group(1), int(m2.group(1), 0)))
            i += 13
            continue
    m = re.match(r'ldr r0,\[0x\w+\]$', ins[i])
    if m and i + 3 < len(ins):
        m2 = re.match(r'ldrb r0,\[r0,#(0x[0-9a-f]+)\]', ins[i + 1])
        if m2 and ins[i + 2].startswith('movs r1,#0x30') and 'asr #0x4' in ins[i + 3] and tail_ok(i + 4):
            out.append('\tAPPEND(%s[%d] / 16 + 0x30);' % (SRC, int(m2.group(1), 0)))
            i += 13
            continue
        if m2 and ins[i + 2].startswith('and r0,r0,#0xf') and ins[i + 3].startswith('adds r0,#0x30') and tail_ok(i + 4):
            out.append('\tAPPEND(%s[%d] %% 16 + 0x30);' % (SRC, int(m2.group(1), 0)))
            i += 13
            continue
    m = re.match(r'ldr r0,\[0x\w+\]$', ins[i])
    if m and i + 1 < len(ins):
        m2 = re.match(r'ldrb(?:\.w)? r[01],\[r0,#(0x[0-9a-f]+)\]', ins[i + 1])
        sym = re.search(r'&(\w+)', lines[i])
        if m2 and tail_ok(i + 2) and sym:
            out.append('\tAPPEND(%s[%d]);' % (sym.group(1), int(m2.group(1), 0)))
            i += 11
            continue
    out.append('\t/* %s */' % ins[i])
    i += 1
print('\n'.join(out))

