/* 0x258AC - leave the auto test: drop the auto-test step callback (g_uiPeriodicFn ==
 * AutoTest_Step) under the OS lock, clear the menu flags, back to the auto-test menu */
#include <stdint.h>
#include "menu.h"
#include "me3k/autotest.h"
#include "me3k/ui.h"
#include "me3k/state_flags.h"
#include "me3k/as_built.h"
ME3K_AS_BUILT_DATA(StateFlagsAlign1_t, g_stateFlagsAlign1, g_stateFlags);   /* byte-aligned view; see me3k/state_flags.h */

#define u8  uint8_t
#define u16 uint16_t
#define u32 uint32_t

typedef void (*Fn_t)(void);
void __svc(0) OS_Svc(int op);
extern Fn_t g_uiPeriodicFn;   /* 0x2007C050 */
extern Fn_t maybe_g_uiPeriodicFnPrev;   /* 0x2007C054 */

/* NO BIN MATCH, SAME EFFECT (AutoTest_Exit): same size; the bit clears of g_stateFlags use the bic-r1 shape in the original (address reloaded for each clear), 5.06u7 keeps the address register */
void AutoTest_Exit(void)
{
	OS_Svc(2);
	if (g_uiPeriodicFn == AutoTest_Step) {
		g_uiPeriodicFn = 0;
		maybe_g_uiPeriodicFnPrev = 0;
		g_sysFlags.b2.liveScreen = 0;
	}
	OS_Svc(3);
	g_autoTestTimer = 0;
	g_stateFlagsAlign1.b6.autotest = 0;
	g_menuTimeout = 6000;
	NAV_POP_SEL();
	Menu_AutoTest();
	g_stateFlagsAlign1.b6.autotestBegin1 = 0;
	g_stateFlagsAlign1.b7.f0 = 0;
	g_stateFlagsAlign1.b7.f1 = 0;
}
