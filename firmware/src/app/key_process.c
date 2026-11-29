/* Front-panel keys: scanned from the TIMER0 interrupt, debounced, and delivered to Task05 on
 * release. Key codes: 1 = Back, 2 = OK, 4 = Up, 8 = Down (from the menu table use in Task06:
 * key 1 runs the "back" handler, 4/8 move the selection). Two pin sets, chosen by
 * g_keyPinsAlt: P0.25/P0.24/P0.26/P0.23 or P1.20/P1.19/P1.21/P1.18. */
#include "LPC17xx.h"
#include <stdint.h>

typedef struct OS_EVENT OS_EVENT;
extern void OSIntEnter(void);
extern void OSIntExit(void);
extern uint8_t OSSemPost(OS_EVENT *pevent);
extern void TIM_ClearIntPending(LPC_TIM_TypeDef *TIMx, uint32_t IntFlag);

typedef struct
{
	uint8_t  unk00[9];
	uint8_t  code;             /* +0x09 key bits being held (latched max) */
	uint8_t  debounce;         /* +0x0A */
	uint8_t  released;         /* +0x0B 1 once the release event has been sent */
} KeyState_t;                  /* view of 0x100014B0 */

extern KeyState_t g_stateFlags;   /* 0x100014B0 */
extern uint16_t   g_keyHoldCnt;      /* 0x10000006: Back+OK hold time (0..250) */
extern uint16_t   g_keyRepeatCnt;    /* 0x10000008: auto-repeat timer */
extern uint8_t    g_keyEvent;        /* 0x2007C0A0: released key code for Task05 */
extern uint8_t    g_keyPinsAlt;      /* 0x2007C06B: 0 = keys on P0, else on P1 */
extern OS_EVENT  *g_semTask05;       /* 0x2007C010 */
extern void       Key_HoldAction(void);   /* 0x4FA8C */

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
		else { __nop(); }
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

