/* 0x1CD84 - input state 0x55 / 0x66 in g_logicIfState: on the standard board P1.29, debounced
 * over 5 calls (high = 0x55, low = 0x66); on the alternative board (g_keyPinsAlt == 1) the ADC
 * channel 0 voltage has to be within 200..1000 mV for the countries 2, 27, 45, 49, 100..105,
 * else 0x66; other countries / boards always 0x55. */
#include <stdint.h>
#include "me3k/system.h"
#include "me3k/events.h"
#include "me3k/settings.h"
#include "me3k/ui.h"
#include "LPC17xx.h"


void Pin29State_Update(void)
{
	if (g_keyPinsAlt == 0) {
		if (LPC_GPIO1->FIOPIN & (1u << 29)) {
			g_pin29LowCnt++;
			g_pin29HighCnt = 0;
			if (g_pin29LowCnt >= 5) {
				g_pin29LowCnt = 0;
				g_logicIfState = LOGICIF_RUN;
			}
		} else {
			g_pin29LowCnt = 0;
			g_pin29HighCnt++;
			if (g_pin29HighCnt >= 5) {
				g_pin29HighCnt = 0;
				g_logicIfState = LOGICIF_STOP;
			}
		}
	} else if (g_keyPinsAlt == 1) {
		if (COUNTRY_IS_AS4777(g_countryCode)) {
			if (g_adcMv[0] < 200 || g_adcMv[0] > 1000)
				g_logicIfState = LOGICIF_STOP;
			else
				g_logicIfState = LOGICIF_RUN;
		} else {
			g_logicIfState = LOGICIF_RUN;
		}
	} else {
		g_logicIfState = LOGICIF_RUN;
	}
}
