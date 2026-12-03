/* External interrupt 2 (P2.12): wakes Task08. */
#include <stdint.h>
#include "me3k/system.h"
#include "me3k/os.h"

#define u8  uint8_t


typedef struct { u8 line; u8 mode; u8 polarity; } ExtiCfg_t;
extern void EXTI_Init(void);
extern void EXTI_Config(ExtiCfg_t *cfg);
extern void EXTI_ClearEXTIFlag(int line);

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
