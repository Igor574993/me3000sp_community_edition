@echo off
rem Compile, test and package a release into release\UPLOAD_v(version)\. Nothing is published.
rem Options and what it does: firmware\tools\mkrelease.py, docs\releasing.md.
call "%~dp0firmware\t.cmd" mkrelease %*
