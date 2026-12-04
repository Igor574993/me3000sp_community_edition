# SPDX-License-Identifier: 0BSD
"""Shared helpers for the ME3000SP ARM.bin matching-decompilation tools.

Toolchain: ARM Compiler 5.06u7 (build 960) under the local Keil MDK-Lite licence. Objects are
only ever read back through Arm's own fromelf (MDK-Lite objects are in an Arm-only format).
Standard library only.
"""
from __future__ import annotations

import hashlib
import os
import re
import struct
import subprocess
from dataclasses import dataclass, field
from pathlib import Path

RE = Path(__file__).resolve().parent.parent
DECOMP = RE / "tools" / "initial_decompilation"   # the tools of the initial decompilation
FW_PATH = RE.parent / "reference" / "firmware_V360" / "ES3000firmware" / "ARM.bin"
FW_SHA256 = "6ae23c9e722b562c28b81bd228a6a06be78c5000cb1e5b9633bdd146448d130e"
FLASH_BASE = 0x18000

# Only needed for the byte-matching proof (verify); override with ME3K_ARMCC_BIN / ME3K_KEIL_MAPPINGS.
ARMCC_BIN = Path(os.environ.get("ME3K_ARMCC_BIN", r"C:\Tools\ARM_Compiler_5.06u7\bin"))
KEIL_MAPPINGS = os.environ.get("ME3K_KEIL_MAPPINGS", r"C:\Tools\Keil_v5\ARM\sw\mappings")
# Calibrated: byte-exact on NXP driver code and Sofar application code only at -O0.
CFLAGS = ["--cpu=Cortex-M3", "-O0", "--c99", "--split_sections", "--apcs=interwork", "-D__MICROLIB", "-c"]
INCLUDES = [f"-I{RE / 'include'}", f"-I{RE / 'include' / 'nxp'}"]
SYMBOLS = RE / "config" / "symbols.txt"
OBJ_DIR = RE / "build" / "obj"


def tool_env() -> dict:
    env = os.environ.copy()
    env["ARM_PRODUCT_PATH"] = KEIL_MAPPINGS
    env["ARM_TOOL_VARIANT"] = "mdk_lite"
    return env


def firmware() -> bytes:
    data = FW_PATH.read_bytes()
    if hashlib.sha256(data).hexdigest() != FW_SHA256:
        raise SystemExit(f"original ARM.bin hash changed: {FW_PATH}")
    return data


# Scatter-load region table (from the adr in __scatterload at 0x180D4): 16-byte entries
# {load, exec, size, handler}. Handler 0x18108 = armlink __decompress1 (RW data), 0x18164 = zero-init.
REGION_TABLE = (0x6D238, 0x6D288)
DECOMPRESS, ZEROINIT = 0x18108, 0x18164


def decompress1(src: bytes, pos: int, size: int) -> bytes:
    """armlink __decompress1 (the routine at 0x18108), output length `size`."""
    out = bytearray()
    while len(out) < size:
        t = src[pos]; pos += 1
        n = t & 7
        if n == 0:
            n = src[pos]; pos += 1
        m = t >> 4
        if m == 0:
            m = src[pos]; pos += 1
        for _ in range(n - 1):
            out.append(src[pos]); pos += 1
        if t & 8:
            back = src[pos]; pos += 1
            for _ in range(m + 2):
                out.append(out[-back])
        else:
            out.extend(b"\0" * m)
    return bytes(out[:size])


_RAM: list[tuple[int, bytes]] | None = None


def ram_init(fw: bytes) -> list[tuple[int, bytes]]:
    """Initial RAM contents after __scatterload: [(exec address, bytes)], zero-init included."""
    global _RAM
    if _RAM is None:
        _RAM = []
        for e in range(REGION_TABLE[0], REGION_TABLE[1], 16):
            load, exe, size, fn = struct.unpack_from("<IIII", fw, e - FLASH_BASE)
            if fn == DECOMPRESS:
                _RAM.append((exe, decompress1(fw, load - FLASH_BASE, size)))
            elif fn == ZEROINIT:
                _RAM.append((exe, bytes(size)))
    return _RAM


def read_mem(fw: bytes, addr: int, n: int) -> bytes | None:
    """n bytes at a flash address or (initial value) at a RAM address, else None."""
    if in_flash(fw, addr) and in_flash(fw, addr + n - 1):
        return fw[addr - FLASH_BASE:addr - FLASH_BASE + n]
    for exe, data in ram_init(fw):
        if exe <= addr and addr + n <= exe + len(data):
            return data[addr - exe:addr - exe + n]
    return None


LANG_COUNT, LANG_EN = 10, 1      # text tables: const char *t[10], [0] Chinese (GB2312), [1] English


def lang_text(fw: bytes, addr: int) -> str | None:
    """English entry of a RAM text table (array of 10 flash string pointers), else None."""
    raw = read_mem(fw, addr, LANG_COUNT * 4) if not in_flash(fw, addr) else None
    if not raw:
        return None
    ptrs = struct.unpack(f"<{LANG_COUNT}I", raw)
    if not all(in_flash(fw, p) for p in ptrs):
        return None
    return c_string(fw, ptrs[LANG_EN], 60)


def lang_text_note(fw: bytes, addr: int) -> str:
    s = lang_text(fw, addr)
    return f' txt"{s}"' if s else ""


def compile_c(src: Path, obj: Path) -> tuple[bool, list[str]]:
    """Compile with the calibrated flags. Returns (ok, diagnostic lines)."""
    obj.parent.mkdir(parents=True, exist_ok=True)
    if src.suffix.lower() == ".s":          # hand-written assembly (startup, uC/OS port): armasm
        cmd = [str(ARMCC_BIN / "armasm.exe"), "--cpu=Cortex-M3", "--apcs=interwork", "-o", str(obj), str(src)]
    else:
        cmd = [str(ARMCC_BIN / "armcc.exe"), *CFLAGS, *INCLUDES, "-o", str(obj), str(src)]
    p = subprocess.run(cmd, capture_output=True, text=True, env=tool_env())
    msgs = [l for l in (p.stdout + p.stderr).splitlines() if l.strip()]
    return p.returncode == 0, msgs


@dataclass
class Insn:
    off: int
    hex: str          # as printed by fromelf (Thumb-2: hw1hw2)
    mnemonic: str
    text: str
    size: int


@dataclass
class Reloc:
    offset: int
    type: str
    sym: str


@dataclass
class Section:
    name: str                      # function name (section 'i.<name>')
    data: bytearray = field(default_factory=bytearray)
    insns: list[Insn] = field(default_factory=list)
    relocs: list[Reloc] = field(default_factory=list)


_SEC = re.compile(r"^\*\* Section #(\d+) '([^']+)' \((\w+)\)(.*)$")
_LINE = re.compile(r"^\s+0x([0-9a-f]{8}):\s+([0-9a-f]+)\s+.{1,4}\s+(\S+)\s*(.*)$")
_SYMROW = re.compile(r"^\s+\d+\s+(\S+)\s+0x([0-9a-f]{8})\s+(\w+)\s+(\d+|Abs|Ref)\s+(\S+)\s+\S+\s*(?:0x([0-9a-f]+))?")
_SYM = re.compile(r"^\s+\d+\s+(\w+)\s+0x[0-9a-f]{8}\s+\w+\s+\d+\s+(\w+)?\s*(Code)\s+\w+\s+0x([0-9a-f]+)")
_REL = re.compile(r"^\s+\d+\s+0x([0-9a-f]{8})\s+\d+\s+(R_ARM_\w+)\s+\d+\s+(.+?)\s+(Ref|#\d+.*)$")


def read_object(obj: Path) -> dict[str, Section]:
    """Executable sections of an object, with bytes, disassembly and relocations: one per 'i.<fn>'
    section (armcc --split_sections); other code sections (embedded __asm functions in .emb_text,
    armasm AREAs) are split at their global symbols."""
    out = subprocess.run([str(ARMCC_BIN / "fromelf.exe"), "--cpu=Cortex-M3", "--text", "-c", "-r", "-s", str(obj)],
                         capture_output=True, text=True, env=tool_env()).stdout
    secs: dict[str, Section] = {}
    multi: dict[int, Section] = {}                 # section index -> whole non-i. code section
    cur: Section | None = None
    rel_for: Section | None = None
    by_name: dict[str, Section] = {}
    glob: list[tuple[int, int, str, int]] = []     # (section index, value, name, size)
    for line in out.splitlines():
        m = _SEC.match(line)
        if m:
            idx, name, typ, flags = int(m.group(1)), m.group(2), m.group(3), m.group(4)
            cur, rel_for = None, None
            if typ == "SHT_PROGBITS" and "SHF_EXECINSTR" in flags:
                if name.startswith("i."):
                    cur = secs.setdefault(name[2:], Section(name[2:]))
                else:
                    cur = multi.setdefault(idx, Section(name))
                by_name[name] = cur
            elif typ == "SHT_REL" and name.startswith(".rel"):
                rel_for = by_name.get(name[4:])
            continue
        ms = _SYMROW.match(line)
        if ms:
            if ms.group(3) == "Gb" and ms.group(4).isdigit():
                glob.append((int(ms.group(4)), int(ms.group(2), 16) & ~1, ms.group(1), int(ms.group(6) or "0", 16)))
            continue
        if cur is not None:
            m = _LINE.match(line)
            if m:
                off, hx, mn, rest = int(m.group(1), 16), m.group(2), m.group(3), m.group(4)
                if mn.startswith("DCD"):
                    b = struct.pack("<I", int(hx, 16))
                elif mn.startswith("DCB"):
                    b = bytes([int(hx, 16)])
                elif len(hx) == 4:
                    b = struct.pack("<H", int(hx, 16))
                elif len(hx) == 8:
                    b = struct.pack("<HH", int(hx[:4], 16), int(hx[4:], 16))
                else:
                    raise ValueError(f"unparsed fromelf line: {line}")
                cur.data += b
                cur.insns.append(Insn(off, hx, mn, f"{mn} {rest}".strip(), len(b)))
                continue
        if rel_for is not None:
            m = _REL.match(line)
            if m:
                rel_for.relocs.append(Reloc(int(m.group(1), 16), m.group(2), m.group(3).strip()))
    for idx, whole in multi.items():
        labels = sorted((v, n, sz) for i, v, n, sz in glob if i == idx)
        ends = [v for v, _, _ in labels[1:]] + [len(whole.data)]
        for (o, name, sz), e in zip(labels, ends):
            if whole.name == ".emb_text" and sz:      # __asm functions: own size (alignment pad after)
                e = min(e, o + sz)
            s = Section(name, bytearray(whole.data[o:e]))
            s.insns = [Insn(i.off - o, i.hex, i.mnemonic, i.text, i.size) for i in whole.insns if o <= i.off < e]
            s.relocs = [Reloc(r.offset - o, r.type, r.sym) for r in whole.relocs if o <= r.offset < e]
            if not name.startswith("__asm__"):      # CMSIS core_cm3.h static __asm helpers
                secs[name] = s
    return secs


@dataclass
class Sym:
    name: str
    addr: int
    is_code: bool


def load_symbols() -> tuple[dict[str, Sym], list[int]]:
    syms: dict[str, Sym] = {}
    for n, raw in enumerate(SYMBOLS.read_text().splitlines(), 1):
        line = raw.split("#", 1)[0].strip()
        if not line:
            continue
        a, name, kind = line.split()[:3]
        if name in syms:
            raise SystemExit(f"{SYMBOLS}:{n}: duplicate symbol {name}")
        syms[name] = Sym(name, int(a, 16), kind == "code")
    starts = sorted({s.addr for s in syms.values() if s.is_code})
    return syms, starts


def slot_end(addr: int, starts: list[int], flash_end: int) -> int:
    for a in starts:
        if a > addr:
            return a
    return flash_end


def thumb_branch_target(fw: bytes, off: int, place: int) -> int:
    """Target of a Thumb-2 BL / B.W encoded at file offset `off`, instruction address `place`."""
    hw1, hw2 = struct.unpack_from("<HH", fw, off)
    s = (hw1 >> 10) & 1
    j1, j2 = (hw2 >> 13) & 1, (hw2 >> 11) & 1
    i1, i2 = 1 - (j1 ^ s), 1 - (j2 ^ s)
    imm = (s << 24) | (i1 << 23) | (i2 << 22) | ((hw1 & 0x3FF) << 12) | ((hw2 & 0x7FF) << 1)
    if s:
        imm -= 1 << 25
    return (place + 4 + imm) & 0xFFFFFFFF


@dataclass
class GInsn:
    """One instruction from Ghidra's export (out/instructions.tsv)."""
    addr: int
    size: int
    hex: str
    mnemonic: str
    operands: str
    function: str


def ghidra_insns() -> list[GInsn]:
    rows = []
    with open(RE / "out" / "instructions.tsv", newline="", encoding="utf-8") as f:
        next(f)
        for line in f:
            p = line.rstrip("\r\n").split("\t")
            if len(p) >= 6:
                rows.append(GInsn(int(p[0], 16), int(p[1]), p[2], p[3], p[4], p[5]))
    return rows


def function_insns(rows: list[GInsn], entry: int) -> list[GInsn]:
    """Contiguous Ghidra rows of the function that starts at entry (by its function column)."""
    idx = next((i for i, r in enumerate(rows) if r.addr == entry), None)
    if idx is None:
        raise SystemExit(f"no instruction at 0x{entry:X} in out/instructions.tsv")
    fn = rows[idx].function
    out = []
    for r in rows[idx:]:
        if r.function != fn:
            break
        out.append(r)
    return out


def word(fw: bytes, addr: int) -> int:
    return struct.unpack_from("<I", fw, addr - FLASH_BASE)[0]


def in_flash(fw: bytes, addr: int) -> bool:
    return FLASH_BASE <= addr < FLASH_BASE + len(fw)


def c_string(fw: bytes, addr: int, limit: int = 80) -> str | None:
    """Printable NUL-terminated string at a flash address (>= 3 chars), else None."""
    if not in_flash(fw, addr):
        return None
    o = addr - FLASH_BASE
    end = fw.find(b"\0", o, o + limit)
    s = fw[o:end if end >= 0 else o + limit]
    if len(s) >= 3 and all(32 <= c < 127 for c in s):
        return s.decode() + ("" if end >= 0 else "...")
    return None


_PERIPH: dict[int, str] | None = None


def peripherals() -> dict[int, str]:
    """Peripheral base address -> 'LPC_UART2' etc., from include/nxp/LPC17xx.h."""
    global _PERIPH
    if _PERIPH is None:
        vals: dict[str, int] = {}
        for m in re.finditer(r"#define\s+(LPC_\w+_BASE)\s+\((.*?)\)\s*$",
                             (RE / "include" / "nxp" / "LPC17xx.h").read_text(errors="replace"), re.M):
            expr = re.sub(r"(0x[0-9A-Fa-f]+)UL", r"\1", m.group(2))
            expr = re.sub(r"LPC_\w+_BASE", lambda n: str(vals.get(n.group(0), "None")), expr)
            if re.fullmatch(r"[0-9xA-Fa-f +]+", expr):
                vals[m.group(1)] = eval(expr)        # only hex literals and '+' reach here
        skip = {"LPC_FLASH_BASE", "LPC_RAM_BASE", "LPC_AHBRAM0_BASE", "LPC_AHBRAM1_BASE",
                "LPC_APB0_BASE", "LPC_APB1_BASE", "LPC_AHB_BASE", "LPC_CM3_BASE"}
        _PERIPH = {v: k[:-5] for k, v in vals.items() if k not in skip}
    return _PERIPH


class Symbolizer:
    """Address -> 'name' or 'name+0xNN' using symbols.txt (data offsets up to max_off)."""

    def __init__(self, syms: dict[str, Sym] | None = None, max_off: int = 0x1000):
        syms = syms or load_symbols()[0]
        self.code = {s.addr: s.name for s in syms.values() if s.is_code}
        self.data = sorted((s.addr, s.name) for s in syms.values() if not s.is_code)
        self.exact = {a: n for a, n in self.data}
        self.max_off = max_off

    def code_name(self, addr: int) -> str | None:
        return self.code.get(addr & ~1)

    def data_name(self, addr: int) -> str | None:
        if addr in self.exact:
            return self.exact[addr]
        lo, hi = 0, len(self.data)
        while lo < hi:
            mid = (lo + hi) // 2
            if self.data[mid][0] <= addr:
                lo = mid + 1
            else:
                hi = mid
        if lo and addr - self.data[lo - 1][0] <= self.max_off:
            a, n = self.data[lo - 1]
            return f"{n}+0x{addr - a:X}"
        return None

    def describe(self, fw: bytes, value: int) -> str:
        """Best guess for a literal-pool word: code symbol, data symbol, string or constant."""
        if value & 1 and self.code_name(value):
            return f"&{self.code_name(value)}"
        n = self.code.get(value) or self.exact.get(value)
        if n:
            return f"&{n}"
        s = c_string(fw, value)
        if s:                      # a string beats 'table+offset' (e.g. text after ExCvt)
            return f'"{s}"'
        n = self.data_name(value)
        if n:
            at = f" @{value:X}" if "+0x" in n else ""   # raw address for g_unk_/k_unk_ names
            return f"&{n}{at}" + lang_text_note(fw, value)
        if 0x40000000 <= value < 0x50000000 or 0xE0000000 <= value or 0x2009C000 <= value < 0x200A0000:
            per = peripherals()
            base = max((b for b in per if b <= value), default=None)
            if base is not None and value - base < 0x4000:
                off = value - base
                return f"0x{value:08X} ({per[base]}{f'+0x{off:X}' if off else ''})"
            return f"0x{value:08X} (peripheral)"
        note = lang_text_note(fw, value)
        if note:
            return f"0x{value:08X}{note}"
        return f"0x{value:X} ({value})"


def resolve_function(arg: str, syms: dict[str, Sym] | None = None) -> tuple[str, int]:
    """Function name or 0xADDR -> (name, entry address)."""
    syms = syms or load_symbols()[0]
    if arg in syms:
        return arg, syms[arg].addr
    try:
        a = int(arg, 16)
    except ValueError:
        raise SystemExit(f"{arg}: not in symbols.txt and not a hex address")
    for s in syms.values():
        if s.is_code and s.addr == a:
            return s.name, a
    return f"FUN_{a:08x}", a



_POOL_SYM = re.compile(r"\[pc,#-?\d+\]\s*;\s*\[(\w+) = 0x[0-9a-f]+\] = \S+")
_POOL_CONST = re.compile(r"\[pc,#-?\d+\]\s*;\s*\[0x[0-9a-f]+\] = (0x[0-9a-f]+|\d+)")
_BRANCH = re.compile(r"\{pc\}[+-]0x[0-9a-f]+ ; (0x[0-9a-f]+)")


def compact(text: str) -> str:
    """fromelf instruction text -> short form: 'LDR r0,=g_x', 'B 0x2c', single spaces."""
    t = _POOL_SYM.sub(r"=\1", text)
    t = _POOL_CONST.sub(r"=\1", t)
    t = _BRANCH.sub(r"\1", t)
    return re.sub(r"\s+", " ", t).strip()


_GABS = re.compile(r"\[0x([0-9a-f]+)\]$")


def ghidra_compact(fw: bytes, sym: "Symbolizer", r: GInsn) -> str:
    """Ghidra row -> 'ldr r0,=g_x' / 'bl Callee' (same style as compact())."""
    ops = r.operands
    m = _GABS.search(ops)
    if m and r.mnemonic.startswith("ldr") and in_flash(fw, int(m.group(1), 16)):
        d = sym.describe(fw, word(fw, int(m.group(1), 16)))
        ops = ops[:m.start()] + "=" + d.lstrip("&").split(" (")[0]
    elif r.mnemonic in ("bl", "b.w") and ops.startswith("0x"):
        ops = sym.code_name(int(ops, 16)) or ops
    return f"{r.mnemonic} {ops}"


def fw_halfwords(fw: bytes, addr: int, size: int) -> str:
    """Firmware bytes at addr formatted like fromelf (per-halfword big-endian hex)."""
    o = addr - FLASH_BASE
    if size == 2:
        return f"{struct.unpack_from('<H', fw, o)[0]:04x}"
    if size == 4:
        a, b = struct.unpack_from("<HH", fw, o)
        return f"{a:04x}{b:04x}"
    return fw[o:o + size].hex()
