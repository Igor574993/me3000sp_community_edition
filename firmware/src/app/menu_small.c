#include <stdint.h>
#include "menu.h"

#define u8 uint8_t

extern const char k_txtBreakEsc[];          /* 0x6363C "Break!(ESC) exit" */
extern struct { u8 b[6]; struct { u8 sysInfoPwd : 1; u8 f1 : 5; u8 autotest : 1; u8 autotestBegin1 : 1; } b6; u8 b7; } g_stateFlags;   /* 0x100014B0 */
extern u8 likely_g_autoTestVoltLimits[], likely_g_autoTestFreqLimits[], g_autoTestDspParams[];   /* 0x10000DC8 0x10000DE8 0x10000E08 */
extern u8 DspParam_Write(u8 id, u8 *buf);
extern void AutoTest_Exit(void);   /* 0x258AC */
extern void Menu_BackToMain2(void), Menu_UpDownForward(void);   /* 0x31820 */
extern void maybe_SystemInfo_Page(u8 page);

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
	g_stateFlags.b6.autotest = 0;
	g_sysFlags.inMenu = 0;
	DspParam_Write(0x31, likely_g_autoTestVoltLimits);
	DspParam_Write(0x32, likely_g_autoTestFreqLimits);
	DspParam_Write(0x30, g_autoTestDspParams);
	LCD_DrawText(0, 0, k_txtBreakEsc, 0);
}

/* 0x26CB0 - System Information: four pages, OK does nothing, Up/Down turn the page */
/* NOT 1:1 (Menu_SystemInfoPages): bic-r1 bit-clear shape of g_stateFlags (3 instructions) */
void Menu_SystemInfoPages(void)
{
	u8 i = 0;
	g_stateFlags.b6.sysInfoPwd = 0;
	g_menuSel = 0;
	g_menuLast = 3;
	for (i = 0; i < g_menuLast; i++) {
		g_menu[i].back = Menu_BackToMain2;
		g_menu[i].ok = Menu_Nop;
		g_menu[i].up = Menu_UpDownForward;
		g_menu[i].down = Menu_UpDownForward;
	}
	maybe_SystemInfo_Page(4);
}
