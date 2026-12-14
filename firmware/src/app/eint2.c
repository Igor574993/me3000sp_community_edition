/* External interrupt 2 (P2.12): wakes Task08. */
#include <stdint.h>
#include "me3k/system.h"
#include "me3k/os.h"
#include "me3k/hw.h"

/* 0x2217C */
void EINT2_IRQHandler(void)
{
	OSIntEnter();
	EXTI_ClearEXTIFlag(2);
	OSSemPost(g_semTask08);
	OSIntExit();
}

/* 0x2219C - EINT2, edge sensitive, rising edge, priority 15 */
void Eint2_Setup(void)
{
	ExtiCfg_t cfg;
	cfg.line = 2;
	cfg.mode = 1;
	cfg.polarity = 1;
	EXTI_Init();
	EXTI_Config(&cfg);
	NVIC_SetPriorityEnable(20, 15);
}
