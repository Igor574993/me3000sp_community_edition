/* SPDX-License-Identifier: 0BSD */
/* include/me3k/ce.h - Community Edition additions (gcc/port).
 * The prototypes of the functions defined in the files named below, with the types of their
 * definitions. Each C file includes the headers of the functions it defines, so the compiler
 * checks prototype and definition. A new function gets its prototype here, not an extern
 * declaration in the C files that call it. At the end: the global data of the subsystem with
 * plain C types, by address (most of it has no C definition: the build places it at its
 * address in the original image, config/symbols.txt). */
#ifndef ME3K_CE_H
#define ME3K_CE_H

#include <stdint.h>

/* ---- gcc/port/ce_banner.c ---- */
/* the build date as "yyyy-mm-dd" (10 characters + NUL) from the compiler's "Mmm dd yyyy" */
void CE_BuildDate(char *out);
/* "CE<version>" in the date line for the first minute of the home screen (not in debug builds) */
void CE_DateLineVersion(void);
void CE_DrawBootBanner(void);

/* ---- gcc/port/ce_menu.c ---- */
void CE_MainMenu_Draw(void);
void CE_MainMenu_UpDown(void);
/* called by Menu_Main after it has installed the five original lines */
void CE_MainMenu_Extend(void);
/* TIMER3 interrupt (DailyRestart_Check): the decision to restart has been made */
void CE_DailyRestart_Request(void);
/* TIMER3 interrupt (DailyRestart_Check, 00:00..00:04): the done flag was cleared, the task saves it */
void CE_DailyRestart_SaveDoneLater(void);
/* TIMER3 interrupt, at the start of DailyRestart_Check: 1 while a request is open (it is served here, no new ... */
int CE_DailyRestart_Tick(void);
/* Task09_PeriodicJobs, once a second (src/app/task09.c). */
void CE_DailyRestart_Task(void);
/* Settings_LoadAll: the update mark is not 0x55, an update is to be ended: after 45 s when it came from the card with boot loader 2.0, else at once */
void CE_UpdMark_Open(void);
/* Right before an update writes its mark (0xAA / 0xA5) */
void CE_UpdMark_New(uint8_t mark);
/* Task09_PeriodicJobs, once a second */
void CE_UpdMark_Step(void);
/* DailyRestart_SaveFlags (src/app/ee_misc.c): the mark back to 0x55, unless an update has started */
void CE_UpdMark_Daily(void);
/* Hook in Menu_Password, after it has blanked the four digits and before it draws them */
void CE_Pwd_Prefill(void);
/* Hook in Password_Back: 1 = the stored password is shown, leave the screen (the original would start the ... */
int CE_Pwd_BackLeaves(void);
/* Hook in Password_DigitUp / Password_DigitDown: the first Up/Down on a filled-in password starts an empty ... */
void CE_Pwd_EditKey(void);
/* Hook in BmsCan_OnRx (CAN interrupt): keep the last copy of the frames listed above */
void CE_Pyl_Record(uint32_t id, const uint8_t *d0, const uint8_t *d4, uint8_t len);
void CE_Home_DrawCell(void);
int CE_Home_BattHeld(void);
int CE_Can305_Fill(uint8_t *d0, uint8_t *d4);
/* Hook in Home_Draw: 1 = the selected page is one of the Pylontech pages and has been drawn. */
int CE_Home_DrawPage(void);
/* Community Edition holding registers for Modbus_ReadHoldingReg (src/app/modbus_readholding.c): 0 and *val ... */
uint8_t CE_ReadHoldingReg(uint16_t *val, uint16_t reg);
/* RS485 bus guard (gcc/port/ce_rs485.c): called by Task07 before it reads received bytes; frees the bus when
 * the driver enable is on and nothing is being sent. The count of the times it acted since the start. */
void CE_Rs485_BusGuard(void);
uint16_t CE_Rs485_GuardCount(void);
/* RS485 statistics (gcc/port/ce_rs485.c, System Information page 4): hooks in Sofar's receive path */
void CE_Rs485_Pass(void);                     /* Task07, every pass */
void CE_Rs485_OtherByte(void);                /* Rs485_RxFrame: a byte that starts no frame (Task07) */
void CE_Rs485_TooLong(void);                  /* Rs485_RxFrame: over 120 bytes after the 6-byte header (Task07) */
void CE_Rs485_Timeout(void);                  /* Rs485_RxTimeoutTick: a frame cut short (TIMER1 interrupt) */
void CE_Rs485_LineStatus(uint32_t lsr);       /* UART3_IntReceive, before each byte (interrupt) */
void CE_Rs485_ByteIn(int stored);             /* UART3_IntReceive, a byte taken (interrupt) */
uint8_t CE_Rs485_FrameIn(const uint8_t *rx, uint16_t len);  /* Rs485_HandleFrame, before the dispatch */
void CE_Rs485_FrameDone(const uint8_t *rx, uint8_t bad, uint8_t sent);   /* ... after it */
typedef struct {
	uint32_t answered, badCrc, shifted, broken, lineErr, other;
	uint32_t slowestMs, gapMs, lastReqS;
	uint8_t slowestKnown, gapKnown, haveReq;
} CE_Rs485Stats;
void CE_Rs485_Get(CE_Rs485Stats *s);
void CE_Rs485_ResetRequest(void);
void CE_Rs485_TickPost(void);                 /* TIMER1: the 160 ms post of g_semTask07 (fast wake, gcc/port/ce_rs485.c) */
void CE_Rs485_Tick(void);                     /* TIMER1: every tick, the fast wake's look at the line */
int CE_Rs485_Wake(void);                      /* Task07 after its pend: 1 = a fast pass (frame work only) */
void CE_Rs485_Deferred(void);                 /* Task09: the request Task07 left for it (g_modbusNoReply) */
void CE_Rs485_Parse(int fast);                /* Task07: Rs485_RxFrame with the fast wake's bookkeeping */
/* Reasons for the reply to Sofar's Modbus functions 0x42 / 0x49 (src/app/modbus_sofar_fn.c) and for a BUSY ... */
uint8_t CE_BlockReasonBits(void);
/* Cell Temp protections hold charging now (gcc/port/ce_menu.c) */
int CE_ChgHeldByTemp(void);
/* 1: go on and write (the scheduler is now locked, CE_EventLog_Leave must follow) */
int CE_EventLog_Enter(void);
/* 1: an SD card update has the SD card: no lower task starts a card access (Task09's
 * check and event lines, Task08's energy CSV lines, Modbus function 0x60; gcc/port/ce_menu.c) */
int CE_Card_Taken(void);
/* wait (at most 2 s) until no task below the menu task is ready, so none is in a card access; 0 = timed out */
int CE_Card_WaitFree(void);
void CE_EventLog_Leave(void);
/* the watchdog feed from a task, with interrupts kept out (WDT_Feed / WDT_UpdateTimeOut) */
void CE_WdtFeed(void);
void CE_WdtTimeOut(uint32_t us);
void CE_ResetDeadline_Check(void);   /* TIMER3 (Timer3_Jobs): "Reboot Device" that hangs restarts anyway */
/* A build with a developer option (gccbuild --define ...) is a debug build: the home screen says
 * "DBG" between the date and the time (src/app/date_line.c). Add every new option here.
 * CE_TEST_BUILD has no other effect: every test build gets it (tools/testrelease.py build). */
#if defined(CE_SOFT_LOG) || defined(CE_CAN_MONITOR) || defined(CE_TEST_BUILD)
#define CE_DEBUG_BUILD 1
#endif

/* Called once by Task06 after the settings are loaded */
void CE_Init(void);
/* Software Update screen: two hints, text only */
void CE_Update_DrawHint(void);
/* After the DSP part, when a DSP reported a failure (not when its file was just missing) */
void CE_Update_DspFailNote(void);
void CE_BatteryIdleBeforeReset(uint8_t wait, uint8_t row);
/* Called by ILink_Exchange when it sets the limits to 0 A itself (battery communication fault) */
void CE_NoteDischargeZero(void);
/* Called by ILink_Exchange for the EPS byte of the frame; mode = the user's setting */
uint8_t CE_EpsModeForDsp(uint8_t mode);
void CE_Prot_Clamp(void);
/* the limits and the set index of the frame to the DSPs, read once after CE_Prot_Clamp */
uint8_t CE_Prot_Latch(uint16_t *chg, uint16_t *dis);
/* a low cell while EPS runs: the SOC that goes to the DSPs, and their echo of it put right */
uint16_t CE_SocForDsp(uint16_t soc);
void CE_SocEcho(void);
int CE_RestartHeld(void);
int CE_PylValuesIn(void);
/* Sofar's low-battery charge of a PYLON battery with the setting Force charge at SOC (EnergyMode_0); battV 0.1 V, soc % */
enum { FORCERULE_KEEP = 0, FORCERULE_START = 1, FORCERULE_END = 2 };
int CE_Force_Rule(uint16_t battV, uint16_t soc);
/* the deepest Discharge Depth the menu offers for a battery type, %: with that setting for PYLON, else 90 */
uint8_t CE_Depth_Limit(uint16_t type);
/* the on-grid Discharge Depth for EnergyMode_0: the stored one, for PYLON at most that */
uint16_t CE_Depth_OnGrid(void);
/* there: a line when the stored depth is above the maximum max */
void CE_Force_DrawDepthHint(int max);
/* BatPctPair_Apply: a depth above 80 % asks first; 1 = the question is shown, its OK calls BatDepth_Take */
int CE_Force_DepthAsk(int depth);
/* battery type picked in the menu: the stored type again keeps the stored Discharge Depth; then the message */
enum { DEPTHKEEP_DEFAULT = 0, DEPTHKEEP_KEPT = 1, DEPTHKEEP_LOWERED = 2 };
int CE_Force_KeepDepth(void);
void CE_BatType_Message(int kept);
void CE_BatType_Keep(void);
void CE_BatType_Undo(void);
/* Task06, a key that only switched the light on: held on, it does not answer a question either */
void CE_Ask_Shown(void);
void CE_Task09_Step(void);   /* Task09, once a round: Soft charge, restart reason, CE log lines */
void CE_Energy_Take(const void *dsp);
int CE_InEps(void);
/* 1 = row 1 shows a text of the Community Edition (see CE_Home_DrawProt): called by Sofar's Home_DrawStatus, ... */
int CE_Row1InUse(void);
int CE_Home_StatusText(void);
/* 1 = the home screen names a protection of the battery (CE_BatMsg_Step): the red LED, Task11 */
int CE_BatMsg_Shown(void);
/* Hook in Menu_BatOverVProt (the vendor's "Over(V)Protection" setting of the battery, a limit on the stack ... */
void CE_Prot_DrawHint(void);
/* the battery voltage screens of PYLON and Dowell (else nothing): the battery replaces the setting; volt = the value in use, 0.1 V */
void CE_Bat_DrawOverride(uint16_t volt);
/* Max Charge(A), Max Discharge(A): the battery's own limit and that the lower one counts; dis = 1: discharging */
void CE_Bat_DrawLower(int dis);
/* Timing Mode, three windows (gcc/port/ce_menu.c): EnergyMode_2 -> TMCMD_* (*power set for charge and discharge) */
enum { TMCMD_NONE = 0, TMCMD_CHARGE = 1, TMCMD_DISCHARGE = 2, TMCMD_AUTO = 3 };
int CE_Timing_Command(uint16_t *power);
/* windows 1 and 2 as given (BCD hh << 8 | mm), window 3 and ON/OFF as saved; 1 = no two windows that are ON overlap, none has start = end */
int CE_Timing_WindowsOk(uint16_t s1, uint16_t e1, uint16_t s2, uint16_t e2);
/* Modbus 0x1201..0x1206: keep the value until 0x1200 = 2; 1 = refused */
uint8_t CE_Timing_WritePending(uint16_t reg, uint16_t val);
/* WorkMode_Allowed(2) (pend 1: with the values written over Modbus), WorkMode_Set(2) (pend 0: as saved): 1 = valid */
int CE_Timing_Ok(uint8_t pend);
/* DspCmdQueue_Run, 0x1200 = 2: the values written over Modbus into g_timingCfg; 0 = refused, nothing changed */
int CE_Timing_TakePending(void);
/* WorkMode_Set(2): g_timingCfg to both EEPROM copies, where they differ */
void CE_Timing_Save(void);
/* Modbus_WriteHoldingReg for a register it does not know: the Timing registers CE_REG_TM_*, else 2 */
uint8_t CE_WriteHoldingReg(uint16_t reg, uint16_t val);
/* now inside a window that is OFF (for the home screen's reason) */
int CE_Tm_OffNow(void);
/* Work Mode Set -> Timing Mode (src/app/menu_screens.c): selecting it switches the work mode to Timing at ... */
void CE_TimingMenu_Open(void);
/* Run Once, work mode 5 (gcc/port/ce_menu.c): the energy manager's step for the mode (EnergyMode_Run) */
void CE_RunOnce_Energy(void);
/* Task09, once a second: the end of a run (time, SOC), and the saved run checked after a start */
void CE_RunOnce_Step(void);
/* WorkMode_Set(5): 1 = Run Once's Start asked for it (once) */
int CE_RunOnce_Armed(void);
/* Work Mode Set -> Run Once Mode (src/app/menu_screens.c) */
void CE_RunOnceMenu_Open(void);
/* the name of work mode m in the menu language: Sofar's table (5 modes) and "Run Once Mode" */
const char *CE_WorkModeName(uint8_t m);
/* For Dsp_UpdateBothFromSd (src/app/events_defaults.c) */
int CE_Update_SkipDsp(void);
/* OK on "Update(PCS)" (src/app/menu_screens.c, Menu_Update) */
void CE_Update_Start(void);
/* Called by Task06 before it runs the handler of a key. */
int CE_MenuEdgeKey(uint8_t sel);

/* ---- src/app/passive_ctrl.c ---- */
/* Community Edition: the reason bits of its own holds (cell protections, pause, Soft charge rest) for Sofar's 0x42 / 0x49 */
uint8_t CE_PassiveReasonBits(void);

void CE_Can_Record(uint32_t id, uint8_t ext, uint8_t rtr, const uint8_t *d0, const uint8_t *d4, uint8_t len);
/* Per-Module Details (gcc/port/ce_menu.c): the 29-bit request to send now, 0 = none;
 * and the hook in BmsCan_OnRx for the replies */
uint32_t CE_Mod_Request(void);
void CE_Mod_Record(uint32_t id, uint8_t ext, const uint8_t *d0, const uint8_t *d4, uint8_t len);

/* ---- data (RAM / flash addresses and notes from config/symbols.txt) ---- */
/* 32-bit set-point being assembled: odd cmd = high word, even cmd = low word; high word of a 32-bit
 * set-point */
extern int32_t g_cmdLatch32;   /* 0x1000086C */
extern uint8_t OSIntNesting;   /* 0x2007C395 */
extern uint8_t OSLockNesting;   /* 0x2007C397 */
extern uint8_t OSPrioCur;   /* 0x2007C398 */
/* gcc/port/ce_menu.c: only for the text on the home screen */
extern uint8_t g_ceEnergyRan;   /* defined in gcc/port/ce_menu.c */

/* gcc/port/ce_menu.c, Community Extras -> Wi-Fi Module: Task10 hook (1 = the turn is taken, UART0
 * is not read as Modbus), and a Modbus request of the module answered (Uart0_RxFrame) */
int CE_Wifi_Task10(void);
void CE_Wifi_PollSeen(void);
/* Community Extras -> Wi-Fi Module -> Wi-Fi Link: 1 = the link is cut (nothing answered or sent
 * on UART0, no serial update; Task06, Uart0_AtPoll) */
int CE_Wifi_Cut(void);
/* 1 = Updates by Wi-Fi on: Sofar's serial update (0x0438 / 0x0439) may be started; 0 also before CE_Init
 * (Modbus_WriteHoldingReg, Task06) */
int CE_Wifi_UpdateAllowed(void);
/* Uart0_HandleFrame, a request of the Wi-Fi module (rx, n bytes without the CRC): refused with exception 7 if
 * Updates by Wi-Fi is off and it would change something, else Modbus_SlaveDispatchFull; the reply's length */
uint8_t CE_Wifi_Dispatch(uint8_t *rx, uint8_t n, uint8_t *tx);

/* Why did it restart (gcc/port/ce_menu.c, CE_Rr_Step). Before a restart that it makes on purpose the firmware
 * leaves a note in the RTC's general purpose register GPREG0, which keeps its value through every reset and
 * jump; GPREG1 holds the minutes running, GPREG2 their complement. One store at each place, nothing else:
 * no wait, no call, the restart itself as before. main() only keeps RSID (g_ceRsid). */
#define CE_GPREG0 (*(volatile uint32_t *)0x40024044UL)
#define CE_GPREG1 (*(volatile uint32_t *)0x40024048UL)
#define CE_GPREG2 (*(volatile uint32_t *)0x4002404CUL)
/* GPREG3: 0xCE5E0000 | the version word of the firmware that last ran (an older one leaves no note at its update) */
#define CE_GPREG3 (*(volatile uint32_t *)0x40024050UL)
enum
{
	CE_RR_UNKNOWN, CE_RR_POWER, CE_RR_DIP, CE_RR_REBOOT, CE_RR_UPDATE, CE_RR_DAILY, CE_RR_LINK, CE_RR_KEYS,
	CE_RR_WATCHDOG, CE_RR_CRASH, CE_RR_PIN, CE_RR_SERIAL, CE_RR_COUNT
};
#define CE_RR_NOTE(code) (0xCE5E0000UL | (uint32_t)(~(code) & 0xFF) << 8 | (uint32_t)(code))
#define CE_RESTART_NOTE(code) (CE_GPREG0 = CE_RR_NOTE(code))
/* the fault handlers: only when no note is there (a jump's start that fails keeps its reason) */
#define CE_RESTART_NOTE_IF_NONE(code) do { if ((CE_GPREG0 >> 16) != 0xCE5EUL) CE_RESTART_NOTE(code); } while (0)
extern uint8_t g_ceRsid;   /* RSID as main() found it */

#endif
