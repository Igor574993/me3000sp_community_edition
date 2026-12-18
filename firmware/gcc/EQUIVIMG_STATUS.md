# Per-function test of the GCC image (tools/equivimg.py) - status

**A record of the runs for CE 1.0 and CE 1.1 (2026-11-29 / 30), not the state of today's image.** Since then
the image has the Community Edition's changes and is built on Sofar's V3.64; a new run against the
original reports those changes as differences too. Today's checks of a build: `flashcheck`,
`uninitcheck`, `protomismatch`, `gccloops`, `stackcheck`, `releasetest` (docs/verification.md).

`tools/equivimg.py gcc/build/Og/islands/me3k.elf --jobs 4` runs every application function of the
original ARM.bin and of the GCC image side by side in the emulator's CPU on the same fuzzed inputs
(callees are stubs with input-controlled results) and compares calls, arguments, memory,
peripheral accesses and return values. It is a differential test, not a proof.

Run of 2026-11-29 (after the harness fixes below): about 1,400 functions compared; all but ~60
are SAME. Each of the remaining ones was looked at; none is a difference the device can see in
normal operation. The whole image is additionally compared in the emulator (tools/emucompare.py:
screens, LEDs, UART / CAN / DSP traffic, EEPROM - identical apart from the boot banner).

## Remaining DIFFERENT results, by cause

**Inputs the device never produces** (a GCC-only defined value replaces a register / stack value of
the original on a path that is not reachable):
`Wizard_NumUp`, `Wizard_NumDown`, `Wizard_NumOk` (switch default: every wizard
number step has 1..4 digits), `getPClock` (timer number is always 0..3), `UART_IntConfig` (invalid
interrupt type), `Rtc_ReadClock`, `DspUpg_Start` (timeout kept 0, see README "Known weaknesses").

**Undefined in the original itself** (stack garbage either way): `Pcf8563_ReadTime` (copies the
uninitialised time when the I2C transfer fails; the caller then validates it), `Event_ScanAll`
(`code` unset when DSP parameter 0x39 bit 7 is clear; only sets g_stateFlags+4 bit 3, which nothing
reads; GCC now uses 0), `BcdTime_ToTm` (struct padding).

**Order of independent operations**: `ForceCharge_WindowLong` (two calls of the pure BinToBcd in the
other order), `Key_TimerIsr` (GPIO input register read in another order), `Pcc_Process` /
`BcdTime_ToTimeT` (padding byte of a 7-byte struct passed by value; the callee never reads it).

**Other library / runtime code**: `Meter_ReplyFloatKw`, `Meter_ReplyFloatPower`,
`OS_CPU_StartWithSysTick` (libgcc float helpers instead of armlib), `NVIC_SetPriorityEnable`,
`OSTaskDel` (empty OS_Dummy call dropped), the uC/OS critical-section code (`OSSemCreate`,
`OSTimeDly`, `OSTimeTick`, `OS_EventTO`, `OS_EventTaskRdy`, `OS_EventTaskWait`, `OS_TCBInit`:
armcc inlines the SVC, GCC calls OS_Svc), `NMI_Handler` (Sys_Reset never returns on the device;
the stub does and each image falls into its next function).

**Harness limits** (fuzzed pointers into the code area, which holds different bytes in the two
images; pointer tables copied into RAM; text built from such data): the FatFs helpers
`tchar2uni`, `get_achar`, `create_name`, `get_fileinfo`, `dir_find`, `f_sync`, `find_volume`,
`f_mount` (FatFs matches armcc 1:1, so its source is right); `Bat_FormatName`, `CtDir_Text`,
`Info_AppendCountry`, `Info_DrawEnabled5s`, `Info_DrawBattTemp`, `Info_LabelValue`,
`LogicIf_AppendText`, `WorkMode_AppendText`, `Home_DrawStatus`, `SystemInfo_Draw`,
`SystemInfo_Page`, `Menu_*` screens, `LCD_Printf`, `LCD_PutGlyphInv`, `Event_Raise`,
`Dsp_UpdateBothFromSd`, `Sofar_Fn63_Record`, `Task09_MinuteJobs`, `Energy_SetDaily`,
`LinkWatchdog_Check` / `DailyRestart_Check` / `FwUpdate_Xmodem` (the assembly jump takes only
r0), `Task06_InternalLink` (a task loop; covered by the emulator comparison).

## Run for CE 1.1 (2026-11-30): unused code left out, 30 files built -Os

Full run before and after the change, compared verdict by verdict: 1,247 functions, 1,234 with
the same verdict. The 13 that changed:

- **Files that were not touched** (their object code is the same file as before, only the link
  address moved): `OSTimeTick`, `OS_EventTO`, `OS_TCBInit`, `SystemInit`, `follow_path`,
  `Energy_SetDaily` went from SAME to DIFFERENT, and `OSTimeDly`, `OS_EventTaskRdy`,
  `Rtc_LoadClock`, `Uart3_GetByte`, `Energy_LoadYearly` from DIFFERENT to SAME. All are in
  the groups above (critical-section code, harness limits, order of stores). The verdict of
  these depends on where the code sits, so a flip in either direction is not a finding.
- **`Energy_DrawPage`** (built -Os now): SAME -> DIFFERENT. The stub of `Ratio_Calc` does not
  fill the result structure; the original then reads its uninitialised stack copy (fuzz
  values), the GCC code reads the zeros of `-ftrivial-auto-var-init`. Checked in the machine
  code: every field is loaded from the structure after the call. The real `Ratio_Calc` fills
  it. The Energy Statistic screens are identical in the emulator comparison.
- **`Sofar_Fn62_Record`** (built -Os now): SAME -> DIFFERENT with fuzzed, overlapping request,
  reply and table pointers (same case as its twin `Sofar_Fn63_Record` above). Checked in the
  machine code (all seven header stores are there, loads and stores of possibly overlapping
  bytes keep their order) and in the emulator: the replies to functions 0x62 and 0x63 with a
  recognisable pattern in the tables are byte-identical for Sofar's image, the build before and
  this build.

Harness change for this run: a pointer to an odd flash address is compared as text when a text
starts there (files built -Os keep their string literals unaligned); before, five functions
that only pass such a literal to a callee were reported.

## Run for release CE 1.1 (2026-11-30, the released image)

1,247 functions: 1,147 SAME, 100 DIFFERENT. From CE 1.1 a DIFFERENT is no longer a finding by
itself, because the source differs from Sofar's on purpose; every one was assigned:

- **32 changed on purpose** by the Community Edition (see `CHANGELOG.md`): `ArmUpdate_Start`,
  `DspUpg_SendFile` (two row numbers), `ILink_Exchange`, `BmsCan_OnRx`, `Gpio_Init`,
  `Home_Draw`, `LCD_IconArrowLeft`, `Log_ReadDayFile` / `Log_ReadMonthFile` / `Log_ReadYearFile`,
  `Sofar_Fn37_GetWatchedEvents` / `Sofar_Fn38_SetWatchedEvents`, `EventCsv_Add`,
  `EventCsv_Snapshot`, `Password_Back` / `Password_DigitUp` / `Password_DigitDown`,
  `TimingEdit_Open`, `WorkMode_ApplyTiming`, and the 13 list handlers that wrap around
  (`MainMenu_UpDown`, `TextList_UpDown`, `TextList_UpDownClear`, `TextList_UpDownPage`,
  `EventListMenu_UpDown`, `WorkModeMenu_UpDown`, `TwoLineMenu_UpDown`, `AutoTestMenu_UpDown`,
  `StartParams_UpDown`, `LanguageList_UpDown`, `CommMenu_UpDown`, `Ctrl81S1_UpDown`,
  `MenuList_UpDown`).
- **54 in the groups above** (named there, or `Menu_*` screens).
- **14 others, looked at one by one.** Seven were SAME in a second run of the same image, so
  the first verdict came from the random inputs: `DateEdit_Ok`, `EnergyStats_RollOver`,
  `NumEdit_StepOption`, `ChargeTime_Load`, `f_open`, `pattern_matching`, `validate`.
  `f_read` (stock FatFs through fuzzed pointers) and `Wizard_NumScreen` (text from a
  fuzzed pointer table) belong to the harness limits above. The five `BatUpg_*` functions
  (`BatUpg_Setup`, `BatUpg_SendStart`, `BatUpg_SendBlockHdr`, `BatUpg_SendCmd7FD`,
  `BatUpg_SendCmd7FF`; source unchanged since CE 1.0) differ in one bit, bit 29 of the CAN
  identifier word, which the code only carries along (the unused top bits of a bit-field
  word). The harness itself sets that bit: a fuzzed input word that looks like a code address
  gets `0x20000000` added when it is read as a word (the rule "fuzzed values do not point into
  the code area"). The original reads the identifier as one word, the GCC code reads the same
  bytes one and two at a time, so only the original's copy is altered. Checked in the machine
  code of `BatUpg_Setup` on both sides: every field is inserted with the bits around it kept; the other four report the same byte of the same word.

## Harness fixes made while triaging (tools/equivimg.py)
Argument registers extended to the DWARF parameter types (also for stub calls); return values of
stubs cut to the callee's return type (from protocheck and DWARF, so macro-made functions too);
padding bytes of small structs passed by value ignored; out-parameters filled up to the next
4-byte boundary only; strncpy / snprintf / vsnprintf run as library code; library helpers with
other names (libgcc vs armlib) treated as the same call; known library arities (mktime ...);
pointers to string literals compared by text (also when stored in memory); every function start
compared by name; a read-modify-write that stores a byte back unchanged is no write; the
bootloader area 0..0x18000 is writable RAM for fuzzed pointers; 4 worker processes (`--jobs`).

## Update after the pre-flash review (same day, image with -ftrivial-auto-var-init=zero)
Full run: 1249 functions, 1124 SAME at once; after three more harness fixes (fuzzed values no
longer point into the code area or count as function / string pointers by coincidence; register
writes are plain numbers) 42 remain, all in the classes above. New names looked at:
`Msg_SysInit` (the Community Edition banner call, intended), `EventRec_Load` (buffer filled by the
stubbed Eeprom_Read), `LCD_PutGlyph` (glyph index outside the font table), `dir_register` /
`f_lseek` (stock FatFs; inputs through fuzzed pointers), `memcmp` / `mktime` (library: results
compared separately, see README "Status"). The two real findings of the review came from other
checks (`flashcheck.py` optimiser check: LCD_IconArrowLeft; `protomismatch.py`: ILink_Req*, ByteSum),
which is why those are part of the pre-flash list now.
