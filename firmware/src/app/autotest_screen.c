/* Auto test screen (0x1D334), its Up/Down handler (0x1D50C) and the live page selector
 * (0x1E39C). The result pages are in autotest_pages.c. */
#include <stdint.h>
#include "menu.h"
#include "me3k_enums.h"

#define u8  uint8_t
#define u16 uint16_t

extern u8 LCD_DrawText(u8 col, u8 row, const char *s, u8 inv);
extern void Menu_Nop(void), AutoTest_Exit(void);   /* 0x258AC */
extern void AutoTest_ResultPage1(void), AutoTest_ResultPage2(void), AutoTest_ResultPage3(void), AutoTest_ResultPage4(void);   /* 0x1E584 0x1E6C4 0x1E824 0x1E984 */
extern void AutoTest_ResultPage5(void), AutoTest_ResultPage6(void), AutoTest_ResultPage7(void), AutoTest_ResultPage8(void);   /* 0x1D8B4 0x1DA08 0x1DB48 0x1DC88 */
extern void AutoTest_ResultPage9(void), AutoTest_ResultPage10(void);   /* 0x1DDDC 0x1DF1C */
void AutoTest_PageUpDown(void);

extern u8 g_stateFlags[8];   /* 0x100014B0 */
extern u16 g_autoTestTimer;   /* 0x2007C06E */
extern u8 g_autoTestStep;   /* 0x2007C06C */
extern const char k_txtFastAutoTestOk[], k_txtStdAutoTestOk[];   /* 0x63795 0x637A7 "Fast AutoTest OK!", "STD AutoTest OK! " */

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
		if (1 == ((unsigned)g_stateFlags[6] >> 7)) \
			LCD_DrawText(0, 0, k_txtFastAutoTestOk, 0); \
		else if (g_stateFlags[7] & 1) \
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
	u8 s;
	u8 i;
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
	u8 s;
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
	case 2: g_autoTestTimer = 15; AutoTest_ResultPage1(); break;
	case 4: g_autoTestTimer = 15; AutoTest_ResultPage2(); break;
	case 6: g_autoTestTimer = 15; AutoTest_ResultPage3(); break;
	case 8: g_autoTestTimer = 15; AutoTest_ResultPage4(); break;
	case 10: g_autoTestTimer = 15; AutoTest_ResultPage5(); break;
	case 12: g_autoTestTimer = 15; AutoTest_ResultPage6(); break;
	case 14: g_autoTestTimer = 15; AutoTest_ResultPage7(); break;
	case 16: g_autoTestTimer = 15; AutoTest_ResultPage8(); break;
	case 18: g_autoTestTimer = 15; AutoTest_ResultPage9(); break;
	case 20: g_autoTestTimer = 30; AutoTest_ResultPage10(); break;
	default:
		break;
	}
}

extern const char k_txtTest59S2[], k_txtTest27S1[], k_txtTest27S2[], k_txtTest81oS1[], k_txtTest81oS2[];
extern const char k_txtTest81uS1[], k_txtTest81uS2[];

/* 0x4B640 - auto test: start the next protection test of an even step (show "Testing ...", the
 * step becomes odd = running), back to the menu flags, step timer 0 */
void likely_AutoTest_NextStep(void)
{
	switch (g_autoTestStep)
	{
	case 2: g_autoTestStep = 3; LCD_DrawText(0, 0, k_txtTest59S2, 0); break;
	case 4: g_autoTestStep = 5; LCD_DrawText(0, 0, k_txtTest27S1, 0); break;
	case 6: g_autoTestStep = 7; LCD_DrawText(0, 0, k_txtTest27S2, 0); break;
	case 8: g_autoTestStep = 9; LCD_DrawText(0, 0, k_txtTest81oS1, 0); break;
	case 10: g_autoTestStep = 11; LCD_DrawText(0, 0, k_txtTest81oS2, 0); break;
	case 12: g_autoTestStep = 13; LCD_DrawText(0, 0, k_txtTest81uS1, 0); break;
	case 14: g_autoTestStep = 15; LCD_DrawText(0, 0, k_txtTest81uS1, 0); break;
	case 16: g_autoTestStep = 17; LCD_DrawText(0, 0, k_txtTest81uS2, 0); break;
	case 18: g_autoTestStep = 19; LCD_DrawText(0, 0, k_txtTest81uS2, 0); break;
	default:
		break;
	}
	g_sysFlags.inMenu = 1;
	g_menuSel = 0;
	g_menu[0].back = Menu_Nop;
	g_menu[0].ok = Menu_Nop;
	g_menu[0].up = Menu_Nop;
	g_menu[0].down = Menu_Nop;
	g_autoTestTimer = 0;
}

extern u8 g_clockBcd[7];   /* 0x2007C0A6 */
extern u16 g_autoTestGridV, g_autoTestGridF;   /* 0x10000434 0x10000436 */
extern u16 likely_g_at59S1Value, likely_g_at59S1Time, likely_g_at59S2Value, likely_g_at59S2Time, likely_g_at27S1Value, likely_g_at27S1Time;   /* 0x2007C070 0x2007C072 0x2007C074 0x2007C076 0x2007C078 0x2007C07A */
extern u16 likely_g_at27S2Value, likely_g_at27S2Time, likely_g_at81oS1Value, likely_g_at81oS1Time, likely_g_at81oS2Value, likely_g_at81oS2Time;   /* 0x2007C07C 0x2007C07E 0x2007C080 0x2007C082 0x2007C084 0x2007C086 */
extern u16 likely_g_at81uS1Value, likely_g_at81uS1Time, likely_g_at81uS2Value, likely_g_at81uS2Time, likely_g_at81oS2bTime, likely_g_at81uS2bTime;   /* 0x2007C088 0x2007C08A 0x2007C08C 0x2007C08E 0x2007C090 0x2007C092 */
extern u16 likely_g_at81uS2bValue, likely_g_at81oS2bValue, g_autoTestCount;   /* 0x2007C094 0x2007C096 0x2007C098 */
extern u8 likely_g_autoTestVoltLimits[], likely_g_autoTestFreqLimits[], g_autoTestDspParams[];   /* 0x10000DC8 0x10000DE8 0x10000E08 */
extern void AutotestCsv_Volt1(u8 a), AutotestCsv_Volt2(u8 a), maybe_AutotestCsv_OverFreq(u8 a), AutotestCsv_Freq1(u8 a);   /* 0x45E1C 0x4690C 0x43A6C */
extern void AutotestCsv_Freq2(u8 a), AutotestCsv_Freq3(u8 a), Ee_Save2C(void);   /* 0x44558 0x4506C */
extern u8 DspParam_Write(u8 id, u8 *buf);
extern void AutoTest_RunUpDown(void), likely_AutoTest_NextStep(void);

/* 0x25C74 - auto test: a step finished (g_autoTestStep even); store its trip value / time
 * (time with the seconds digit as offset) and show its result page; after the last step set the
 * test results, save and restore the DSP parameters */
void likely_AutoTest_StepDone(void)
{
	u16 v;
	u8 j = g_clockBcd[0] & 0xF;

	g_menuLast = 2;
	g_menuSel = 0;
	g_sysFlags.inMenu = 0;
	if (g_autoTestStep == 2) {
		likely_g_at59S1Value = g_autoTestGridV - 1;
		v = 90;
		likely_g_at59S1Time = v * 10 + j;
		AutoTest_ResultPage1();
	} else if (g_autoTestStep == 4) {
		likely_g_at59S2Value = g_autoTestGridV - 1;
		v = likely_g_autoTestVoltLimits[9] | likely_g_autoTestVoltLimits[8] << 8;
		likely_g_at59S2Time = v * 10 + j;
		AutoTest_ResultPage2();
	} else if (g_autoTestStep == 6) {
		likely_g_at27S1Value = g_autoTestGridV + 1;
		v = likely_g_autoTestVoltLimits[0xD] | likely_g_autoTestVoltLimits[0xC] << 8;
		likely_g_at27S1Time = v * 10 + j;
		AutoTest_ResultPage3();
	} else if (g_autoTestStep == 8) {
		likely_g_at27S2Value = g_autoTestGridV + 1;
		v = likely_g_autoTestVoltLimits[0x11] | likely_g_autoTestVoltLimits[0x10] << 8;
		likely_g_at27S2Time = v * 10 + j;
		AutoTest_ResultPage4();
	} else if (g_autoTestStep == 10) {
		likely_g_at81oS1Value = g_autoTestGridF - 1;
		v = likely_g_autoTestFreqLimits[5] | likely_g_autoTestFreqLimits[4] << 8;
		likely_g_at81oS1Time = v * 10 + j;
		AutoTest_ResultPage5();
	} else if (g_autoTestStep == 12) {
		likely_g_at81oS2Value = g_autoTestGridF - 1;
		v = 10;
		likely_g_at81oS2Time = v * 10 - j;
		AutoTest_ResultPage6();
	} else if (g_autoTestStep == 14) {
		likely_g_at81oS2bValue = g_autoTestGridF - 1;
		v = 100;
		likely_g_at81oS2bTime = v * 10 - j;
		AutoTest_ResultPage7();
	} else if (g_autoTestStep == 16) {
		likely_g_at81uS1Value = g_autoTestGridF + 1;
		v = likely_g_autoTestFreqLimits[0xD] | likely_g_autoTestFreqLimits[0xC] << 8;
		likely_g_at81uS1Time = v * 10 + j;
		AutoTest_ResultPage8();
	} else if (g_autoTestStep == 18) {
		likely_g_at81uS2Value = g_autoTestGridF + 1;
		v = 10;
		likely_g_at81uS2Time = v * 10 - j;
		AutoTest_ResultPage9();
	} else if (g_autoTestStep == 20) {
		likely_g_at81uS2bValue = g_autoTestGridF + 1;
		v = 400;
		likely_g_at81uS2bTime = v * 10 + j;
		AutoTest_ResultPage10();
		AutotestCsv_Volt1(1);
		AutotestCsv_Volt1(2);
		AutotestCsv_Volt2(1);
		AutotestCsv_Volt2(2);
		maybe_AutotestCsv_OverFreq(1);
		maybe_AutotestCsv_OverFreq(2);
		AutotestCsv_Freq1(2);
		AutotestCsv_Freq2(1);
		AutotestCsv_Freq2(2);
		AutotestCsv_Freq3(2);
		g_autoTestCount++;
		Ee_Save2C();
		DspParam_Write(0x31, likely_g_autoTestVoltLimits);
		DspParam_Write(0x32, likely_g_autoTestFreqLimits);
		DspParam_Write(0x30, g_autoTestDspParams);
		g_autoTestTimer = 30;
	}
	g_menu[0].back = AutoTest_Exit;
	g_menu[0].up = g_menu[0].ok = Menu_Nop;
	g_menu[0].down = AutoTest_RunUpDown;
	g_menu[1].back = AutoTest_Exit;
	g_menu[1].ok = Menu_Nop;
	g_menu[1].down = g_menu[1].up = AutoTest_RunUpDown;
	g_menu[2].back = AutoTest_Exit;
	g_menu[2].ok = likely_AutoTest_NextStep;
	g_menu[2].up = AutoTest_RunUpDown;
	g_menu[2].down = Menu_Nop;
}
