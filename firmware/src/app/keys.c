/* Front-panel keys, scanning part (0x4DE1C, called from TIMER0_IRQHandler). Key codes:
 * 1 = Back, 2 = OK, 4 = Up, 8 = Down (from the menu table use in Task06: key 1 runs the "back"
 * handler, 4/8 move the selection). Two pin sets, chosen by g_keyPinsAlt:
 * P0.25/P0.24/P0.26/P0.23 or P1.20/P1.19/P1.21/P1.18.
 * Key_Process (0x25700: debounce, release event, auto-repeat) is in key_process.c. */
#include "LPC17xx.h"
#include <stdint.h>

extern void OSIntEnter(void);
extern void OSIntExit(void);
extern void TIM_ClearIntPending(LPC_TIM_TypeDef *TIMx, uint32_t IntFlag);
extern void Key_Process(uint32_t back, uint32_t ok, uint32_t up, uint32_t down);

extern uint8_t g_keyPinsAlt;      /* 0x2007C06B: 0 = keys on P0, else on P1 */

/* 0x0004DE1C */
void Key_TimerIsr(void)
{
	OSIntEnter();
	TIM_ClearIntPending(LPC_TIM0, 0);             /* TIM_MR0_INT */
	if (g_keyPinsAlt == 0)
	{
		Key_Process(LPC_GPIO0->FIOPIN & (1 << 25), LPC_GPIO0->FIOPIN & (1 << 24),
		            LPC_GPIO0->FIOPIN & (1 << 26), LPC_GPIO0->FIOPIN & (1 << 23));
	}
	else
	{
		Key_Process(LPC_GPIO1->FIOPIN & (1 << 20), LPC_GPIO1->FIOPIN & (1 << 19),
		            LPC_GPIO1->FIOPIN & (1 << 21), LPC_GPIO1->FIOPIN & (1 << 18));
	}
	OSIntExit();
}
