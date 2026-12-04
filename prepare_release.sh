#!/bin/sh
# SPDX-License-Identifier: 0BSD
# Compile, test and package a release into release/UPLOAD_v<version>/ (nothing is published).
# Options and what it does: firmware/tools/mkrelease.py, docs/releasing.md.
exec "$(dirname "$0")/firmware/tb" mkrelease "$@"
