/* include/me3k/autotest.h - auto test (Italian grid code CEI 0-21) and its CSV report.
 * The prototypes of the functions defined in the files named below, with the types of their
 * definitions. Each C file includes the headers of the functions it defines, so the compiler
 * checks prototype and definition. A new function gets its prototype here, not an extern
 * declaration in the C files that call it. At the end: the global data of the subsystem with
 * plain C types, by address (most of it has no C definition: the build places it at its
 * address in the original image, config/symbols.txt). */
#ifndef ME3K_AUTOTEST_H
#define ME3K_AUTOTEST_H

#include <stdint.h>

/* g_autoTestStep: AUTOTEST_x = the protection stage under test, AUTOTEST_x_DONE = its result is
 * shown. 59 over-voltage, 27 under-voltage, 81> over-frequency, 81< under-frequency; S1 / S2 the
 * stage, S2B the second test of stage S2, with the longer trip time. */
enum {
	AUTOTEST_BEGIN             = 0,
	AUTOTEST_59_S1             = 1,
	AUTOTEST_59_S1_DONE        = 2,
	AUTOTEST_59_S2             = 3,
	AUTOTEST_59_S2_DONE        = 4,
	AUTOTEST_27_S1             = 5,
	AUTOTEST_27_S1_DONE        = 6,
	AUTOTEST_27_S2             = 7,
	AUTOTEST_27_S2_DONE        = 8,
	AUTOTEST_81OVER_S1         = 9,
	AUTOTEST_81OVER_S1_DONE    = 10,
	AUTOTEST_81OVER_S2         = 11,
	AUTOTEST_81OVER_S2_DONE    = 12,
	AUTOTEST_81OVER_S2B        = 13,
	AUTOTEST_81OVER_S2B_DONE   = 14,
	AUTOTEST_81UNDER_S1        = 15,
	AUTOTEST_81UNDER_S1_DONE   = 16,
	AUTOTEST_81UNDER_S2        = 17,
	AUTOTEST_81UNDER_S2_DONE   = 18,
	AUTOTEST_81UNDER_S2B       = 19,
	AUTOTEST_81UNDER_S2B_DONE  = 20    /* the last one: the test is complete */
};

/* Byte offsets in g_autoTestVoltLimits and g_autoTestFreqLimits, the DSP tables DSPPARAM_VOLT and
 * DSPPARAM_FREQ (big-endian words; both have the same layout). Levels in 0.1 V or 0.01 Hz, times in 10 ms.
 * docs/dsp_country_tables.md */
enum {
	ATLIM_STAGE         = 0,    /* the auto test writes the stage under test here: ATSTAGE_* */
	ATLIM_OVER_S1       = 2,
	ATLIM_OVER_S1_TIME  = 4,
	ATLIM_OVER_S2       = 6,
	ATLIM_OVER_S2_TIME  = 8,
	ATLIM_UNDER_S1      = 10,
	ATLIM_UNDER_S1_TIME = 12,
	ATLIM_UNDER_S2      = 14,
	ATLIM_UNDER_S2_TIME = 16,
	ATLIM_OVER_10MIN    = 18    /* voltage only: the 10-minute over-voltage level, shown as 59.S1 */
};

enum {
	ATSTAGE_OVER_S1  = 1,
	ATSTAGE_OVER_S2  = 2,
	ATSTAGE_UNDER_S1 = 4,
	ATSTAGE_UNDER_S2 = 8
};

/* Low byte of g_dspTripFlags[0] (fault list 1): the grid faults the auto test waits for */
enum {
	ATTRIP_GRID_OVP = 0x01,
	ATTRIP_GRID_UVP = 0x02,
	ATTRIP_GRID_OFP = 0x04,
	ATTRIP_GRID_UFP = 0x08
};

/* ---- src/app/autotest_csv_overfreq2.c ---- */
void AutotestCsv_Freq1(uint8_t ph);

/* ---- src/app/autotest_csv_underfreq.c ---- */
void AutotestCsv_Freq2(uint8_t ph);

/* ---- src/app/autotest_csv_underfreq2.c ---- */
void AutotestCsv_Freq3(uint8_t ph);

/* ---- src/app/autotest_csv_overvolt.c ---- */
void AutotestCsv_Volt1(uint8_t ph);

/* ---- src/app/autotest_csv_undervolt.c ---- */
void AutotestCsv_Volt2(uint8_t ph);

/* ---- src/app/autotest_csv_dt.c ---- */
void AutotestCsv_DateTime(void);

/* ---- src/app/autotest_csv_eol.c ---- */
void AutotestCsv_EndLine(void);

/* ---- src/app/autotest_csv_model.c ---- */
void AutotestCsv_Model(void);

/* ---- src/app/autotest_csv_overfreq.c ---- */
void AutotestCsv_OverFreq(uint8_t ph);

/* ---- src/app/autotest_csv_sn.c ---- */
void AutotestCsv_Serial(void);

/* ---- src/app/autotest_csv_ver.c ---- */
void AutotestCsv_Version(void);

/* ---- src/app/autotest_detail.c ---- */
/* detail line of test 81> (over-frequency), stage k: threshold (Hz), trip time (ms). */
void AutoTest_Detail81Over(uint8_t k);
/* detail line of test 81< (under-frequency), stage k: threshold (Hz), trip time (ms). */
void AutoTest_Detail81Under(uint8_t k);
/* detail line of test 59 (over-voltage), stage k: threshold (V), trip time (ms). */
void AutoTest_Detail59(uint8_t k);
/* detail line of test 27 (under-voltage), stage k: threshold (V), trip time (ms). */
void AutoTest_Detail27(uint8_t k);
/* draw "ff.ffHz ttt0ms"-style line at (col,row): f / 100 Hz, t in 10 ms with blank leading digits */
void AutoTest_DrawFreqLine(uint8_t col, uint8_t row, uint16_t f, uint16_t t);
/* draw "vvv.vV ttt0ms"-style line at (col,row): v / 10 V (blank leading digit) */
void AutoTest_DrawVoltLine(uint8_t col, uint8_t row, uint16_t v, uint16_t t);

/* ---- src/app/autotest_exit.c ---- */
void AutoTest_Exit(void);

/* ---- src/app/autotest_pages.c ---- */
void AutoTest_ResultPage1(void);
void AutoTest_ResultPage2(void);
void AutoTest_ResultPage3(void);
void AutoTest_ResultPage4(void);
void AutoTest_ResultPage5(void);
void AutoTest_ResultPage6(void);
void AutoTest_ResultPage7(void);
void AutoTest_ResultPage8(void);
void AutoTest_ResultPage9(void);
/* the last page: OK ends the test and returns to the auto test screen */
void AutoTest_ResultPage10(void);

/* ---- src/app/autotest_run.c ---- */
/* auto test run: write the report header, read the DSP protection limits (blocks 0x30..0x32), write the test ... */
void AutoTest_Run(void);

/* ---- src/app/autotest_screen.c ---- */
void AutoTest_DrawRunning(void);
/* Up/Down: previous / next page */
void AutoTest_PageUpDown(void);
/* Up/Down while the test runs: g_autoTestStep is the running test step */
void AutoTest_RunUpDown(void);
/* auto test: start the next protection test of an even step (show "Testing ...", the step becomes odd = ... */
void AutoTest_NextStep(void);
/* auto test: a step finished (g_autoTestStep even); store its trip value / time (time with the seconds digit ... */
void AutoTest_StepDone(void);

/* ---- src/app/autotest_start.c ---- */
/* start the auto test (fails at once if AutoTest_Start reports an error) */
void AutoTest_Begin(void);
/* the same screen from another menu entry: clears autotestBegin1 and sets b7.f0 */
void AutoTest_Begin2(void);

/* ---- src/app/autotest_step.c ---- */
void AutoTest_Step(void);

/* ---- src/app/log_autotest.c ---- */
int AutotestCsv_Append(void);

/* ---- src/app/menu_main.c ---- */
void AutoTestMenu_Back(void);

/* ---- src/app/menu_screens.c ---- */
void AutoTestMenu_UpDown(void);

/* ---- src/app/menu_keys.c ---- */
/* auto test running: only Back (leave the test) works; restore the DSP limits */
void AutoTest_RunKeys(void);

/* ---- src/app/checks_defaults.c ---- */
/* start the auto test: DSP parameter 0x30 with the limits set to 0x0A00 */
int AutoTest_Start(void);

/* ---- src/app/autotest_results.c ---- */
/* "DFLT:" value on row, "RSLT:" value on row + 1 */
void AutoTest_DrawDfltRslt(uint8_t row, uint16_t dflt, uint16_t dfmt, uint16_t rslt, uint16_t rfmt);
void AutoTest_DrawFreqResult(uint8_t row, uint16_t dflt, uint16_t dfmt, uint16_t rslt, uint16_t rfmt);

/* ---- data (RAM / flash addresses and notes from config/symbols.txt) ---- */
/* "Start AutoTest..." */
extern const char k_txtStartAutoTest[];   /* 0x6365F */
/* "Fast AutoTest OK!" */
extern const char k_txtFastAutoTestOk[];   /* 0x63795 */
/* "STD AutoTest OK! " */
extern const char k_txtStdAutoTestOk[];   /* 0x637A7 */
/* auto test frequency step */
extern uint16_t g_autoTestFreqStep;   /* 0x10000430 */
/* auto test voltage step (grid V / 20) */
extern uint16_t g_autoTestVoltStep;   /* 0x10000432 */
/* grid voltage at the auto test start */
extern uint16_t g_autoTestGridV;   /* 0x10000434 */
/* grid frequency at the auto test start */
extern uint16_t g_autoTestGridF;   /* 0x10000436 */
/* auto test: ramp direction toggle */
extern uint8_t g_autoTestDir;   /* 0x10000438 */
extern uint16_t g_autoTestTicks;   /* 0x1000043A */
/* auto test voltage limits read from the DSP (big-endian uint16_t); DSP auto test limits (big-endian
 * uint16_t) */
extern uint8_t g_autoTestVoltLimits[32];   /* 0x10000DC8 */
extern uint8_t g_autoTestFreqLimits[32];   /* 0x10000DE8 auto test frequency limits read from the DSP (big-endian uint16_t) */
/* DSP parameter block 0x30 (32 bytes) used by the auto test */
extern uint8_t g_autoTestDspParams[32];   /* 0x10000E08 */
/* copy of the DSP parameter block 0x30 before the auto test; copy of the DSP parameter block 0x30
 * with the test limits */
extern uint8_t g_autoTestDspParamsSaved[32];   /* 0x10005DF0 */
/* auto test step (state) */
extern uint8_t g_autoTestStep;   /* 0x2007C06C */
/* auto test down-counter */
extern uint16_t g_autoTestTimer;   /* 0x2007C06E */
/* auto test 59.S1: trip value (result page 1) */
extern uint16_t g_at59S1Value;   /* 0x2007C070 */
/* auto test 59.S1: trip time */
extern uint16_t g_at59S1Time;   /* 0x2007C072 */
/* auto test 59.S2: trip value (result page 2) */
extern uint16_t g_at59S2Value;   /* 0x2007C074 */
/* auto test 59.S2: trip time */
extern uint16_t g_at59S2Time;   /* 0x2007C076 */
/* auto test 27.S1: trip value (result page 3) */
extern uint16_t g_at27S1Value;   /* 0x2007C078 */
/* auto test 27.S1: trip time */
extern uint16_t g_at27S1Time;   /* 0x2007C07A */
/* auto test 27.S2: trip value (result page 4) */
extern uint16_t g_at27S2Value;   /* 0x2007C07C */
/* auto test 27.S2: trip time */
extern uint16_t g_at27S2Time;   /* 0x2007C07E */
/* auto test 81>.S1: trip value (result page 5) */
extern uint16_t g_at81oS1Value;   /* 0x2007C080 */
/* auto test 81>.S1: trip time */
extern uint16_t g_at81oS1Time;   /* 0x2007C082 */
/* auto test 81>.S2: trip value (result page 6) */
extern uint16_t g_at81oS2Value;   /* 0x2007C084 */
/* auto test 81>.S2: trip time */
extern uint16_t g_at81oS2Time;   /* 0x2007C086 */
/* auto test 81<.S1: trip value (result page 8) */
extern uint16_t g_at81uS1Value;   /* 0x2007C088 */
/* auto test 81<.S1: trip time */
extern uint16_t g_at81uS1Time;   /* 0x2007C08A */
/* auto test 81<.S2: trip value (result page 9) */
extern uint16_t g_at81uS2Value;   /* 0x2007C08C */
/* auto test 81<.S2: trip time */
extern uint16_t g_at81uS2Time;   /* 0x2007C08E */
/* auto test 81>.S2, second limit: trip time */
extern uint16_t g_at81oS2bTime;   /* 0x2007C090 */
/* auto test 81<.S2, second limit: trip time */
extern uint16_t g_at81uS2bTime;   /* 0x2007C092 */
/* auto test 81<.S2, second limit: trip value (result page 10) */
extern uint16_t g_at81uS2bValue;   /* 0x2007C094 */
/* auto test 81>.S2, second limit: trip value (result page 7) */
extern uint16_t g_at81oS2bValue;   /* 0x2007C096 */
/* auto test counter, EEPROM 0x2C */
extern uint16_t g_autoTestCount;   /* 0x2007C098 */
/* copy of g_autoTestTicks */
extern uint32_t g_autoTestTicksCopy;   /* 0x2007C1CC */
/* text tables x5: Autotest Fast, Autotest STD, PF Time Setting, QV Time Setting, Control 81.S1 */
extern const char *g_txtAutoTest[][10];   /* 0x2007CBE8 */

#endif
