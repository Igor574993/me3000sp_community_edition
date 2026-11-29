/* External interrupt 2 (P2.12): wakes Task08. */
#include <stdint.h>

#define u8  uint8_t

typedef struct os_event OS_EVENT;
extern void OSIntEnter(void);
extern void OSIntExit(void);
extern u8 OSSemPost(OS_EVENT *pevent);
extern OS_EVENT *g_semTask08;

typedef struct { u8 line; u8 mode; u8 polarity; } ExtiCfg_t;
extern void EXTI_Init(void);
extern void EXTI_Config(ExtiCfg_t *cfg);
extern void EXTI_ClearEXTIFlag(int line);
extern uint8_t NVIC_SetPriorityEnable(int32_t irq, uint32_t prio);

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
