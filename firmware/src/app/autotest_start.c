/* Auto test start (menu). */
#include <stdint.h>
#include "menu.h"

#define u8 uint8_t

extern const char k_txtStartAutoTest[], k_txtTestFail[];   /* 0x6364D 0x6365F title, "Testfail         " */
extern u8 g_autoTestStep;   /* 0x2007C06C */
extern struct { u8 b[6]; struct { u8 f0 : 7; u8 autotestBegin1 : 1; } b6; struct { u8 f0 : 1; u8 f1 : 7; } b7; } g_stateFlags;   /* 0x100014B0 */
extern u8 LCD_DrawText(u8 col, u8 row, const char *s, u8 inv);
extern int AutoTest_Start(void);
extern void OSTimeDlyHMSM(u8 h, u8 m, u8 s, uint16_t ms);
extern void AutoTest_Exit(void), AutoTest_Run(void);   /* 0x258AC 0x2595C */

/* 0x30B58 - start the auto test (fails at once if AutoTest_Start reports an error) */
/* NO BIN MATCH, SAME EFFECT (AutoTest_Begin): same size; bic-r1 bit-clear shape of g_stateFlags in the original */
void AutoTest_Begin(void)
{
	NAV_PUSH_SEL();
	g_menuSel = 0;
	LCD_Clear();
	LCD_DrawText(0, 0, k_txtStartAutoTest, 0);
	if (AutoTest_Start())
	{
		LCD_DrawText(0, 0, k_txtTestFail, 0);
		OSTimeDlyHMSM(0, 0, 5, 0);
		AutoTest_Exit();
	}
	else
	{
		g_menuSel = 0;
		g_autoTestStep = 0;
		g_stateFlags.b6.autotestBegin1 = 1;
		g_stateFlags.b7.f0 = 0;
		OSTimeDlyHMSM(0, 0, 2, 0);
		AutoTest_Run();
	}
}

/* 0x30C04 - the same screen from another menu entry: clears autotestBegin1 and sets b7.f0 */
/* NO BIN MATCH, SAME EFFECT (AutoTest_Begin2): same size; bic-r1 bit-clear shape of g_stateFlags in the original */
void AutoTest_Begin2(void)
{
	NAV_PUSH_SEL();
	g_menuSel = 0;
	LCD_Clear();
	LCD_DrawText(0, 0, k_txtStartAutoTest, 0);
	if (AutoTest_Start())
	{
		LCD_DrawText(0, 0, k_txtTestFail, 0);
		OSTimeDlyHMSM(0, 0, 5, 0);
		AutoTest_Exit();
	}
	else
	{
		g_menuSel = 0;
		g_autoTestStep = 0;
		g_stateFlags.b6.autotestBegin1 = 0;
		g_stateFlags.b7.f0 = 1;
		OSTimeDlyHMSM(0, 0, 2, 0);
		AutoTest_Run();
	}
}