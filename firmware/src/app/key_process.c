/* Front-panel keys: scanned from the TIMER0 interrupt, debounced, and delivered to Task05 on
 * release. Key codes: 1 = Back, 2 = OK, 4 = Up, 8 = Down (from the menu table use in Task06:
 * key 1 runs the "back" handler, 4/8 move the selection). Two pin sets, chosen by
 * g_keyPinsAlt: P0.25/P0.24/P0.26/P0.23 or P1.20/P1.19/P1.21/P1.18.
 * CE_MODIFIED (whole file): the original's __nop() fillers are left out (one cycle each, no timing role). */
#include "LPC17xx.h"
#include <stdint.h>
#include "me3k/system.h"
#include "me3k/ui.h"
#include "me3k/state_flags.h"
#include "me3k/os.h"
#include "me3k/hw.h"
#include "me3k/ce.h"




/* 0x00025700 */
/* NO BIN MATCH, SAME EFFECT (Key_Process): the last store: original 'mov r0,r1; strb r4,[r0,#9]', here 'strb r4,[r1,#9]' (4 bytes shorter) */
void Key_Process(uint32_t back, uint32_t ok, uint32_t up, uint32_t down)
{
	int key = 0;

	if (back) key |= 1;
	if (ok) key |= 2;
	if (up) key |= 4;
	if (down) key |= 8;
	if (g_stateFlags.code == 3)                 /* Back + OK held */
	{
		g_keyHoldCnt++;
		if (g_keyHoldCnt > 250) g_keyHoldCnt = 250;
	}
	else if (g_keyHoldCnt)
	{
		g_keyHoldCnt--;
	}
	if ((g_keyHoldCnt >= 200) && (g_stateFlags.code & 4))
	{
		CE_RESTART_NOTE(CE_RR_KEYS);   /* CE_MODIFIED: "Last restart" (me3k/ce.h) */
		Key_HoldAction();
	}
	if ((g_stateFlags.code == 4) || (g_stateFlags.code == 8) ||
	    (g_stateFlags.code == 1) || (g_stateFlags.code == 2))
	{
		g_keyRepeatCnt++;
		if (g_keyRepeatCnt > 20)                  /* held: auto-repeat */
		{
			g_keyRepeatCnt = 31;
			key = 0;
		}
	}
	else if (g_keyRepeatCnt > 5)
	{
		g_keyRepeatCnt -= 5;
	}
	else
	{
		g_keyRepeatCnt = 0;
	}
	if (key == 0)
	{
		if (g_stateFlags.released == 0)
		{
			g_stateFlags.debounce = 0;
			g_stateFlags.released++;
			g_keyEvent = g_stateFlags.code;
			g_stateFlags.code = 0;
			if (g_keyEvent)
			{
				OSSemPost(g_semTask05);
			}
		}
	}
	else
	{
		g_stateFlags.debounce++;
		if (g_stateFlags.debounce >= 3)
		{
			g_stateFlags.debounce = 0;
			if (g_stateFlags.code < key)
			{
				g_stateFlags.released = 0; g_stateFlags.code = key;
			}
		}
	}
}

