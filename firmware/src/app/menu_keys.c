/* Two small key handlers: the running auto test and the System Information pages. */
#include <stdint.h>
#include "menu.h"
#include "me3k/autotest.h"
#include "me3k/dsplink.h"
#include "me3k/ui.h"
#include "me3k/state_flags.h"

/* 0x25BF0 - auto test running: only Back (leave the test) works; restore the DSP limits */
/* NO BIN MATCH, SAME EFFECT (AutoTest_RunKeys): same size; bic-r1 bit-clear shape of g_stateFlags in the original */
void AutoTest_RunKeys(void)
{
	g_menuLast = 0;
	g_menuSel = 0;
	g_menu[0].back = AutoTest_Exit;
	g_menu[0].up = Menu_Nop;
	g_menu[0].down = Menu_Nop;
	g_menu[0].ok = Menu_Nop;
	SF_SET(b6, autotest, 0);   /* CE_MODIFIED: SF_SET */
	SYSF_B2_SET(SYSF_B2_LIVE_SCREEN, 0);   /* CE_MODIFIED: locked */
	DspParam_Write(DSPPARAM_VOLT, g_autoTestVoltLimits);
	DspParam_Write(DSPPARAM_FREQ, g_autoTestFreqLimits);
	DspParam_Write(DSPPARAM_START, g_autoTestDspParams);
	LCD_DrawText(0, 0, k_txtBreakEsc, 0);
}

/* 0x26CB0 - System Information: four pages, OK does nothing, Up/Down turn the page */
/* NOT 1:1 (Menu_SystemInfoPages): bic-r1 bit-clear shape of g_stateFlags (3 instructions) */
void Menu_SystemInfoPages(void)
{
	uint8_t i = 0;
	SF_SET(b6, sysInfoPwd, 0);   /* CE_MODIFIED: SF_SET */
	g_menuSel = 0;
	g_menuLast = 3;
	for (i = 0; i < g_menuLast; i++) {
		g_menu[i].back = Menu_BackToMain2;
		g_menu[i].ok = Menu_Nop;
		g_menu[i].up = Menu_UpDownForward;
		g_menu[i].down = Menu_UpDownForward;
	}
	SystemInfo_Page(SYSINFO_REFRESH);
}
