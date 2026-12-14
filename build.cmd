@echo off
rem SPDX-License-Identifier: 0BSD
rem Build the Community Edition image, run the static checks and package it into release\.
rem Extra arguments go to firmware\tools\release.py (e.g. --layout plain).
call "%~dp0firmware\t.cmd" release --check %*
