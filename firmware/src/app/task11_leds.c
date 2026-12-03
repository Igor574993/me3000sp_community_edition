/* Task11: the three front-panel LEDs on P0.8, P0.22 and P0.9 (pins driven high = LED on, by the
 * FIOSET/FIOCLR use below). Woken by Task08 (g_semTask11, every 150 ticks), so mode 2 blinks with
 * a 300-tick period. LED 0/1 follow the inverter state, LED 2 is the fault LED. */
#include "LPC17xx.h"
#include <stdint.h>
#include "me3k_enums.h"
#include "me3k/system.h"

typedef struct OS_EVENT OS_EVENT;
extern OS_EVENT *OSSemCreate(uint16_t cnt);
extern void OSSemPend(OS_EVENT *pevent, uint32_t timeout, uint8_t *err);

typedef struct
{
	uint16_t state;            /* +0x00 inverter state 0..7 */
	uint16_t fault02;          /* +0x02 fault / alarm words: any bit -> fault LED on */
	uint16_t fault04;
	uint16_t fault06;
	uint16_t fault08;
	uint16_t fault0A;          /* +0x0A */
	uint8_t  unk0C[0x36];
	uint8_t  flags42;          /* +0x42 bits 1..3 = faults */
	uint8_t  unk43[3];
	uint16_t flags46;          /* +0x46 bits except 5 and 7 = faults */
} LedStatusView_t;             /* 0x100014D6 */

typedef struct
{
	uint8_t  unk00[0x2A];
	uint16_t fault2A;          /* +0x2A BMS fault word */
} LedBmsView_t;                /* 0x2007F49C g_bms */

typedef struct
{
	uint8_t  b0_0 : 5;
	uint8_t  b0_5 : 1;         /* +0 bit 5: clear -> fault LED on */
	uint8_t  b0_6 : 2;
} LedSysFlags_t;               /* 0x2007C148 g_sysFlags */

extern OS_EVENT        *g_semTask11;     /* 0x2007C034 */
extern uint16_t         g_taskAlive[];   /* 0x10001668: one counter per task */
extern LedStatusView_t  g_invStatus;   /* 0x100014D6 */
extern LedBmsView_t     g_bms;
extern LedSysFlags_t    g_sysFlags;
extern uint8_t          g_ledMode0;      /* 0x1000000F  P0.8  */
extern uint8_t          g_ledMode1;      /* 0x10000010  P0.22 */
extern uint8_t          g_ledMode2;      /* 0x10000011  P0.9  */

#define LED_OFF    1
#define LED_BLINK  2
#define LED_ON     3

/* 0x000384C4 */
void Task11_Indicators(void *pdata)
{
	uint8_t err;
	uint32_t timeout;

	pdata = pdata;
	g_semTask11 = OSSemCreate(0);
	timeout = 0;
	LPC_GPIO0->FIODIR |= 1 << 9;
	LPC_GPIO0->FIODIR |= 1 << 8;
	LPC_GPIO0->FIODIR |= 1 << 22;
	while (1)
	{
		OSSemPend(g_semTask11, timeout, &err);
		g_taskAlive[6]++;
		switch (g_invStatus.state)
		{
		case INVSTATE_STANDBY:
			g_ledMode0 = LED_BLINK;
			g_ledMode1 = LED_BLINK;
			g_ledMode2 = LED_OFF;
			/* blink in phase: if only LED 0 is lit, switch both off */
			if ((LPC_GPIO0->FIOPIN & (1 << 8)) && !(LPC_GPIO0->FIOPIN & (1 << 22)))
			{
				LPC_GPIO0->FIOCLR = 1 << 8;
				LPC_GPIO0->FIOCLR = 1 << 22;
			}
			break;
		case INVSTATE_CHECK_CHARGE:
			g_ledMode0 = LED_BLINK;
			g_ledMode1 = LED_OFF;
			g_ledMode2 = LED_OFF;
			break;
		case INVSTATE_CHARGE:
			g_ledMode0 = LED_ON;
			g_ledMode1 = LED_OFF;
			g_ledMode2 = LED_OFF;
			break;
		case INVSTATE_CHECK_DISCHARGE:
			g_ledMode0 = LED_OFF;
			g_ledMode1 = LED_BLINK;
			g_ledMode2 = LED_OFF;
			break;
		case INVSTATE_DISCHARGE:
			g_ledMode0 = LED_OFF;
			g_ledMode1 = LED_ON;
			g_ledMode2 = LED_OFF;
			break;
		case INVSTATE_EPS:
			g_ledMode0 = LED_ON;
			g_ledMode1 = LED_ON;
			g_ledMode2 = LED_OFF;
			break;
		case INVSTATE_FAULT:
		case INVSTATE_PERMANENT:
			g_ledMode0 = LED_OFF;
			g_ledMode1 = LED_OFF;
			g_ledMode2 = LED_ON;
			break;
		default:
			g_ledMode0 = LED_OFF;
			g_ledMode1 = LED_OFF;
			g_ledMode2 = LED_OFF;
			break;
		}
		if (g_invStatus.fault02 || g_invStatus.fault04 || g_invStatus.fault06 ||
		    g_invStatus.fault08 || g_invStatus.fault0A || (g_invStatus.flags42 & 0x0E) ||
		    (g_invStatus.flags46 & 0xFF5F) || g_bms.fault2A || !g_sysFlags.b0_5)
		{
			g_ledMode2 = LED_ON;
		}
		switch (g_ledMode0)
		{
		case LED_OFF:
			LPC_GPIO0->FIOCLR = 1 << 8;
			break;
		case LED_BLINK:
			if (LPC_GPIO0->FIOPIN & (1 << 8))
				LPC_GPIO0->FIOCLR = 1 << 8;
			else
				LPC_GPIO0->FIOSET = 1 << 8;
			break;
		case LED_ON:
			LPC_GPIO0->FIOSET = 1 << 8;
			break;
		default:
			break;
		}
		switch (g_ledMode1)
		{
		case LED_OFF:
			LPC_GPIO0->FIOCLR = 1 << 22;
			break;
		case LED_BLINK:
			if (LPC_GPIO0->FIOPIN & (1 << 22))
				LPC_GPIO0->FIOCLR = 1 << 22;
			else
				LPC_GPIO0->FIOSET = 1 << 22;
			break;
		case LED_ON:
			LPC_GPIO0->FIOSET = 1 << 22;
			break;
		default:
			break;
		}
		switch (g_ledMode2)
		{
		case LED_OFF:
			LPC_GPIO0->FIOCLR = 1 << 9;
			break;
		case LED_BLINK:
			if (LPC_GPIO0->FIOPIN & (1 << 9))
				LPC_GPIO0->FIOCLR = 1 << 9;
			else
				LPC_GPIO0->FIOSET = 1 << 9;
			break;
		case LED_ON:
			LPC_GPIO0->FIOSET = 1 << 9;
			break;
		default:
			break;
		}
	}
}
