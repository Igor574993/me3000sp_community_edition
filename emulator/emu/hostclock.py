# SPDX-License-Identifier: 0BSD
"""The host clock, as the emulator reads it.

Set ME3K_FIXED_CLOCK to Unix seconds and the emulated clock chip starts at that moment and the
DSP model's PV curve follows emulated time from it: two runs then see the same dates and times, and
can be compared byte for byte (firmware/tools/abcheck.py). Unset, everything reads the host clock as
before. Read once, when the emulator is imported."""
import os
import time

_FIXED = float(os.environ["ME3K_FIXED_CLOCK"]) if os.environ.get("ME3K_FIXED_CLOCK") else None


def fixed():
    """ME3K_FIXED_CLOCK as seconds, or None"""
    return _FIXED


def now():
    """Seconds since the epoch: the fixed start, or the host clock"""
    f = fixed()
    return time.time() if f is None else f
