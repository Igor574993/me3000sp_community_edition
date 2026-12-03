/* Auto test start (menu). */
#include <stdint.h>
#include "menu.h"
#include "me3k/autotest.h"
#include "me3k/lcd.h"
#include "me3k/ui.h"
#include "me3k/state_flags.h"
#include "me3k/as_built.h"
ME3K_AS_BUILT_DATA(StateFlagsAlign1_t, g_stateFlagsAlign1, g_stateFlags);   /* byte-aligned view; see me3k/state_flags.h */

#define u8 uint8_t

extern void OSTimeDlyHMSM(u8 h, u8 m, u8 s, uint16_t ms);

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
		g_stateFlagsAlign1.b6.autotestBegin1 = 1;
		g_stateFlagsAlign1.b7.f0 = 0;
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
		g_stateFlagsAlign1.b6.autotestBegin1 = 0;
		g_stateFlagsAlign1.b7.f0 = 1;
		OSTimeDlyHMSM(0, 0, 2, 0);
		AutoTest_Run();
	}
}