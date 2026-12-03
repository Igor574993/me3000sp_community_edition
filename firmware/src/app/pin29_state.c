/* 0x1CD84 - input state 0x55 / 0x66 in g_logicIfState: on the standard board P1.29, debounced
 * over 5 calls (high = 0x55, low = 0x66); on the alternative board (g_keyPinsAlt == 1) the ADC
 * channel 0 voltage has to be within 200..1000 mV for the countries 2, 27, 45, 49, 100..105,
 * else 0x66; other countries / boards always 0x55. */
#include <stdint.h>
#include "me3k/system.h"

#define u8  uint8_t
#define u32 uint32_t

typedef struct {
	volatile u32 r[0x34 / 4];
	volatile u32 FIO1PIN;                /* +0x34 */
} GpioAll_T;
#define GPIO ((GpioAll_T *)0x2009C000)

extern u8 g_keyPinsAlt;
extern u8 g_countryCode;
extern u32 g_adcMv[5];
extern u8 g_pin29HighCnt;        /* 0x2007C1B6 low count */
extern u8 g_pin29LowCnt;        /* 0x2007C1B7 high count */
extern u8 g_logicIfState;        /* 0x2007C067 0x55 / 0x66 */

void Pin29State_Update(void)
{
	if (g_keyPinsAlt == 0) {
		if (GPIO->FIO1PIN & (1u << 29)) {
			g_pin29LowCnt++;
			g_pin29HighCnt = 0;
			if (g_pin29LowCnt >= 5) {
				g_pin29LowCnt = 0;
				g_logicIfState = 0x55;
			}
		} else {
			g_pin29LowCnt = 0;
			g_pin29HighCnt++;
			if (g_pin29HighCnt >= 5) {
				g_pin29HighCnt = 0;
				g_logicIfState = 0x66;
			}
		}
	} else if (g_keyPinsAlt == 1) {
		if (g_countryCode == 2 || g_countryCode == 27 || g_countryCode == 45 || g_countryCode == 49
		    || g_countryCode == 100 || g_countryCode == 101 || g_countryCode == 102
		    || g_countryCode == 103 || g_countryCode == 104 || g_countryCode == 105) {
			if (g_adcMv[0] < 200 || g_adcMv[0] > 1000)
				g_logicIfState = 0x66;
			else
				g_logicIfState = 0x55;
		} else {
			g_logicIfState = 0x55;
		}
	} else {
		g_logicIfState = 0x55;
	}
}
