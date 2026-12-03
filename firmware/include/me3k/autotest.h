/* include/me3k/autotest.h - auto test (Italian grid code CEI 0-21) and its CSV report.
 * The prototypes of the functions defined in the files named below, with the types of their
 * definitions. Each C file includes the headers of the functions it defines, so the compiler
 * checks prototype and definition. A new function gets its prototype here, not an extern
 * declaration in the C files that call it. */
#ifndef ME3K_AUTOTEST_H
#define ME3K_AUTOTEST_H

#include <stdint.h>

/* ---- src/app/autotest_csv_43a6c.c ---- */
void AutotestCsv_Freq1(uint8_t ph);

/* ---- src/app/autotest_csv_44558.c ---- */
void AutotestCsv_Freq2(uint8_t ph);

/* ---- src/app/autotest_csv_4506c.c ---- */
void AutotestCsv_Freq3(uint8_t ph);

/* ---- src/app/autotest_csv_45e1c.c ---- */
void AutotestCsv_Volt1(uint8_t ph);

/* ---- src/app/autotest_csv_4690c.c ---- */
void AutotestCsv_Volt2(uint8_t ph);

/* ---- src/app/autotest_csv_dt.c ---- */
void likely_AutotestCsv_DateTime(void);

/* ---- src/app/autotest_csv_eol.c ---- */
void likely_AutotestCsv_EndLine(void);

/* ---- src/app/autotest_csv_model.c ---- */
void likely_AutotestCsv_Model(void);

/* ---- src/app/autotest_csv_overfreq.c ---- */
void maybe_AutotestCsv_OverFreq(uint8_t ph);

/* ---- src/app/autotest_csv_sn.c ---- */
void likely_AutotestCsv_Serial(void);

/* ---- src/app/autotest_csv_ver.c ---- */
void likely_AutotestCsv_Version(void);

/* ---- src/app/autotest_detail.c ---- */
/* test 81>.S<k> / 81<.S<k>: threshold (Hz) and trip time */
void AutoTest_Detail81oS1(uint8_t k);
void AutoTest_Detail81uS1(uint8_t k);
void AutoTest_Detail27S1(uint8_t k);
void AutoTest_Detail27S2(uint8_t k);
/* draw "ff.ffHz ttt0ms"-style line at (col,row): f / 100 Hz, t in 10 ms with blank leading digits */
void likely_AutoTest_DrawFreqLine(uint8_t col, uint8_t row, uint16_t f, uint16_t t);
/* draw "vvv.vV ttt0ms"-style line at (col,row): v / 10 V (blank leading digit) */
void likely_AutoTest_DrawVoltLine(uint8_t col, uint8_t row, uint16_t v, uint16_t t);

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
void likely_AutoTest_NextStep(void);
/* auto test: a step finished (g_autoTestStep even); store its trip value / time (time with the seconds digit ... */
void likely_AutoTest_StepDone(void);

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

/* ---- src/app/menu_small.c ---- */
/* auto test running: only Back (leave the test) works; restore the DSP limits */
void AutoTest_RunKeys(void);

/* ---- src/app/sys_1bc.c ---- */
/* start the auto test: DSP parameter 0x30 with the limits set to 0x0A00 */
int AutoTest_Start(void);

/* ---- src/app/sys_21x.c ---- */
/* "DFLT:" value on row, "RSLT:" value on row + 1 */
void AutoTest_DrawDfltRslt(uint8_t row, uint16_t dflt, uint16_t dfmt, uint16_t rslt, uint16_t rfmt);
void likely_AutoTest_DrawFreqResult(uint8_t row, uint16_t dflt, uint16_t dfmt, uint16_t rslt, uint16_t rfmt);

#endif
