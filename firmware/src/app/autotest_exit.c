/* 0x258AC - leave the auto test: drop the auto-test step callback (g_uiPeriodicFn ==
 * AutoTest_Step) under the OS lock, clear the menu flags, back to the auto-test menu */
#include <stdint.h>
#include "menu.h"

#define u8  uint8_t
#define u16 uint16_t
#define u32 uint32_t

typedef void (*Fn_t)(void);
void __svc(0) OS_Svc(int op);
extern Fn_t g_uiPeriodicFn;   /* 0x2007C050 */
extern Fn_t maybe_g_uiPeriodicFnPrev;   /* 0x2007C054 */
extern void AutoTest_Step(void);   /* 0x41B9C */
extern u16 g_autoTestTimer;   /* 0x2007C06E */
extern u32 g_menuTimeout;   /* 0x2007C0FC */
extern struct {
	u8 b[6];
	struct { u8 f0 : 6; u8 autotest : 1; u8 autotestBegin1 : 1; } b6;
	struct { u8 f0 : 1; u8 f1 : 1; u8 f2 : 6; } b7;
} g_stateFlags;   /* 0x100014B0 */
extern void Menu_AutoTest(void);

/* NO BIN MATCH, SAME EFFECT (AutoTest_Exit): same size; the bit clears of g_stateFlags use the bic-r1 shape in the original (address reloaded for each clear), 5.06u7 keeps the address register */
void AutoTest_Exit(void)
{
	OS_Svc(2);
	if (g_uiPeriodicFn == AutoTest_Step) {
		g_uiPeriodicFn = 0;
		maybe_g_uiPeriodicFnPrev = 0;
		g_sysFlags.inMenu = 0;
	}
	OS_Svc(3);
	g_autoTestTimer = 0;
	g_stateFlags.b6.autotest = 0;
	g_menuTimeout = 6000;
	NAV_POP_SEL();
	Menu_AutoTest();
	g_stateFlags.b6.autotestBegin1 = 0;
	g_stateFlags.b7.f0 = 0;
	g_stateFlags.b7.f1 = 0;
}
