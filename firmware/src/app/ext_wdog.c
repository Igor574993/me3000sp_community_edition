/* 0x4FCD0 - watch a heartbeat input (what drives it is not known). Poll P2.2: while its level keeps changing P3.26 stays a high output; when it has not
 * changed for 720 calls P3.26 is pulled low for 4 calls (a reset pulse to whatever drives P2.2). */
#include <stdint.h>
#include "me3k/system.h"
#include "me3k/state_flags.h"
#include "LPC17xx.h"
#include "me3k/hw.h"


void ExtHeartbeat_Watch(void)
{
	if (LPC_GPIO2->FIOPIN & P2_HEARTBEAT)
		g_stateFlags.b4.level = 1;
	else
		g_stateFlags.b4.level = 0;
	if (g_stateFlags.b4.pulse) {
		if (g_stateFlags.cnt == 0) {
			g_stateFlags.b4.pulse = 0;
			LPC_GPIO3->FIODIR |= P3_EXT_WDOG;
			LPC_GPIO3->FIOSET |= P3_EXT_WDOG;
		} else {
			g_stateFlags.cnt--;
		}
	} else if (g_stateFlags.b4.level ^ g_stateFlags.b4.last) {
		g_stateFlags.b4.last = 1 ^ g_stateFlags.b4.last;
		g_stateFlags.cnt = 0;
		LPC_GPIO3->FIODIR |= P3_EXT_WDOG;
		LPC_GPIO3->FIOSET |= P3_EXT_WDOG;
	} else if (g_stateFlags.cnt < 720) {
		g_stateFlags.cnt++;
	} else {
		g_stateFlags.cnt = 4;
		LPC_GPIO3->FIOCLR |= P3_EXT_WDOG;
		g_stateFlags.b4.pulse = 1;
	}
}
