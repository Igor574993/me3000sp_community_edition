# Per-function test of the GCC image (tools/equivimg.py) - status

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
`likely_Wizard_NumUp`, `likely_Wizard_NumDown`, `likely_Wizard_NumOk` (switch default: every wizard
number step has 1..4 digits), `getPClock` (timer number is always 0..3), `UART_IntConfig` (invalid
interrupt type), `Rtc_ReadClock`, `DspUpg_Start` (timeout kept 0, see README "Known weaknesses").

**Undefined in the original itself** (stack garbage either way): `Pcf8563_ReadTime` (copies the
uninitialised time when the I2C transfer fails; the caller then validates it), `likely_Event_ScanAll`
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
`Info_AppendCountry`, `Info_DrawEnabled5s`, `Info_DrawTempF36`, `Info_LabelValue`,
`LogicIf_AppendText`, `WorkMode_AppendText`, `Home_DrawStatus`, `SystemInfo_Draw`,
`maybe_SystemInfo_Page`, `Menu_*` screens, `LCD_Printf`, `LCD_PutGlyphInv`, `Event_Raise`,
`Dsp_UpdateBothFromSd`, `Sofar_Fn63_Record`, `Task09_MinuteJobs`, `likely_Energy_SetDaily`,
`likely_IdleBootJump` / `likely_NightlyBootJump` / `FwUpdate_Xmodem` (the assembly jump takes only
r0), `Task06_InternalLink` (a task loop; covered by the emulator comparison).

## Run for 1.1 (2026-11-30): unused code left out, 30 files built -Os

Full run before and after the change, compared verdict by verdict: 1,247 functions, 1,234 with
the same verdict. The 13 that changed:

- **Files that were not touched** (their object code is the same file as before, only the link
  address moved): `OSTimeTick`, `OS_EventTO`, `OS_TCBInit`, `SystemInit`, `follow_path`,
  `likely_Energy_SetDaily` went from SAME to DIFFERENT, and `OSTimeDly`, `OS_EventTaskRdy`,
  `Rtc_LoadClock`, `Uart3_GetByte`, `likely_Energy_LoadYearly` from DIFFERENT to SAME. All are in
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
checks (`flashcheck.py` optimiser check: LCD_Icon640CE; `protomismatch.py`: ILink_Req*, ByteSum),
which is why those are part of the pre-flash list now.
