# SPDX-License-Identifier: 0BSD
"""Find loops in the GCC-compiled objects that can no longer terminate or that lost their work
because of optimisation (the sources were written for armcc -O0, which reloads every global):

  STUCK  a backward branch whose loop body has no load, no store and no call, and whose branch
         condition reads only registers the body does not write (a poll of a non-volatile flag
         whose load was hoisted out: the loop spins forever once entered)
  SELF   'b .' (an intended while (1); or a hoisted poll - check the source line)

usage: gccloops.py [--opt Og] [--all] [--define NAME]...   (--all also prints the SELF loops in exception handlers)
--define: compile every source with that build option into gcc/build/loops_def/obj first (never the
objects of the image) and look at those.
Each line gives the function and the source line (from the -g line table).
"""
import re
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
import gccbuild

OBJDUMP = str(gccbuild.GCC_BIN / ("arm-none-eabi-objdump" + gccbuild.EXE))
BR = re.compile(r'^(b|b\.n|b\.w|beq|bne|bcs|bcc|bhs|blo|bmi|bpl|bvs|bvc|bhi|bls|bge|blt|bgt|ble|cbz|cbnz)'
                r'(\.n|\.w)?$')
REG = re.compile(r'\b(r1[0-2]|r[0-9]|ip|lr|sl|fp)\b')


def regs(s):
    return set(REG.findall(s))


def analyse(obj, show_all):
    out = subprocess.run([OBJDUMP, "-d", "-l", "--no-show-raw-insn", str(obj)],
                         capture_output=True, text=True).stdout
    func, line, insns = None, None, []
    found = []

    def flush():
        if not func:
            return
        by_addr = {a: k for k, (a, _, _, _) in enumerate(insns)}
        for k, (a, mn, ops, ln) in enumerate(insns):
            base = mn.split('.')[0]
            if not BR.match(mn):
                continue
            m = re.search(r'(?<![0-9a-fx])([0-9a-f]+) <', ops)
            if not m or '<%s' % func not in ops:
                continue          # a tail call to another function
            t = int(m.group(1), 16)
            if t > a or t not in by_addr:
                continue
            body = insns[by_addr[t]:k + 1]
            if t == a:
                found.append(('SELF', func, ln))
                continue
            mems = [x for x in body if re.match(r'(ldr|ldm|pop|str|stm|push|bl|blx|bx|svc|swp|ldrex|strex|tbb|tbh)', x[1])]
            if mems:
                continue
            written = set()
            for _, mn2, ops2, _ in body:
                if mn2.startswith(('cmp', 'cmn', 'tst', 'teq')) or BR.match(mn2):
                    continue
                written |= set(REG.findall(ops2.split(',')[0])) if ops2 else set()
            lo, hi = t, a

            def cond_regs(j):
                x = body[j]
                if x[1].startswith(('cbz', 'cbnz')):
                    return regs(x[2].split(',')[0])
                for _, mn2, ops2, _ in reversed(body[:j]):
                    if mn2.startswith(('cmp', 'cmn', 'tst', 'teq')):
                        return regs(ops2)
                    if mn2.endswith('s') and not BR.match(mn2):
                        return regs(ops2)
                return set()
            # exits: conditional branches leaving [lo, hi], plus the back edge itself if conditional
            exits = []
            for j, (a2, mn2, ops2, _) in enumerate(body):
                if not BR.match(mn2):
                    continue
                m2 = re.search(r'(?<![0-9a-fx])([0-9a-f]+) <', ops2)
                tgt = int(m2.group(1), 16) if m2 else None
                uncond = mn2.split('.')[0] == 'b'
                if j == len(body) - 1:
                    if not uncond:
                        exits.append(j)
                elif tgt is not None and not (lo <= tgt <= hi) and uncond:
                    exits = None          # leaves the region unconditionally: not a loop
                    break
                elif tgt is not None and not (lo <= tgt <= hi) and not uncond:
                    exits.append(j)
            if exits is None:
                continue
            if not exits or all(not (cond_regs(j) & written) for j in exits):
                found.append(('STUCK', func, ln))

    for raw in out.splitlines():
        m = re.match(r'^[0-9a-f]+ <(.+)>:$', raw)
        if m:
            flush()
            func, insns, line = m.group(1), [], None
            continue
        m = re.match(r'^(\S+):(\d+)( \(discriminator \d+\))?$', raw)
        if m:
            line = '%s:%s' % (Path(m.group(1)).name, m.group(2))
            continue
        m = re.match(r'^\s+([0-9a-f]+):\s+(\S+)\s*(.*)$', raw)
        if m and func:
            insns.append((int(m.group(1), 16), m.group(2), m.group(3).split(';')[0].strip(), line))
    flush()
    return [f for f in found if show_all or f[0] != 'SELF' or not re.search(r'Handler|fault|check_failed', f[1], re.I)]


def main():
    av = sys.argv[1:]
    opt = av[av.index('--opt') + 1] if '--opt' in av else 'Og'
    objdir = gccbuild.RE / 'gcc' / 'build' / opt / 'obj'
    defs = ['-D' + av[i + 1] for i, a in enumerate(av[:-1]) if a == '--define']
    if defs:
        objdir = gccbuild.RE / 'gcc' / 'build' / 'loops_def' / 'obj'
        objdir.mkdir(parents=True, exist_ok=True)
        flags = gccbuild.COMMON + ['-' + opt] + defs
        for src in gccbuild.sources():
            ok = gccbuild.compile_one(src, objdir, gccbuild.flags_for(src, flags, opt))[1]
            if not ok:
                print('compile error: %s' % src.name)
                return 2
    n = 0
    for obj in sorted(objdir.glob('*.o')):
        for kind, fn, ln in analyse(obj, '--all' in av):
            print('%-5s %-40s %s' % (kind, fn, ln))
            n += 1
    print('%d loops to review (-%s)' % (n, opt))


if __name__ == '__main__':
    sys.exit(main())
