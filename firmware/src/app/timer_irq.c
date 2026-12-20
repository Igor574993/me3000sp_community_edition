/* Timer interrupt handlers. TIMER1: task tick dividers; TIMER3: fast control tick. */
#include "lpc17xx_timer.h"
#include "me3k/battery.h"
#include "me3k/clock.h"
#include "me3k/modbus.h"
#include "me3k/system.h"
#include "me3k/state_flags.h"
#include "me3k/os.h"
#include "me3k/ce.h"   /* CE_MODIFIED: the RS485 fast wake */


/* 0x4D27C - every 16th tick wakes Task07 and Task10 (CE_MODIFIED: and CE_Rs485_Tick may wake Task07 between) */
void TIMER1_IRQHandler(void)
{
	OSIntEnter();
	TIM_ClearIntPending(LPC_TIM1, TIM_MR0_INT);
	if (g_timer1Cnt1 >= 15)
	{
		g_timer1Cnt1 = 0;
		CE_Rs485_TickPost();   /* CE_MODIFIED (added): this wake is the 160 ms one (gcc/port/ce_rs485.c) */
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
	Uart0_RxTimeoutTick();
	CE_Rs485_Tick();   /* CE_MODIFIED (added): the RS485 fast wake, a request answered once the line is quiet (gcc/port/ce_rs485.c) */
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
	SoftClock_Tick();
	Timer3_Jobs();
	OSIntExit();
}