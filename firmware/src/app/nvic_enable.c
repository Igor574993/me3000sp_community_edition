/* 0x507DC / 0x50800: CMSIS 5 __NVIC_DisableIRQ / __NVIC_EnableIRQ as out-of-line functions
 * (called by the NXP I2C driver). */
#include <stdint.h>
#include "me3k/system.h"

typedef struct { volatile uint32_t ISER[8]; uint32_t r0[24]; volatile uint32_t ICER[8]; } NVIC_T;
#define NVIC ((NVIC_T *)(0xE000E000UL + 0x0100UL))

void NVIC_EnableIRQ2(int IRQn)
{
	if ((int32_t)(IRQn) >= 0)
	{
		__schedule_barrier();
		NVIC->ISER[(((uint32_t)IRQn) >> 5UL)] = (uint32_t)(1UL << (((uint32_t)IRQn) & 0x1FUL));
		__schedule_barrier();
	}
}

void NVIC_DisableIRQ2(int IRQn)
{
	if ((int32_t)(IRQn) >= 0)
	{
		NVIC->ICER[(((uint32_t)IRQn) >> 5UL)] = (uint32_t)(1UL << (((uint32_t)IRQn) & 0x1FUL));
		__dsb(0xF);
		__isb(0xF);
	}
}
