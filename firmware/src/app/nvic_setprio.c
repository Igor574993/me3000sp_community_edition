/* 0x4B150 - set an interrupt's priority and enable it, in privileged mode inside a critical
 * section (tasks run unprivileged). Uses the CMSIS 5 inline NVIC helpers; system handlers
 * (MemManage, BusFault, UsageFault) are enabled through SCB->SHCSR. */
#include <stdint.h>
#include "me3k/system.h"
#include "me3k/os.h"
#include "LPC17xx.h"

#define __NVIC_PRIO_BITS 5


static __inline void __NVIC_SetPriority(int32_t IRQn, uint32_t priority)
{
	if ((int32_t)(IRQn) >= 0)
		NVIC->IP[((uint32_t)IRQn)] = (uint8_t)((priority << (8U - __NVIC_PRIO_BITS)) & (uint32_t)0xFFUL);
	else
		SCB->SHP[(((uint32_t)IRQn) & 0xFUL) - 4UL] = (uint8_t)((priority << (8U - __NVIC_PRIO_BITS)) & (uint32_t)0xFFUL);
}

static __inline void __NVIC_EnableIRQ(int32_t IRQn)
{
	if ((int32_t)(IRQn) >= 0)
	{
		__schedule_barrier();
		NVIC->ISER[(((uint32_t)IRQn) >> 5UL)] = (uint32_t)(1UL << (((uint32_t)IRQn) & 0x1FUL));
		__schedule_barrier();
	}
}

uint8_t NVIC_SetPriorityEnable(int32_t irq, uint32_t prio)
{
	OS_ENTER_CRITICAL();
	OS_SET_PRIVILEGED();
	__NVIC_SetPriority(irq, prio);
	if (irq >= 0) {
		__NVIC_EnableIRQ(irq);
	} else {
		switch (irq) {
		case -12: SCB->SHCSR |= 1UL << 16; break;
		case -11: SCB->SHCSR |= 1UL << 17; break;
		case -10: SCB->SHCSR |= 1UL << 18; break;
		default: break;
		}
	}
	OS_SET_UNPRIVILEGED();
	OS_EXIT_CRITICAL();
	return 3;   /* armcc -O0 returns the last r0 (the svc operation 3); no caller uses it */
}
