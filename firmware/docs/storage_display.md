# SD card, file system, logs and LCD

**Matched (session 3):** `src\app\spi_ssp0.c` (SSP0_Init, SPI_ReadWriteByte), `src\app\mmc_sd.c`
(the open-source ALIENTEK-style MMC_SD.c driver: SD_GetResponse, SD_Idle_Sta, SD_Init,
SD_ReadSingleBlock, SD_ReceiveData, SD_SendCommand, SD_SendCommand_NoDeassert, SD_WriteSingleBlock,
SPI_InitLegacy, SPI_SetSpeed), `src\app\diskio.c` (FatFs disk_initialize/ioctl/read/status/write,
`Stat` at `0x10000878`). The block functions read and write one 512-byte sector per call. SDHC
uses block addresses, the other card types byte addresses (`SD_Type` `0x2007C3CC`).

**FatFs: matched, `src\fatfs\` = FatFs R0.13a** (59 linked functions, 9 KB; the other functions of
ff.c were dropped by the linker and verify lists them as UNLINKED). It was identified by
`get_ldnumber`, which only R0.13a has in this form; `check_fs` narrowed it to R0.13a..c.
- Configuration (`ffconf.h`): `FF_VOLUMES 2` (cmp #2 in get_ldnumber; `Fsid` 8 bytes after
  `FatFs[]`), `FF_USE_LFN 1` with `FF_MAX_LFN 127` (static `LfnBuf` at `0x10005F94`),
  `FF_CODE_PAGE 437`, `FF_USE_FIND 1`, not read-only, no exFAT / RPATH / reentrancy / lock.
- Sofar's edits: `diskio.h` declares `BYTE count` for disk_read/disk_write (their older diskio.c,
  visible as `and #0xff` before the calls) and `dir_clear` initialises `ibuf = 0`.
- Used API (linked): f_mount, f_open, f_close, f_read, f_write, f_lseek, f_sync, f_opendir,
  f_readdir, f_findfirst, f_findnext, f_stat, f_mkdir. No f_unlink / f_rename / f_printf: logs
  are formatted with sprintf and written with f_write.
- `tools\libmatch.py` placed all of them in one run. Use it for any other library code.

Survey notes below.

Found with `tools\strings.py` (strings + the function that holds or references them) and
`tools\wordrefs.py` (functions whose literal pools hold a peripheral / global address).

## SD card (SPI mode)
- SPI on **SSP0** (`0x40088000`). `FUN_00057bf0` = SSP0 + pin setup (PCONP, PINSEL, GPIO0),
  `FUN_00057c90` = exchange one byte (7 callers, all in the SD layer below).
- SD layer `0x49294..0x49857` (MMC/SD over SPI, the ChaN / NXP example style):
  - `FUN_00049304` = card init: CS = **P0.16** (FIOSET/FIOCLR bit 16), CMD0, CMD8 (0x1AA, CRC 0x87),
    ACMD41 loop (CMD55 0x37 + CMD41 0x29, 400 tries, HCS bit 0x40000000), CMD58 (0x3A) OCR ->
    card type in `0x2007xxxx` (`g_mtx0+4` is a wrong neighbour name: 1 = MMC, 2 = SDv2 byte-addressed,
    4 = SDHC), CMD59 (0x3B) CRC off, CMD16 (0x10) block length 512. `FUN_00049818(n)` sets the SPI clock
    (4 during init, 1 afterwards).
  - `FUN_000495a0` / `FUN_00049638` = send a command (two variants), `FUN_000492ba` = wait ready,
    `FUN_00049534`, `FUN_00049700` = block read / write (to confirm).
  - `FUN_000497dc` touches the legacy SPI block (`0x40020000`) and GPIO0: probably disables it / sets
    the pins, since the SD bus is SSP0.

## File system (FatFs)
- `"FAT32"` at `0x53788` inside `FUN_00053714` (FatFs `check_fs` / mount). The FatFs core is around
  `0x53000..0x56600`: `FUN_0005559e(dir, fno, path, pattern)` = `f_findfirst` (used with
  `"0:/ES3000firmware"`, `"GTX5000S_APP*.bin"`), `FUN_0005557c` is probably `f_close` / `f_closedir`,
  `FUN_000558e4`, `FUN_000555fe`, `FUN_00055d20` = open / read / lseek (to confirm). Identify the
  FatFs release (R0.11+ because of `f_findfirst`) before writing code: then most of it is
  reference source.
- Drive `"0:/"` is used by `FUN_00027164` (USB/SD menu: firmware updates) and `FUN_000272c8`
  (`/ES3000firmware/ARM.bin`: the inverter's own firmware update).

## Log files (CSV on the card)
Filename templates (the date digits are overwritten at run time):

| Template | Function(s) |
|---|---|
| `/2013/Daily/13-11-11_SF.csv` | `FUN_00047a34`, `FUN_00048b18` |
| `/2013/Monthly/2013-11_SF.csv` | `FUN_000478f8`, `FUN_00048318` |
| `/2013/2013_SF.csv` (yearly) | `FUN_00047b80`, `FUN_00048e8c` |
| `/2013/Event/Ev_13-01-01.csv` (+ `"%d,%d,..."` row formats) | `FUN_00048678` |
| `/Italy/Autotest/0001.csv` | `FUN_000481e4` |

Safety reports (text files): `/SafetySTART.txt` `SafetyStart_LoadAndSend`, `/SafetyVolt.txt` `SafetyVolt_LoadAndSend`,
`/SafetyFreq.txt` `SafetyFreq_LoadAndSend`, `/Insulation.txt` `FUN_00027b30`. DSP firmware update:
`/ES3000firmware/DSPM.bin`, `DSPS.bin` in `FUN_0002458c`.

## LCD (parallel 8080-style bus, bit-banged on GPIO)
Matched: `src\app\lcd.c` (one source file, although its functions are spread over 0x4B20C,
0x506FC.. and 0x5426C..0x550C5; the push/pad shapes prove the shared file, see README rules).
- `LCD_BusWrite(d)` 0x4B20C: D0 P4.29, D1 P4.28, D2 P1.16, D3 P1.17, D4 P1.14, D5 P1.15,
  D6 P1.9, D7 P1.10.
- `LCD_WriteCmd` 0x506FC / `LCD_WriteData` 0x50758: **P0.7** = A0 (0 command, 1 data),
  P0.6 high, P1.0 low during the cycle (chip select), P1.8 pulsed low then high (write strobe).
- Controller: commands 0x2A (column range), 0x2B (row range), 0x2C (memory write); data bytes
  carry **3 pixels, 2 bits each** (ST7586-style grey-scale controller), so columns are 3-pixel
  units. `LCD_Put3(v)` 0x54434 maps 3 pixels to a byte (its table: 0->0x18, 1->0x1B, 2->0x00,
  3->0x03, 4->0xD8, 5->0xDB, 6->0xC0, 7->0xC3: the middle pixel is inverted).
  `LCD_Put8` 0x550A8 = 8 pixels -> 3 bytes; `LCD_Put3x2` 0x5432C / `LCD_Put3x2Inv` 0x54374 =
  16 pixels from 2 bytes (normal / inverted).
- Text: `LCD_PutChar(col, row, ch)` 0x54A8C looks `ch` up in `g_font8x16` (0x61856, 74 entries
  of `{rows[16], code}`) and draws it at column `g_lcdColOffset + col*3`, rows `row*17..+16`.
  (The column-range end it sends is `g_lcdColOffset + 8`, not `+ col*3 + 2`: firmware quirk.
  Both column bytes are `/240` and `%240`.) `LCD_TextCentered(row, s)` 0x5426C centres on a
  30-character line (strings of 30+ characters are not drawn), `LCD_Text(col, row, s)` 0x542BE.
- Also matched (all in lcd.c, 27 functions): `LCD_TextSel` (string with one inverted character =
  edit cursor), `LCD_PutCharInv`, `LCD_PutGlyph` / `LCD_PutGlyphInv` (8x16 bitmaps
  `g_glyph16[idx*16+row]` at 0x61D73: the digits of the password screen; glyph 13 fills a row in
  FUN_0001d1bc), `LCD_Put24` / `LCD_Put32` / `LCD_Put8Inv`, `LCD_Image24` / `LCD_Image32` and
  fixed icons `LCD_Icon*` (bitmaps 0x63E33.. 0x6416C), `LCD_Bar56`, `LCD_Fill(a, b)` (whole
  screen, rows alternate bytes a / b). Every drawer sets a window: columns `g_lcdColOffset + x ..
  g_lcdColOffset + 0x4F` (80 x 3 = 240 pixels), rows `y .. 0x9F` (160 rows).
- Ends at 0x551B7; 0x551B8 is an I2C EEPROM read (device 0xA0/0xA1), a different file.
- Text routine `LCD_DrawText` (0x2B410) and the menu line drawer are in docs\menu.md.
- `FUN_0002b410` (51 callers) draws text: font tables at `0x5DFEC` / `0x5E06C` / `0x61856`, calls
  the command/data writers and FatFs-area helpers `FUN_00054374` / `FUN_0005432c` (to check).
- `FUN_0002762c` (20 callers) is a wrapper of it (used for `"%s(%d%%)"` progress lines).
- Menu / screen code with format strings is in `0x1F000..0x2C000` (for example `FUN_0002176c`:
  battery settings screen, `"BMS:%d.%02dA SET:%d.%02dA"`). Multilingual text tables at
  `0x66000..0x6C000` (English, Italian, German, French, Spanish, Polish, Czech ...).

## Other
- `FUN_0004d034..0x4d26f`: bit-banged I2C on **P0.27 (SDA) / P0.28 (SCL)** with delay
  `Delay5us`: probably the RTC or an EEPROM.
