/* SPDX-License-Identifier: 0BSD */
/* ME3000SP Community Edition - version shown on the boot screen (GCC build only).
 * To release a new version: increment ME3K_CE_VERSION here; the build date is added
 * automatically (compile date of gcc/port/ce_banner.c). See gcc/README.md "Version". */
#ifndef ME3K_VERSION_H
#define ME3K_VERSION_H
#define ME3K_CE_VERSION "1.5"
#define ME3K_CE_NAME    "ME3000SP Community Edition"

/* The version the two DSPs must report for this image: the vendor version it is built from
 * (the same four characters as k_fwVersion in the constants, CONST_PATCHES in tools/gcc_gen.py). */
#define ME3K_CE_DSP_VERSION "V364"

/* Marker in the last 32 bytes of the image (ARM.bin, and so the last 32 data bytes of ARM.hex):
 *     FWR_COMM_ED_v<version> DSP_<DSP version>        padded with zero bytes, e.g.
 *     "FWR_COMM_ED_v1.6 DSP_V364"
 * It says "this file is a Community Edition image" to whoever looks at the file: a person
 * (the text is readable at the end of ARM.bin) and the firmware that is asked to install it
 * (gcc/port/ce_menu.c, CE_Update_Start: when the DSPs already run the DSP version named here,
 * their update can be left out). Vendor images do not have it. */
#define ME3K_CE_MARK_PREFIX "FWR_COMM_ED_v"
#define ME3K_CE_MARK_DSP    " DSP_"
#define ME3K_CE_MARK_LEN    32
#define ME3K_CE_MARK_TEXT   ME3K_CE_MARK_PREFIX ME3K_CE_VERSION ME3K_CE_MARK_DSP ME3K_CE_DSP_VERSION
#endif
