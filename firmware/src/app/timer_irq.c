/* Timer interrupt handlers. TIMER1: task tick dividers; TIMER3: fast control tick. */
#include "lpc17xx_timer.h"

typedef struct os_event OS_EVENT;
extern void OSIntEnter(void), OSIntExit(void);
extern uint8_t OSSemPost(OS_EVENT *pevent);
extern OS_EVENT *g_semTask07, *g_semTask10;
extern uint16_t g_timer1Cnt1, g_timer1Cnt2;   /* 0x2007C008 0x2007C00A tick counters */
extern struct { uint8_t b0; struct { uint8_t tick : 1; uint8_t f1 : 7; } b1; } g_stateFlags;   /* 0x100014B0 */
extern void Rs485_RxTimeoutTick(void), Port2_RxTimeoutTick(void), likely_SoftClock_Tick(void), Timer3_Jobs(void);   /* 0x39BF0 */

/* 0x4D27C - every 16th tick wakes Task07 and Task10 */
void TIMER1_IRQHandler(void)
{
	OSIntEnter();
	TIM_ClearIntPending(LPC_TIM1, TIM_MR0_INT);
	if (g_timer1Cnt1 >= 15)
	{
		g_timer1Cnt1 = 0;
		OSSemPost(g_semTask07);
	}
	else
		g_timer1Cnt1++;
	if (g_timer1Cnt2 >= 15)
	{
		g_timer1Cnt2 = 0;
		OSSemPost(g_semTask10);
	}
	else
		g_timer1Cnt2++;
	Rs485_RxTimeoutTick();
	Port2_RxTimeoutTick();
	OSIntExit();
}

/* 0x4D2F0 */
void TIMER2_IRQHandler(void)
{
	OSIntEnter();
	TIM_ClearIntPending(LPC_TIM2, TIM_MR0_INT);
	OSIntExit();
}

/* 0x4D308 */
void TIMER3_IRQHandler(void)
{
	OSIntEnter();
	TIM_ClearIntPending(LPC_TIM3, TIM_MR0_INT);
	g_stateFlags.b1.tick = 1;
	likely_SoftClock_Tick();
	Timer3_Jobs();
	OSIntExit();
}