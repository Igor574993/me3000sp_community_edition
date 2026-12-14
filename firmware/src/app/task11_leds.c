/* Task11: the three front-panel LEDs on P0.8, P0.22 and P0.9 (pins driven high = LED on, by the
 * FIOSET/FIOCLR use below). Woken by Task08 (g_semTask11, every 150 ticks), so mode 2 blinks with
 * a 300-tick period. LED 0/1 follow the inverter state, LED 2 is the fault LED. */
#include "LPC17xx.h"
#include <stdint.h>
#include "me3k_enums.h"
#include "me3k/ce.h"
#include "me3k/system.h"
#include "me3k/sys_flags.h"
#include "me3k/inv_status.h"
#include "me3k/bms.h"
#include "me3k/os.h"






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
		if (g_invStatus.fault1.w || g_invStatus.fault2 || g_invStatus.fault3 ||
		    g_invStatus.fault4 || g_invStatus.fault5 || (g_invStatus.alerts.byte & 0x0E) ||
		    (g_invStatus.armFaults.w & 0xFF5F) || g_bms.alarms.w || !g_sysFlags.b0.dspReady
		    /* CE_MODIFIED: also while the home screen names a protection of the battery: over voltage is
		     * not in g_bms.alarms for PYLON, and the light goes off together with the text */
		    || CE_BatMsg_Shown())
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
