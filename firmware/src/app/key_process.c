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
#include "me3k_enums.h"

/* counts of the key scan (TIMER0, every 20 ms) */
enum {
	KEY_DEBOUNCE     = 3,     /* scans until a key counts as pressed */
	KEY_REPEAT_SCANS = 20,    /* held longer: released by itself, so that it repeats */
	KEY_HOLD_RESTART = 200,   /* Back + OK held 4 s: Up then restarts */
	KEY_HOLD_MAX     = 250
};




/* 0x00025700 */
/* NO BIN MATCH, SAME EFFECT (Key_Process): the last store: original 'mov r0,r1; strb r4,[r0,#9]', here 'strb r4,[r1,#9]' (4 bytes shorter) */
void Key_Process(uint32_t back, uint32_t ok, uint32_t up, uint32_t down)
{
	int key = 0;

	if (back) key |= KEY_BACK;
	if (ok) key |= KEY_OK;
	if (up) key |= KEY_UP;
	if (down) key |= KEY_DOWN;
	if (g_stateFlags.code == KEY_BACK_OK)       /* Back + OK held */
	{
		g_keyHoldCnt++;
		if (g_keyHoldCnt > KEY_HOLD_MAX) g_keyHoldCnt = KEY_HOLD_MAX;
	}
	else if (g_keyHoldCnt)
	{
		g_keyHoldCnt--;
	}
	if ((g_keyHoldCnt >= KEY_HOLD_RESTART) && (g_stateFlags.code & KEY_UP))
	{
		CE_RESTART_NOTE(CE_RR_KEYS);   /* CE_MODIFIED: "Last restart" (me3k/ce.h) */
		Key_HoldAction();
	}
	if ((g_stateFlags.code == KEY_UP) || (g_stateFlags.code == KEY_DOWN) ||
	    (g_stateFlags.code == KEY_BACK) || (g_stateFlags.code == KEY_OK))
	{
		g_keyRepeatCnt++;
		if (g_keyRepeatCnt > KEY_REPEAT_SCANS)    /* held: auto-repeat */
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
		if (g_stateFlags.debounce >= KEY_DEBOUNCE)
		{
			g_stateFlags.debounce = 0;
			if (g_stateFlags.code < key)
			{
				g_stateFlags.released = 0; g_stateFlags.code = key;
			}
		}
	}
}

