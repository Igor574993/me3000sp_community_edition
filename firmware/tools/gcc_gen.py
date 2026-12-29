# SPDX-License-Identifier: 0BSD
"""Generate the data side of the GCC build (gcc\\gen\\) from the original ARM.bin + symbols.txt.

  vectors.S    vector table: same entries as the original, by name (entry 0 = initial SP)
  const.S      the constant-data area 0x59DCA..0x6D238 (strings, tables, fonts), byte for byte,
               pinned at its original address by the linker script; words that are code
               addresses (function start | 1) become `.word <function>` so they follow the code.
               One section per piece between the CONST_HOLES (constants nothing uses any more);
               const_memory.ld / const_sections.ld pin the pieces; the holes take code (layout_text.ld)
  ramdata.S    the initial RAM contents of the original (decompressed scatter-load data), one
               section per region, code pointers patched the same way; plus the copy / zero
               tables the startup code walks (same regions as the original __scatterload)
  symbols.ld   PROVIDE(name = address) for every data symbol (RAM globals keep their original
               addresses, so overlapping struct views in different files stay consistent)
  layout_memory.ld / layout_text.ld   the code region and the RAM init images; the code sections in the order
               they are filled
  report.txt   what needs a human look: data words that point into the old code area but not
               at a function start, data symbols inside the old code area

usage: gcc_gen.py      (rerun after symbols.txt changes; the build picks the files up)
"""
import re
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
import me3k

CONST_LO = 0x59DCA                 # end of the last library function (armlib, LIB in verify)
CONST_HI = me3k.REGION_TABLE[0]    # the scatter-load region table follows the constant data
CODE_LO, CODE_HI = 0x180CC, CONST_LO
# Pinned constants that nothing in the Community Edition uses: no pointer to them in the code,
# the RAM init data or the other constants (checked 2026-12-06 by following every pointer from
# the code into the constants). They are cut out of the pinned block and the linker puts code
# there. Their names get no PROVIDE in symbols.ld, so a new use fails to link instead of reading
# code as data.
CONST_HOLES = [
    (0x622F0, 0x623F8),   # k_timingLabels: only TimingEdit_Open used it (replaced by CE_TimingMenu_Open)
    (0x62E38, 0x62E8C),   # bat_upg.c: two "/ES3000firmware/" path initialisers (the source has its own)
    (0x63590, 0x6363C),   # FatFs LfnOfs, ExCvt and the f_mkfs cluster tables: ff.c has its own copies
    (0x64340, 0x64632),   # FatFs uc437, cvt1: ffunicode.c has its own copies
]


# CE_MODIFIED: constants the Community Edition changes in the pinned block (address -> new bytes).
# The version text k_fwVersion is "V364": the DSPs run Sofar's V3.64 images, and the controller
# compares their version reply with this text (ilink_req.c, ID 94). The DSP <-> controller frames of
# V3.64 are the same as V3.60's (notes: DSPS identical but the text, DSPM no RAM address moved).
CONST_PATCHES = {
    0x59DE0: b"V364",     # k_fwVersion, was "V360"
}


def patched(fw):
    """the original image with CONST_PATCHES applied (what the constant block of the build holds)"""
    b = bytearray(fw)
    for a, v in CONST_PATCHES.items():
        i = a - me3k.FLASH_BASE
        if not CONST_LO <= a < CONST_HI or in_hole(a):
            raise SystemExit("CONST_PATCHES: 0x%X is not in the pinned constants" % a)
        b[i:i + len(v)] = v
    return bytes(b)


def const_pieces():
    """(lo, hi) of the pinned constant pieces between the holes."""
    out, a = [], CONST_LO
    for lo, hi in CONST_HOLES:
        out.append((a, lo))
        a = hi
    return out + [(a, CONST_HI)]


# Data symbols of the original that the Community Edition defines elsewhere: no PROVIDE, so a
# missing definition fails to link instead of landing at the old address (inside the enlarged
# Task07 / Task10 stacks, include/me3k/os.h)
NOT_PINNED = {"g_stkTask11", "g_stkTask12"}


def in_hole(addr):
    return any(lo <= addr < hi for lo, hi in CONST_HOLES)
VEC_COUNT = 51                     # LPC17xx: 16 system + 35 peripheral vectors (0xCC bytes)
GEN = me3k.RE / "gcc" / "gen"
IDENT = re.compile(r"^[A-Za-z_][A-Za-z0-9_]*$")
# armlib names in the original whose GCC / newlib counterpart has another name
LIB_RENAME = {"__2sprintf": "sprintf", "__2printf": "printf", "__2snprintf": "snprintf"}


def code_names(syms):
    return {s.addr: LIB_RENAME.get(s.name, s.name) for s in syms.values() if s.is_code}


def emit_bytes(out, data, base, code_at, report, what):
    """Assembler lines for data at address base; aligned code pointers become symbol words."""
    lines, run = [], []

    def flush():
        for i in range(0, len(run), 16):
            lines.append("\t.byte " + ",".join("0x%02x" % b for b in run[i:i + 16]))
        run.clear()
    n_patch = 0
    i = 0
    while i < len(data):
        a = base + i
        if a % 4 == 0 and i + 4 <= len(data):
            w = struct.unpack_from("<I", data, i)[0]
            if w & 1 and (w - 1) in code_at:
                flush()
                lines.append("\t.word %s\t/* 0x%05X: was 0x%08X */" % (code_at[w - 1], a, w))
                n_patch += 1
                i += 4
                continue
            if CODE_LO <= w < CODE_HI and (w & ~1) not in code_at:
                report.append("%s 0x%08X: word 0x%08X points into the old code area (not a function start)"
                              % (what, a, w))
            elif CODE_LO <= w < CODE_HI and not w & 1:
                report.append("%s 0x%08X: word 0x%08X = %s without the Thumb bit (left as a number)"
                              % (what, a, w, code_at[w]))
        run.append(data[i])
        i += 1
    flush()
    out.extend(lines)
    return n_patch


# ld (--enable-non-contiguous-regions) fills the code regions in order: a function that does not fit ends a region
# for all that follow, however small. These go straight behind the constants (FLASH_T), so that the big region is not
# ended early with more than 1 KB left. When "free ... at the end" (gccbuild --link) falls far below the free total:
# add the section that ended it (how to find it: gcc/README.md, Free space); .rodata sections can stand here too.
TO_FLASH_T = (".text.CE_Init", ".text.CE_Task09_Step")
CODE_PATTERN = ("EXCLUDE_FILE(*libc.a:* *libc_nano.a:* *libg.a:* *libg_nano.a:* *libgcc.a:* *libm.a:* "
                "*libnosys.a:*) *(.text .text.* .rodata .rodata.* .rodata1)")


def gen_layout(init_a, init_b):
    """The regions for the code and the order they are filled in. The RAM init images have regions of their own at the
    end of the code area (below the pinned constants): the linker does not see what is loaded into a region later, a
    shared one would overflow. The C library goes behind the constants (me3k.ld)."""
    at_b = CONST_LO - ((init_b + 3) & ~3) & ~3
    at_a = at_b - ((init_a + 3) & ~3)
    mem = ["/* generated by tools/gcc_gen.py: MEMORY part, the code region and the RAM init images */",
           "  FLASH_V (rx) : ORIGIN = 0x00018000, LENGTH = 0xCC",
           "  FLASH_A0 (rx) : ORIGIN = 0x180CC, LENGTH = 0x%X" % (at_a - 0x180CC),
           "  FLASH_IA (rx) : ORIGIN = 0x%X, LENGTH = 0x%X" % (at_a, at_b - at_a),
           "  FLASH_IB (rx) : ORIGIN = 0x%X, LENGTH = 0x%X" % (at_b, CONST_LO - at_b)]
    sec = ["/* generated by tools/gcc_gen.py: code sections, in the order they are filled */",
           "  .text_big : { %s } > FLASH_T" % " ".join("*(%s)" % n for n in TO_FLASH_T)]
    sec += ["  .text_h%05x : { %s } > FLASH_H_%05X" % (lo, CODE_PATTERN, lo) for lo, hi in CONST_HOLES]
    sec += ["  .text0 : { %s } > FLASH_A0" % CODE_PATTERN]
    (GEN / "layout_memory.ld").write_text("\n".join(mem) + "\n")
    (GEN / "layout_text.ld").write_text("\n".join(sec) + "\n")


def main():
    fw = patched(me3k.firmware())
    syms, _ = me3k.load_symbols()
    code_at = code_names(syms)
    GEN.mkdir(parents=True, exist_ok=True)
    report = []
    hdr = ["/* generated by tools\\gcc_gen.py from ARM.bin - do not edit */", "\t.syntax unified", "\t.thumb"]

    # vectors
    vec = hdr + ["\t.section .vectors,\"a\",%progbits", "\t.global __Vectors", "\t.type __Vectors, %object", "__Vectors:"]
    words = struct.unpack_from("<%dI" % VEC_COUNT, fw, 0)
    vec.append("\t.word 0x%08X\t/* initial SP */" % words[0])
    for k, w in enumerate(words[1:], 1):
        if w == 0:
            vec.append("\t.word 0")
        elif k == 1:
            vec.append("\t.word Reset_Handler\t/* original: 0x%08X (armlib __main) */" % w)
        elif (w & ~1) in code_at:
            vec.append("\t.word %s" % code_at[w & ~1])
        else:
            raise SystemExit("vector %d: 0x%08X is no known function" % (k, w))
    vec.append("\t.size __Vectors, . - __Vectors")
    (GEN / "vectors.S").write_text("\n".join(vec) + "\n")

    # constant data: one section per piece between the holes, and linker regions for both
    out, n_const = list(hdr), 0
    mem = ["/* generated by tools/gcc_gen.py - do not edit: pinned constant pieces and the holes"
           " between them (MEMORY part) */"]
    sec = ["/* generated by tools/gcc_gen.py - do not edit: pinned constant pieces"
           " */"]
    for lo, hi in const_pieces():
        out += ["", "\t.section .me3k_const_%05x,\"a\",%%progbits" % lo, "\t.p2align 1"]
        if lo == CONST_LO:
            out += ["\t.global __me3k_const_start", "__me3k_const_start:\t/* 0x%05X */" % CONST_LO]
        n_const += emit_bytes(out, fw[lo - me3k.FLASH_BASE:hi - me3k.FLASH_BASE], lo, code_at, report, "const")
        mem.append("  FLASH_C_%05X (r) : ORIGIN = 0x%05X, LENGTH = 0x%X" % (lo, lo, hi - lo))
        sec += ["  .me3k_const_%05x 0x%05X : { KEEP(*(.me3k_const_%05x)) } > FLASH_C_%05X" % (lo, lo, lo, lo),
                "  ASSERT(SIZEOF(.me3k_const_%05x) == 0x%X, \"constant data size\")" % (lo, hi - lo)]
    for lo, hi in CONST_HOLES:
        mem.append("  FLASH_H_%05X (rx) : ORIGIN = 0x%05X, LENGTH = 0x%X" % (lo, lo, hi - lo))
    (GEN / "const.S").write_text("\n".join(out) + "\n")
    (GEN / "const_memory.ld").write_text("\n".join(mem) + "\n")
    (GEN / "const_sections.ld").write_text("\n".join(sec) + "\n")

    # RAM initial values + startup tables
    out = list(hdr)
    copy, zero = [], []
    n_ram = 0
    for e in range(me3k.REGION_TABLE[0], me3k.REGION_TABLE[1], 16):
        load, exe, size, fn = struct.unpack_from("<IIII", fw, e - me3k.FLASH_BASE)
        if fn == me3k.DECOMPRESS:
            sec = ".me3k_init_%08x" % exe
            raw = me3k.decompress1(fw, load - me3k.FLASH_BASE, size)
            out += ["\t.section %s,\"aw\",%%progbits" % sec, "\t.p2align 2"]
            n_ram += emit_bytes(out, raw, exe, code_at, report, "ram")
            copy.append((exe, size))
        elif fn == me3k.ZEROINIT:
            zero.append((exe, size))
        else:
            raise SystemExit("region table entry 0x%X: unknown function 0x%X" % (e, fn))
    out += ["\t.section .rodata.me3k_tables,\"a\",%progbits", "\t.p2align 2",
            "\t.global __me3k_copy_table", "__me3k_copy_table:\t/* lma, vma, bytes */"]
    for exe, size in copy:
        out.append("\t.word __me3k_lma_%08x, 0x%08X, 0x%X" % (exe, exe, size))
    out += ["\t.word 0, 0, 0", "\t.global __me3k_zero_table", "__me3k_zero_table:\t/* address, bytes */"]
    for exe, size in zero:
        out.append("\t.word 0x%08X, 0x%X" % (exe, size))
    out.append("\t.word 0, 0")
    (GEN / "ramdata.S").write_text("\n".join(out) + "\n")

    # linker fragment: init sections (VMA = original address, LMA in flash) + pinned symbols
    ld = ["/* generated by tools/gcc_gen.py - do not edit: original RAM init regions (INCLUDEd in SECTIONS) */"]
    for exe, size in copy:
        ld += ["  .me3k_init_%08x 0x%08X : { KEEP(*(.me3k_init_%08x)) } AT > %s" % (exe, exe, exe, "FLASH_INIT_A" if size > 0x1000 else "FLASH_INIT_B"),
               "  __me3k_lma_%08x = LOADADDR(.me3k_init_%08x);" % (exe, exe),
               "  ASSERT(SIZEOF(.me3k_init_%08x) == 0x%X, \"RAM init size\")" % (exe, size)]
    (GEN / "init_sections.ld").write_text("\n".join(ld) + "\n")
    missing = NOT_PINNED - {s.name for s in syms.values()}
    if missing:
        sys.exit("NOT_PINNED: not symbols of symbols.txt: %s" % ", ".join(sorted(missing)))
    lines = ["/* generated by tools\\gcc_gen.py - do not edit: original addresses of the data symbols */"]
    n_prov = 0
    for s in sorted(syms.values(), key=lambda s: s.addr):
        if s.is_code or not IDENT.match(s.name):
            continue
        if CODE_LO <= s.addr < CODE_HI:
            report.append("data symbol %s at 0x%05X lies in the old code area (not pinned)" % (s.name, s.addr))
            continue
        if in_hole(s.addr) or s.name in NOT_PINNED:   # not pinned any more
            continue
        lines.append("PROVIDE(%s = 0x%08X);" % (s.name, s.addr))
        n_prov += 1
    (GEN / "symbols.ld").write_text("\n".join(lines) + "\n")
    init_a = sum(size for exe, size in copy if size > 0x1000)
    init_b = sum(size for exe, size in copy if size <= 0x1000)
    gen_layout(init_a, init_b)
    (GEN / "report.txt").write_text("\n".join(report) + "\n")
    print("const 0x%05X..0x%05X (%d bytes, %d of them holes, %d code pointers); RAM init %s (%d code pointers); "
          "zero %s; %d pinned data symbols; %d report lines in gcc\\gen\\report.txt"
          % (CONST_LO, CONST_HI, CONST_HI - CONST_LO, sum(hi - lo for lo, hi in CONST_HOLES), n_const,
             ", ".join("0x%08X+0x%X" % c for c in copy), n_ram,
             ", ".join("0x%08X+0x%X" % z for z in zero), n_prov, len(report)))


if __name__ == "__main__":
    main()
