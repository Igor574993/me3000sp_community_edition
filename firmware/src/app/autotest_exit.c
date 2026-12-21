/* 0x258AC - leave the auto test: drop the auto-test step callback (g_uiPeriodicFn ==
 * AutoTest_Step) under the OS lock, clear the menu flags, back to the auto-test menu */
#include <stdint.h>
#include "menu.h"
#include "me3k/autotest.h"
#include "me3k/ui.h"
#include "me3k/state_flags.h"
#include "me3k/os.h"

typedef void (*Fn_t)(void);

/* NO BIN MATCH, SAME EFFECT (AutoTest_Exit): same size; the bit clears of g_stateFlags use the bic-r1 shape in the original (address reloaded for each clear), 5.06u7 keeps the address register */
void AutoTest_Exit(void)
{
	OS_ENTER_CRITICAL();
	if (g_uiPeriodicFn == AutoTest_Step) {
		g_uiPeriodicFn = 0;
		g_uiPeriodicFnShadow = 0;
		SYSF_B2_SET(SYSF_B2_LIVE_SCREEN, 0);   /* CE_MODIFIED: locked */
	}
	OS_EXIT_CRITICAL();
	g_autoTestTimer = 0;
	SF_SET(b6, autotest, 0);   /* CE_MODIFIED: SF_SET */
	g_menuTimeout = MENU_TICKS;
	NAV_POP_SEL();
	Menu_AutoTest();
	SF_SET(b6, autotestBegin1, 0);   /* CE_MODIFIED: SF_SET */
	SF_SET(b7, f0, 0);   /* CE_MODIFIED: SF_SET */
	SF_SET(b7, f1, 0);   /* CE_MODIFIED: SF_SET */
}
