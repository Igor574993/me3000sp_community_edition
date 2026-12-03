/* 0x4FCD0 - poll P2.2: while its level keeps changing P3.26 stays a high output; when it has not
 * changed for 720 calls P3.26 is pulled low for 4 calls (a reset pulse to whatever drives P2.2). */
#include <stdint.h>
#include "me3k/system.h"

#define u8  uint8_t
#define u16 uint16_t

typedef struct {
	volatile uint32_t FIODIR;
	uint32_t RESERVED0[3];
	volatile uint32_t FIOMASK;
	volatile uint32_t FIOPIN;
	volatile uint32_t FIOSET;
	volatile uint32_t FIOCLR;
} GPIO_T;
#define GPIO2 ((GPIO_T *)0x2009C040)
#define GPIO3 ((GPIO_T *)0x2009C060)

extern struct {
	u8 b[4];
	struct { u8 f0 : 5; u8 pulse : 1; u8 level : 1; u8 last : 1; } b4;
	u8 b5[11];
	u16 cnt;    /* +0x10 */
} g_stateFlags;   /* 0x100014B0 */

void maybe_ExtWatchdog_Poll(void)
{
	if (GPIO2->FIOPIN & 4)
		g_stateFlags.b4.level = 1;
	else
		g_stateFlags.b4.level = 0;
	if (g_stateFlags.b4.pulse) {
		if (g_stateFlags.cnt == 0) {
			g_stateFlags.b4.pulse = 0;
			GPIO3->FIODIR |= 1 << 26;
			GPIO3->FIOSET |= 1 << 26;
		} else {
			g_stateFlags.cnt--;
		}
	} else if (g_stateFlags.b4.level ^ g_stateFlags.b4.last) {
		g_stateFlags.b4.last = 1 ^ g_stateFlags.b4.last;
		g_stateFlags.cnt = 0;
		GPIO3->FIODIR |= 1 << 26;
		GPIO3->FIOSET |= 1 << 26;
	} else if (g_stateFlags.cnt < 720) {
		g_stateFlags.cnt++;
	} else {
		g_stateFlags.cnt = 4;
		GPIO3->FIOCLR |= 1 << 26;
		g_stateFlags.b4.pulse = 1;
	}
}
