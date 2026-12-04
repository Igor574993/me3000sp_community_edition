/* SPDX-License-Identifier: 0BSD */
/* Linker script of the arm-none-eabi-gcc build of the ME3000SP application (LPC1768, behind a
 * bootloader at 0x0..0x17FFF). Layout:
 *   0x18000  vector table (same entries as the original)
 *   ...      application code + its constants (must end below the pinned constant area)
 *   0x59DCA  the original constant data, byte for byte (gcc\gen\const.S): fonts, menu texts,
 *            tables; data pointers in it and in the RAM init data stay valid because it does
 *            not move; the few code pointers in it are relocated symbols
 *   0x6D240  the Community Edition marker, 32 bytes (gccersion.h): the end of the image
 *   The C library code and the RAM init images sit in the free end of the code area, so the
 *   image ends right after the constants, at 0x6D260, and is shorter than the original
 *   (354,508 bytes): the boot loader programs no flash sector that the original image did not
 *   use.
 * RAM: every data symbol of symbols.txt keeps its original address (gen\symbols.ld); the RAM
 * init regions of the original are recreated at their original addresses (gen\init_sections.ld).
 * The runtime's own variables (newlib, FatFs statics) and the heap use RAM the original left
 * unused: 0x10006094..0x100077FF and 0x20082098..0x20083FFF. */

ENTRY(Reset_Handler)

MEMORY
{
  /* vector table + application code regions (gen/<layout>/layout_memory.ld: one region, or
   * regions around the emulator islands) */
  INCLUDE layout_memory.ld
  FLASH_C (r)  : ORIGIN = 0x00059DCA, LENGTH = 0x0006D238 - 0x00059DCA
  FLASH_M (r)  : ORIGIN = 0x0006D240, LENGTH = 0x20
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

  /* application code and constants (the C / compiler libraries go after the pinned constants);
   * islands layout: also the emulator islands at their original addresses */
  INCLUDE layout_text.ld

  .me3k_const 0x00059DCA :
  {
    KEEP(*(.me3k_const))
  } > FLASH_C
  ASSERT(SIZEOF(.me3k_const) == 0x0006D238 - 0x00059DCA, "constant data size")

  /* the last 32 bytes of the image: "FWR_COMM_ED_v<version> DSP_<version>" (gcc/version.h,
   * object in gcc/port/ce_banner.c). The 8 bytes between the constants and it are 0xFF. */
  .ce_marker 0x0006D240 :
  {
    KEEP(*(.ce_marker))
  } > FLASH_M
  ASSERT(SIZEOF(.ce_marker) == 0x20, "Community Edition marker: 32 bytes")

  .text_lib :
  {
    *(.text .text.*)
    *(.rodata .rodata.*)
    *(.glue_7) *(.glue_7t) *(.vfp11_veneer) *(.v4_bx)
    . = ALIGN(4);
  } > FLASH_LIB

  .ARM.extab : { *(.ARM.extab* .gnu.linkonce.armextab.*) } > FLASH_LIB
  .ARM.exidx :
  {
    __exidx_start = .;
    *(.ARM.exidx* .gnu.linkonce.armexidx.*)
    __exidx_end = .;
  } > FLASH_LIB

  INCLUDE gen/init_sections.ld

  .data :
  {
    . = ALIGN(4);
    __data_start = .;
    *(.data .data.*)
    . = ALIGN(4);
    __data_end = .;
  } > RAM1F AT > FLASH_LIB
  __data_lma = LOADADDR(.data);

  .bss (NOLOAD) :
  {
    . = ALIGN(4);
    __bss_start = .;
    *(.bss .bss.* COMMON)
    . = ALIGN(4);
    __bss_end = .;
  } > RAM1F

  .heap (NOLOAD) :
  {
    . = ALIGN(8);
    __heap_start = .;
    . = ORIGIN(RAM2F) + LENGTH(RAM2F);
    __heap_end = .;
  } > RAM2F

  __image_end = 0x0006D260;   /* the marker after the pinned constants is the last thing in the image */
  ASSERT(LOADADDR(.data) + SIZEOF(.data) <= 0x00059DCA, "init data must end below the constants")

  /DISCARD/ : { *(.ARM.attributes.discard) }
}
