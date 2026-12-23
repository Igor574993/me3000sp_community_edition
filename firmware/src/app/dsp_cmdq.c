/* 0x36750 - run the queued DSP commands (g_dspCmdQueue: 20 entries {cmd, value}, count at
 * +0x50, oldest first): 0x1200 work mode, 0x1600 on/off, 0x1601 value * 10 / 3. Task08, once a
 * second; Modbus_WriteHoldingReg adds them (Task07, Task09, Task10). */
#include <stdint.h>
#include "me3k_enums.h"
#include "me3k/ce.h"
#include "me3k/dsplink.h"
#include "me3k/energy.h"
#include "me3k/os.h"

/* CE_MODIFIED: Sofar's took the newest command first (two work mode writes in a second left the
 * older one; 0x1601's power went out before 0x1600's mode) and without a lock against the tasks
 * that add commands (a command lost, or an old one run twice). Now the oldest, taken under the lock;
 * the command itself runs outside it. */
static int QueueTakeOldest(DspCmd_t *x)
{
	uint8_t i;
	int got = 0;

	OS_ENTER_CRITICAL();
	if (g_dspCmdQueue.count != 0) {
		*x = g_dspCmdQueue.e[0];
		g_dspCmdQueue.count--;
		for (i = 0; i < g_dspCmdQueue.count; i++)
			g_dspCmdQueue.e[i] = g_dspCmdQueue.e[i + 1];
		got = 1;
	}
	OS_EXIT_CRITICAL();
	return got;
}

void DspCmdQueue_Run(void)
{
	DspCmd_t e;
	uint8_t b[4];
	if (g_dspCmdQueue.count == 0)       /* CE_MODIFIED: no lock (SVC) every second for an empty queue */
		return;
	while (QueueTakeOldest(&e)) {
		switch (e.cmd) {
		case REG_WORK_MODE:
			/* CE_MODIFIED: first take over the Timing windows the client wrote; refused: nothing changes */
			if ((uint8_t)e.val == WORKMODE_TIMING && !CE_Timing_TakePending())
				break;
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
