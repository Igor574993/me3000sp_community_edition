# SPDX-License-Identifier: 0BSD
"""Sofar ME3000SP ARM firmware emulator (LPC17xx / Cortex-M3)."""
import os


def default_image(here):
    """the image when none is given: firmware/ARM.bin next to the scripts (the emulator package of a release has it),
    else Sofar's V3.60 of the repository"""
    own = os.path.join(here, 'firmware', 'ARM.bin')
    if os.path.isfile(own):
        return own
    return os.path.normpath(os.path.join(here, '..', 'reference', 'firmware_V360', 'ES3000firmware', 'ARM.bin'))
