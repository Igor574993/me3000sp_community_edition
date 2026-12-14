/* 0x36750 - run the queued DSP commands (g_dspCmdQueue: 20 entries {cmd, value}, count at
 * +0x50, taken from the top): 0x1200 work mode, 0x1600 on/off, 0x1601 value * 10 / 3. */
#include <stdint.h>
#include "me3k_enums.h"
#include "me3k/dsplink.h"
#include "me3k/energy.h"

#define QUEUE_POP(q, x) \
	do { \
		if ((q).count) \
			(q).count--; \
		(x) = (q).e[(q).count]; \
	} while (0)

void DspCmdQueue_Run(void)
{
	DspCmd_t e;
	uint8_t b[4];
	while (g_dspCmdQueue.count != 0) {
		QUEUE_POP(g_dspCmdQueue, e);
		switch (e.cmd) {
		case REG_WORK_MODE:
			WorkMode_Set(e.val);
			break;
		case REG_REACTIVE_MODE:
			*(uint32_t *)b = 0;
			b[1] = e.val ? 3 : 0;
			ILink_SetReactiveModeLocked(b);
			break;
		case REG_REACTIVE_POWER: {
			int16_t v = e.val;
			int x;
			*(uint32_t *)b = 0;
			x = v * 10 / 3;
			b[0] = x >> 8;
			b[1] = x;
			ILink_SetReactivePowerLocked(b);
		}
		default:
			break;
		}
	}
}
