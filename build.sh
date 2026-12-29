#!/bin/sh
# SPDX-License-Identifier: 0BSD
# Build the Community Edition image, run the static checks and package it into release/.
# Extra arguments go to firmware/tools/release.py (e.g. --define NAME).
exec "$(dirname "$0")/firmware/tb" release --check "$@"
