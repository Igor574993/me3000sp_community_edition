#!/bin/sh
# Compile, test and package a release into release/UPLOAD_v<version>/ (nothing is published).
# Options and what it does: firmware/tools/mkrelease.py, docs/releasing.md.
exec "$(dirname "$0")/firmware/tb" mkrelease "$@"
