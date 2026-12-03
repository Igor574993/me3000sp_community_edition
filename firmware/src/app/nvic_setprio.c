/* 0x4B150 - set an interrupt's priority and enable it, in privileged mode inside a critical
 * section (tasks run unprivileged). Uses the CMSIS 5 inline NVIC helpers; system handlers
 * (MemManage, BusFault, UsageFault) are enabled through SCB->SHCSR. */
#include <stdint.h>
#include "me3k/system.h"

typedef struct { volatile uint32_t ISER[8]; uint32_t r0[24]; volatile uint32_t ICER[8]; uint32_t r1[24];
                 volatile uint32_t ISPR[8]; uint32_t r2[24]; volatile uint32_t ICPR[8]; uint32_t r3[24];
                 volatile uint32_t IABR[8]; uint32_t r4[56]; volatile uint8_t IP[240]; } NVIC_T;
typedef struct { volatile uint32_t CPUID, ICSR, VTOR, AIRCR, SCR, CCR; volatile uint8_t SHP[12];
                 volatile uint32_t SHCSR; } SCB_T;
#define NVIC ((NVIC_T *)(0xE000E000UL + 0x0100UL))
#define SCB  ((SCB_T *)(0xE000E000UL + 0x0D00UL))
#define __NVIC_PRIO_BITS 5

void __svc(0) OS_Svc(int op);
extern void OS_SetUnprivileged(void);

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
	OS_Svc(2);
	OS_Svc(4);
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
	OS_SetUnprivileged();
	OS_Svc(3);
#ifndef __CC_ARM
	return 3;   /* armcc -O0 returns the last r0 (the svc operation 3); no caller uses it */
#endif
}
