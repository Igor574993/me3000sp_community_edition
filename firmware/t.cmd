@echo off
rem SPDX-License-Identifier: 0BSD
rem Run a project tool: t <tool> [args]  (stderr merged, no PowerShell error records)
rem Python: ME3K_PYTHON from local.cmd next to this file (machine-specific, not in git),
rem else "python" from PATH.
if exist "%~dp0local.cmd" call "%~dp0local.cmd"
if not defined ME3K_PYTHON set "ME3K_PYTHON=python"
"%ME3K_PYTHON%" "%~dp0tools\_run.py" %* 2>&1
