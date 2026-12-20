/* uC/OS-II Cortex-M3 port, C part: the (empty) hooks, 0x183D0..0x183E7. */
#include "ucos_ii.h"
#include "me3k/system.h"

/* 0x183D0 */
void OSInitHookBegin(void)
{
}

/* 0x183D2 */
void OSInitHookEnd(void)
{
}

/* 0x183D4 */
void OSTaskCreateHook(OS_TCB *ptcb)
{
	ptcb = ptcb;
}

/* 0x183D8 */
void OSTaskDelHook(OS_TCB *ptcb)
{
	ptcb = ptcb;
}

/* 0x183DC */
void OSTaskIdleHook(void)
{
}

/* 0x183DE */
void OSTaskStatHook(void)
{
}

/* 0x183E0 */
void OSTaskSwHook(void)
{
}

/* 0x183E2 */
void OSTCBInitHook(OS_TCB *ptcb)
{
	ptcb = ptcb;
}

/* 0x183E6 */
void OSTimeTickHook(void)
{
}

/* 0x3803C - initial stack frame: xPSR, PC = task entry trampoline (0x18384), LR, R12, R3, R2,
 * R1 = task, R0 = pdata, R11..R4 */
extern void OS_TaskEntry(void);
OS_STK *OSTaskStkInit (void (*task)(void *pd), void *pdata, OS_STK *ptos, INT16U opt)
{
	OS_STK *stk;

	opt = opt;
	stk = (OS_STK *)((INT32U)ptos & 0xFFFFFFF8);
	*(stk)   = (INT32U)0x01000000L;
	*(--stk) = (INT32U)OS_TaskEntry;
	*(--stk) = 0;
	*(--stk) = 0;
	*(--stk) = 0;
	*(--stk) = 0;
	*(--stk) = (INT32U)task;
	*(--stk) = (INT32U)pdata;
	*(--stk) = 0;
	*(--stk) = 0;
	*(--stk) = 0;
	*(--stk) = 0;
	*(--stk) = 0;
	*(--stk) = 0;
	*(--stk) = 0;
	*(--stk) = 0;
	*(--stk) = 0;
	return (stk);
}

/* 0x37D34 - PendSV / SysTick at the lowest priorities, SysTick from the calibration value
 * (scaled 96 MHz / 100 MHz), then start the highest priority task */
extern void OSStartHighRdy(void);
typedef struct { volatile INT32U CTRL, LOAD, VAL, CALIB; } SysTick_T;
#define SYSTICK ((SysTick_T *)0xE000E010)

void OS_CPU_StartWithSysTick(void)
{
	NVIC_SetPriorityEnable(-2, 0x1F);
	NVIC_SetPriorityEnable(-1, 0x1E);
	OS_SET_PRIVILEGED();
	/* CE_MODIFIED: integer arithmetic (original: (INT32U)((double)(CALIB + 1) * 96000000.0 /
	 * 100000000.0) - 1). The same value for every 32-bit CALIB, compared exhaustively (only where
	 * 0.96 x is whole could the two differ: all multiples of 25 up to 2^32 checked); no overflow.
	 * Without it the double-precision library routines (about 2 KB of flash) are not linked. */
	{
		INT32U x = SYSTICK->CALIB + 1;

		SYSTICK->LOAD = x / 25 * 24 + x % 25 * 24 / 25 - 1;
	}
	SYSTICK->VAL = 0;
	SYSTICK->CTRL = 7;
	OSStartHighRdy();
}