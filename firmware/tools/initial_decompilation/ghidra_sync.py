# SPDX-License-Identifier: 0BSD
"""Pushes config/symbols.txt into the Ghidra project and re-exports out/ in one headless run:
Me3kApplySymbols -> Me3kExport (functions.csv, decompiled.c, summary) -> Me3kInsns
(instructions.tsv, used by dis/shape/compare/offsets/calls). Finds JDK 25 itself (Ghidra 12.2
needs it; JAVA_HOME is not always inherited by the shell). Takes about a minute.

usage: python tools/initial_decompilation/ghidra_sync.py
"""
import os as _os, sys as _sys
_sys.path.insert(1, _os.path.dirname(_os.path.dirname(_os.path.abspath(__file__))))   # firmware/tools: me3k.py and the build tools
import os
import re
import subprocess
import sys
from pathlib import Path

import me3k

GHIDRA = Path(os.environ.get("GHIDRA_INSTALL_DIR", r"C:\Tools\ghidra_12.2_PUBLIC"))


def java_home() -> str:
    cands = [os.environ.get("JAVA_HOME", "")]
    try:
        import winreg
        with winreg.OpenKey(winreg.HKEY_LOCAL_MACHINE,
                            r"SYSTEM\CurrentControlSet\Control\Session Manager\Environment") as k:
            cands.append(winreg.QueryValueEx(k, "JAVA_HOME")[0])
    except OSError:
        pass
    cands += sorted(map(str, Path(r"C:\Program Files\Eclipse Adoptium").glob("jdk-25*")), reverse=True)
    for c in cands:
        if c and (Path(c) / "bin" / "java.exe").exists() and re.search(r"jdk-(2[5-9]|[3-9]\d)", c):
            return c.rstrip("\\")
    raise SystemExit("JDK 25+ not found (set JAVA_HOME)")


def main():
    env = os.environ.copy()
    env["JAVA_HOME"] = java_home()
    env["PATH"] = str(Path(env["JAVA_HOME"]) / "bin") + os.pathsep + env["PATH"]
    out = me3k.RE / "out"
    cmd = [str(GHIDRA / "support" / "analyzeHeadless.bat"), str(me3k.RE / "ghidra_project"), "me3000sp",
           "-process", "ARM.bin", "-noanalysis", "-scriptPath", str(me3k.RE / "scripts"),
           "-postScript", "Me3kApplySymbols.java", str(me3k.SYMBOLS),
           "-postScript", "Me3kExport.java", str(out),
           "-postScript", "Me3kInsns.java", str(out / "instructions.tsv")]
    p = subprocess.run(cmd, capture_output=True, text=True, env=env, cwd=me3k.RE)
    log = (p.stdout + p.stderr).splitlines()
    for l in log:
        if re.search(r"Me3k\w+\.java>|ERROR|Exception", l) and "REPORT" not in l:
            print(l.strip())
    if p.returncode != 0 or any("ERROR" in l for l in log):
        raise SystemExit(f"analyzeHeadless failed (exit {p.returncode})")
    print("Ghidra synced; out/ re-exported")


if __name__ == "__main__":
    main()
