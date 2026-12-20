/* SPDX-License-Identifier: 0BSD */
/* Linker script of the arm-none-eabi-gcc build of the ME3000SP application (LPC1768, behind a
 * bootloader at 0x0..0x17FFF). Layout:
 *   0x18000  vector table (same entries as the original)
 *   ...      application code + its constants, and the RAM init images (below the pinned
 *            constant area)
 *   0x59DCA  the original constant data, byte for byte (gcc\gen\const.S): fonts, menu texts,
 *            tables; data pointers in it and in the RAM init data stay valid because it does
 *            not move; the few code pointers in it are relocated symbols. A few blocks nothing
 *            uses any more are holes filled with code (CONST_HOLES in tools\gcc_gen.py).
 *   0x6D238  the C library, the .data image, then more application code
 *   0x77FE0  the Community Edition marker, 32 bytes (gcc\version.h): the end of the image
 *   The image always ends at 0x78000 (393,216 bytes, gaps 0xFF), the end of flash sector
 *   0x70000..0x77FFF, where Sofar's longest image ends too, V3.00 (at 0x758F8, the end up to
 *   CE 4.1; V2.90: 0x754F4; V3.64: 0x6EB28, the end up to CE 1.6): the boot loader programs no
 *   sector that Sofar's images did not use. Both known boot loaders take up to 0x7FFFF.
 * RAM: every data symbol of symbols.txt keeps its original address (gen\symbols.ld); the RAM
 * init regions of the original are recreated at their original addresses (gen\init_sections.ld).
 * The runtime's own variables (newlib, FatFs statics), the stacks of Task11 and Task12 and the
 * heap use RAM the original left unused: 0x100060A0..0x100077FF and 0x200820A0..0x20083FFF
 * (RAM1F, RAM2F below). */

ENTRY(Reset_Handler)

MEMORY
{
  /* vector table + application code regions (gen/<layout>/layout_memory.ld: one region, or
   * regions around the emulator islands) */
  INCLUDE layout_memory.ld
  /* the pinned constant pieces and the holes between them */
  INCLUDE gen/const_memory.ld
  FLASH_T (rx) : ORIGIN = 0x0006D238, LENGTH = 0x00077FE0 - 0x0006D238
  FLASH_M (r)  : ORIGIN = 0x00077FE0, LENGTH = 0x20
  RAM1    (rw) : ORIGIN = 0x10000000, LENGTH = 0x8000
  RAM2    (rw) : ORIGIN = 0x2007C000, LENGTH = 0x8000
  RAM1F   (rw) : ORIGIN = 0x100060A0, LENGTH = 0x10007800 - 0x100060A0
  RAM2F   (rw) : ORIGIN = 0x200820A0, LENGTH = 0x20084000 - 0x200820A0
}

INCLUDE layout_alias.ld
INCLUDE gen/symbols.ld

/* armlib names used by the sources -> newlib */
MemCopy = memcpy;           /* 0x18942 in the original: memcpy (dst, src, n) */
__2sprintf = sprintf;

SECTIONS
{
  .vectors 0x00018000 :
  {
    KEEP(*(.vectors))
  } > FLASH_V

  /* the C / compiler libraries first, behind the constants (only library members match here,
   * so they are placed before the application code takes the rest of FLASH_T) */
  .text_lib :
  {
    *libc.a:*(.text .text.* .rodata .rodata.*)
    *libc_nano.a:*(.text .text.* .rodata .rodata.*)
    *libg.a:*(.text .text.* .rodata .rodata.*)
    *libg_nano.a:*(.text .text.* .rodata .rodata.*)
    *libgcc.a:*(.text .text.* .rodata .rodata.*)
    *libm.a:*(.text .text.* .rodata .rodata.*)
    *libnosys.a:*(.text .text.* .rodata .rodata.*)
    *(.glue_7) *(.glue_7t) *(.vfp11_veneer) *(.v4_bx)
    . = ALIGN(4);
  } > FLASH_T

  .ARM.extab : { *(.ARM.extab* .gnu.linkonce.armextab.*) } > FLASH_T
  .ARM.exidx :
  {
    __exidx_start = .;
    *(.ARM.exidx* .gnu.linkonce.armexidx.*)
    __exidx_end = .;
  } > FLASH_T

  /* the .data image right behind the library: it must have its place in FLASH_T before the
   * application code can take the rest of that region */
  .data :
  {
    . = ALIGN(4);
    __data_start = .;
    *(.data .data.*)
    . = ALIGN(4);
    __data_end = .;
  } > RAM1F AT > FLASH_T
  __data_lma = LOADADDR(.data);

  .bss (NOLOAD) :
  {
    . = ALIGN(4);
    __bss_start = .;
    *(.bss .bss.* COMMON)
    . = ALIGN(4);
    __bss_end = .;
  } > RAM1F

  /* application code and constants; islands layout: also the emulator islands at their
   * original addresses */
  INCLUDE layout_text.ld

  /* the pinned constants, and code in the holes between them */
  INCLUDE gen/const_sections.ld

  /* whatever application code is left: behind the C library */
  .text_tail :
  {
    *(.text .text.*)
    *(.rodata .rodata.* .rodata1)
  } > FLASH_T

  /* the last 32 bytes of the image: "FWR_COMM_ED_v<version> DSP_<version>" (gcc/version.h,
   * object in gcc/port/ce_banner.c). The free end of FLASH_T before it is 0xFF. */
  .ce_marker 0x00077FE0 :
  {
    KEEP(*(.ce_marker))
  } > FLASH_M
  ASSERT(SIZEOF(.ce_marker) == 0x20, "Community Edition marker: 32 bytes")

  INCLUDE gen/init_sections.ld

  /* CE_MODIFIED: the stacks of Task11 and Task12 (src/app/main.c), Task12 lowest */
  .stacks (NOLOAD) :
  {
    . = ALIGN(8);
    KEEP(*(.stacks.task12))
    KEEP(*(.stacks.task11))
  } > RAM2F

  .heap (NOLOAD) :
  {
    . = ALIGN(8);
    __heap_start = .;
    . = ORIGIN(RAM2F) + LENGTH(RAM2F);
    __heap_end = .;
  } > RAM2F
  /* the pinned stacks have no size the linker knows: the enlarged ones must end before their
   * neighbours (include/me3k/os.h); Eeprom_VerifyWrite needs a few KB of heap */
  /* the sizes of include/me3k/os.h: keep in step */
  ASSERT(g_stkTask07 + 384 * 4 <= g_stkTask09, "Task07 stack overlaps Task09's")
  ASSERT(g_stkTask10 + 512 * 4 <= g_stkTask13, "Task10 stack overlaps Task13's")
  ASSERT(__heap_end - __heap_start >= 4096, "heap below 4 KB")
  ASSERT(SIZEOF(.stacks) == 0x800, "the Task11 / Task12 stacks are not in .stacks")

  __image_end = 0x00078000;   /* the marker is the last thing in the image */

  /DISCARD/ : { *(.ARM.attributes.discard) }
}
