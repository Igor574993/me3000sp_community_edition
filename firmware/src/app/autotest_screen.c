/* Auto test screen (0x1D334), its Up/Down handler (0x1D50C) and the live page selector
 * (0x1E39C). The result pages are in autotest_pages.c. */
#include <stdint.h>
#include "menu.h"
#include "me3k_enums.h"
#include "me3k/autotest.h"
#include "me3k/dsplink.h"
#include "me3k/lcd.h"
#include "me3k/settings.h"
#include "me3k/ui.h"
#include "me3k/state_flags.h"
#include "me3k/clock.h"

#define SHOW_PAGE(fn) \
	s = g_menuSel; \
	g_menuSel = 1; \
	fn(); \
	g_menuSel = s;

/* page g_menuSel: 0 = result line, 1.. = the ten test pages (value view) */
#define AUTOTEST_SHOW() \
	switch (g_menuSel) \
	{ \
	case 0: \
		if (1 == ((unsigned)g_stateFlags.b6.byte >> 7)) \
			LCD_DrawText(0, 0, k_txtFastAutoTestOk, 0); \
		else if (g_stateFlags.b7.byte & 1) \
			LCD_DrawText(0, 0, k_txtStdAutoTestOk, 0); \
		break; \
	case 1: SHOW_PAGE(AutoTest_ResultPage1) break; \
	case 2: SHOW_PAGE(AutoTest_ResultPage2) break; \
	case 3: SHOW_PAGE(AutoTest_ResultPage3) break; \
	case 4: SHOW_PAGE(AutoTest_ResultPage4) break; \
	case 5: SHOW_PAGE(AutoTest_ResultPage5) break; \
	case 6: SHOW_PAGE(AutoTest_ResultPage6) break; \
	case 7: SHOW_PAGE(AutoTest_ResultPage7) break; \
	case 8: SHOW_PAGE(AutoTest_ResultPage8) break; \
	case 9: SHOW_PAGE(AutoTest_ResultPage9) break; \
	case 10: SHOW_PAGE(AutoTest_ResultPage10) break; \
	default: \
		break; \
	}

/* 0x1D334 */
void AutoTest_DrawRunning(void)
{
	uint8_t s;
	uint8_t i;
	g_menuSel = 0;
	g_menuLast = 10;
	g_menu[0].back = AutoTest_Exit;
	g_menu[0].up = g_menu[0].ok = Menu_Nop;
	g_menu[0].down = AutoTest_PageUpDown;
	for (i = 1; i < g_menuLast; i++)
	{
		g_menu[i].ok = g_menu[i].back = Menu_Nop;
		g_menu[i].up = AutoTest_PageUpDown;
		g_menu[i].down = AutoTest_PageUpDown;
	}
	g_menu[g_menuLast].back = AutoTest_Exit;
	g_menu[g_menuLast].ok = Menu_Nop;
	g_menu[g_menuLast].up = AutoTest_PageUpDown;
	g_menu[g_menuLast].down = Menu_Nop;
	AUTOTEST_SHOW()
}

/* 0x1D50C - Up/Down: previous / next page */
void AutoTest_PageUpDown(void)
{
	uint8_t s;
	switch (g_key)
	{
	case KEY_UP:
		if (g_menuSel > 0)
			g_menuSel--;
		break;
	case KEY_DOWN:
		if (g_menuSel < g_menuLast)
			g_menuSel++;
		break;
	default:
		break;
	}
	g_autoTestTimer = 60;
	AUTOTEST_SHOW()
}

/* 0x1E39C - Up/Down while the test runs: g_autoTestStep is the running test step */
void AutoTest_RunUpDown(void)
{
	switch (g_key)
	{
	case KEY_UP:
		if (g_menuSel > 0)
			g_menuSel--;
		break;
	case KEY_DOWN:
		if (g_menuSel < g_menuLast)
			g_menuSel++;
		break;
	default:
		break;
	}
	switch (g_autoTestStep)
	{
	case AUTOTEST_59_S1_DONE: g_autoTestTimer = 15; AutoTest_ResultPage1(); break;
	case AUTOTEST_59_S2_DONE: g_autoTestTimer = 15; AutoTest_ResultPage2(); break;
	case AUTOTEST_27_S1_DONE: g_autoTestTimer = 15; AutoTest_ResultPage3(); break;
	case AUTOTEST_27_S2_DONE: g_autoTestTimer = 15; AutoTest_ResultPage4(); break;
	case AUTOTEST_81OVER_S1_DONE: g_autoTestTimer = 15; AutoTest_ResultPage5(); break;
	case AUTOTEST_81OVER_S2_DONE: g_autoTestTimer = 15; AutoTest_ResultPage6(); break;
	case AUTOTEST_81OVER_S2B_DONE: g_autoTestTimer = 15; AutoTest_ResultPage7(); break;
	case AUTOTEST_81UNDER_S1_DONE: g_autoTestTimer = 15; AutoTest_ResultPage8(); break;
	case AUTOTEST_81UNDER_S2_DONE: g_autoTestTimer = 15; AutoTest_ResultPage9(); break;
	case AUTOTEST_81UNDER_S2B_DONE: g_autoTestTimer = 30; AutoTest_ResultPage10(); break;
	default:
		break;
	}
}

/* 0x4B640 - auto test: start the next protection test of an even step (show "Testing ...", the
 * step becomes odd = running), back to the menu flags, step timer 0 */
void AutoTest_NextStep(void)
{
	switch (g_autoTestStep)
	{
	case AUTOTEST_59_S1_DONE: g_autoTestStep = AUTOTEST_59_S2; LCD_DrawText(0, 0, k_txtTest59S2, 0); break;
	case AUTOTEST_59_S2_DONE: g_autoTestStep = AUTOTEST_27_S1; LCD_DrawText(0, 0, k_txtTest27S1, 0); break;
	case AUTOTEST_27_S1_DONE: g_autoTestStep = AUTOTEST_27_S2; LCD_DrawText(0, 0, k_txtTest27S2, 0); break;
	case AUTOTEST_27_S2_DONE: g_autoTestStep = AUTOTEST_81OVER_S1; LCD_DrawText(0, 0, k_txtTest81oS1, 0); break;
	case AUTOTEST_81OVER_S1_DONE: g_autoTestStep = AUTOTEST_81OVER_S2; LCD_DrawText(0, 0, k_txtTest81oS2, 0); break;
	case AUTOTEST_81OVER_S2_DONE: g_autoTestStep = AUTOTEST_81OVER_S2B; LCD_DrawText(0, 0, k_txtTest81uS1, 0); break;
	case AUTOTEST_81OVER_S2B_DONE: g_autoTestStep = AUTOTEST_81UNDER_S1; LCD_DrawText(0, 0, k_txtTest81uS1, 0); break;
	case AUTOTEST_81UNDER_S1_DONE: g_autoTestStep = AUTOTEST_81UNDER_S2; LCD_DrawText(0, 0, k_txtTest81uS2, 0); break;
	case AUTOTEST_81UNDER_S2_DONE: g_autoTestStep = AUTOTEST_81UNDER_S2B; LCD_DrawText(0, 0, k_txtTest81uS2, 0); break;
	default:
		break;
	}
	SYSF_B2_SET(SYSF_B2_LIVE_SCREEN, 1);   /* CE_MODIFIED: locked */
	g_menuSel = 0;
	g_menu[0].back = Menu_Nop;
	g_menu[0].ok = Menu_Nop;
	g_menu[0].up = Menu_Nop;
	g_menu[0].down = Menu_Nop;
	g_autoTestTimer = 0;
}

/* 0x25C74 - auto test: a step finished (g_autoTestStep even); store its trip value / time
 * (time with the seconds digit as offset) and show its result page; after the last step set the
 * test results, save and restore the DSP parameters */
void AutoTest_StepDone(void)
{
	uint16_t v;
	uint8_t j = g_clockBcd.sec & 0xF;

	g_menuLast = 2;
	g_menuSel = 0;
	SYSF_B2_SET(SYSF_B2_LIVE_SCREEN, 0);   /* CE_MODIFIED: locked */
	if (g_autoTestStep == AUTOTEST_59_S1_DONE) {
		g_at59S1Value = g_autoTestGridV - 1;
		v = 90;
		g_at59S1Time = v * 10 + j;
		AutoTest_ResultPage1();
	} else if (g_autoTestStep == AUTOTEST_59_S2_DONE) {
		g_at59S2Value = g_autoTestGridV - 1;
		v = g_autoTestVoltLimits[ATLIM_OVER_S2_TIME + 1] | g_autoTestVoltLimits[ATLIM_OVER_S2_TIME] << 8;
		g_at59S2Time = v * 10 + j;
		AutoTest_ResultPage2();
	} else if (g_autoTestStep == AUTOTEST_27_S1_DONE) {
		g_at27S1Value = g_autoTestGridV + 1;
		v = g_autoTestVoltLimits[ATLIM_UNDER_S1_TIME + 1] | g_autoTestVoltLimits[ATLIM_UNDER_S1_TIME] << 8;
		g_at27S1Time = v * 10 + j;
		AutoTest_ResultPage3();
	} else if (g_autoTestStep == AUTOTEST_27_S2_DONE) {
		g_at27S2Value = g_autoTestGridV + 1;
		v = g_autoTestVoltLimits[ATLIM_UNDER_S2_TIME + 1] | g_autoTestVoltLimits[ATLIM_UNDER_S2_TIME] << 8;
		g_at27S2Time = v * 10 + j;
		AutoTest_ResultPage4();
	} else if (g_autoTestStep == AUTOTEST_81OVER_S1_DONE) {
		g_at81oS1Value = g_autoTestGridF - 1;
		v = g_autoTestFreqLimits[ATLIM_OVER_S1_TIME + 1] | g_autoTestFreqLimits[ATLIM_OVER_S1_TIME] << 8;
		g_at81oS1Time = v * 10 + j;
		AutoTest_ResultPage5();
	} else if (g_autoTestStep == AUTOTEST_81OVER_S2_DONE) {
		g_at81oS2Value = g_autoTestGridF - 1;
		v = 10;
		g_at81oS2Time = v * 10 - j;
		AutoTest_ResultPage6();
	} else if (g_autoTestStep == AUTOTEST_81OVER_S2B_DONE) {
		g_at81oS2bValue = g_autoTestGridF - 1;
		v = 100;
		g_at81oS2bTime = v * 10 - j;
		AutoTest_ResultPage7();
	} else if (g_autoTestStep == AUTOTEST_81UNDER_S1_DONE) {
		g_at81uS1Value = g_autoTestGridF + 1;
		v = g_autoTestFreqLimits[ATLIM_UNDER_S1_TIME + 1] | g_autoTestFreqLimits[ATLIM_UNDER_S1_TIME] << 8;
		g_at81uS1Time = v * 10 + j;
		AutoTest_ResultPage8();
	} else if (g_autoTestStep == AUTOTEST_81UNDER_S2_DONE) {
		g_at81uS2Value = g_autoTestGridF + 1;
		v = 10;
		g_at81uS2Time = v * 10 - j;
		AutoTest_ResultPage9();
	} else if (g_autoTestStep == AUTOTEST_81UNDER_S2B_DONE) {
		g_at81uS2bValue = g_autoTestGridF + 1;
		v = 400;
		g_at81uS2bTime = v * 10 + j;
		AutoTest_ResultPage10();
		AutotestCsv_Volt1(1);
		AutotestCsv_Volt1(2);
		AutotestCsv_Volt2(1);
		AutotestCsv_Volt2(2);
		AutotestCsv_OverFreq(1);
		AutotestCsv_OverFreq(2);
		AutotestCsv_Freq1(2);
		AutotestCsv_Freq2(1);
		AutotestCsv_Freq2(2);
		AutotestCsv_Freq3(2);
		g_autoTestCount++;
		AutoTestCount_Save();
		DspParam_Write(DSPPARAM_VOLT, g_autoTestVoltLimits);
		DspParam_Write(DSPPARAM_FREQ, g_autoTestFreqLimits);
		DspParam_Write(DSPPARAM_START, g_autoTestDspParams);
		g_autoTestTimer = 30;
	}
	g_menu[0].back = AutoTest_Exit;
	g_menu[0].up = g_menu[0].ok = Menu_Nop;
	g_menu[0].down = AutoTest_RunUpDown;
	g_menu[1].back = AutoTest_Exit;
	g_menu[1].ok = Menu_Nop;
	g_menu[1].down = g_menu[1].up = AutoTest_RunUpDown;
	g_menu[2].back = AutoTest_Exit;
	g_menu[2].ok = AutoTest_NextStep;
	g_menu[2].up = AutoTest_RunUpDown;
	g_menu[2].down = Menu_Nop;
}
