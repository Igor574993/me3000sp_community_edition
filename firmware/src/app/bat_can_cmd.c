/* 0x1A5A0 - battery CAN command burst (GTX5000S updater): sends the frame
 * id { a, i, b, 0xFF, FF FF FF FF } for i = 0..16 on CAN2, waiting up to 10 ticks for the answer
 * (g_semUart2Rx is posted by the CAN receive handler); for id 0x705 the first frame is repeated
 * twice more with 250-tick waits while no answer comes. */
#include <stdint.h>
#include "me3k_enums.h"
#include "me3k/battery.h"
#include "me3k/bms.h"
#include "me3k/os.h"
#include "me3k/hw.h"
#include "LPC17xx.h"


void BatCan_SendBurst(uint8_t a, uint8_t b, uint32_t id)
{
	uint8_t err;
	CanMsg_t msg;
	uint8_t i;

	msg.format = CANMSG_STD_ID;
	msg.id = id;
	msg.len = 8;
	msg.dataA[0] = a;
	msg.dataA[1] = 0;
	msg.dataA[2] = b;
	msg.dataA[3] = 0xFF;
	msg.dataB[0] = 0xFF;
	msg.dataB[1] = 0xFF;
	msg.dataB[2] = 0xFF;
	msg.dataB[3] = 0xFF;
	for (i = 0; i < 17; i++) {
		msg.dataA[1] = i;
		CAN_SendMsg(LPC_CAN2, &msg);
		OSSemPend(g_semUart2Rx, 10, &err);
		if (err == OS_TIMEOUT && i == 0 && id == SOFARCAN_REQ_SUBREC) {
			CAN_SendMsg(LPC_CAN2, &msg);
			OSSemPend(g_semUart2Rx, 250, &err);
			if (err == OS_TIMEOUT) {
				CAN_SendMsg(LPC_CAN2, &msg);
				OSSemPend(g_semUart2Rx, 250, &err);
			}
		}
	}
}

/* 0x3D1F4 - one CAN2 frame 0x606 { a, FF FF FF, FF FF FF FF }, then wait up to 10 ticks */
void BatCan_Send606(uint8_t a)
{
	uint8_t err;
	CanMsg_t msg;

	msg.format = CANMSG_STD_ID;
	msg.type = CANMSG_DATA;
	msg.id = 0x606;
	msg.len = 8;
	msg.dataA[0] = a;
	msg.dataA[1] = 0xFF;
	msg.dataA[2] = 0xFF;
	msg.dataA[3] = 0xFF;
	msg.dataB[0] = 0xFF;
	msg.dataB[1] = 0xFF;
	msg.dataB[2] = 0xFF;
	msg.dataB[3] = 0xFF;
	CAN_SendMsg(LPC_CAN2, &msg);
	OSSemPend(g_semUart2Rx, 10, &err);
}

/* 0x24944 - BMS CAN polling, every second call: request block pos of the modules (0x605 per
 * module, then 0x705 in groups of 5), next block when the answer came (or was 0xFFFF / 0x7FFF);
 * a pending wake-up (flags) first sends 0x606 to modules 1..3 three times */
void BatCan_PollStep(void)
{
	uint8_t j = 0;
	uint8_t i = 0;
	uint8_t k = 0;

	if ((g_batCanWakeOther2 || g_batCanWakeOther1 || g_batCanWakeAmass) && g_bmsType0Answered == 1) {
		for (i = 0; i < 3; i++)
			for (j = 1; j <= 3; j++) {
				BatCan_Send606(j);
				OSTimeDly(5);
			}
		if (g_batCanWakeOther2)
			g_batCanWakeOther2 = 0;
		if (g_batCanWakeOther1)
			g_batCanWakeOther1 = 0;
		if (g_batCanWakeAmass)
			g_batCanWakeAmass = 0;
		g_bmsType0Answered = 0;
		return;
	} else {
		g_batCanPollCnt++;
		if (g_batCanPollCnt % 2 == 0) {
			if (g_bms.modules > SOFARCAN_MODULES_MAX)
				g_bms.modules = SOFARCAN_MODULES_MAX;
			if (g_bms.modules == 0) {
				g_bms.modules = 1;
				return;
			}
			if (g_bms.modules > g_batCanPollIdx || g_batUpgState.verCheck == 1) {
				g_batCanModule = g_batCanPollIdx;
				g_batCanSubIdx = 0;
				g_batCanReqId = SOFARCAN_REQ_MODULE;
			} else if (g_bms.modules * SOFARCAN_SUBRECS + g_bms.modules > g_batCanPollIdx) {
				if (g_bms.modules > g_batCanPollGroup) {
					g_batCanReqId = SOFARCAN_REQ_SUBREC;
					if ((g_batCanPollGroup + 1) * SOFARCAN_SUBRECS + g_bms.modules > g_batCanPollIdx) {
						g_batCanModule = g_batCanPollGroup;
						g_batCanSubIdx = (uint8_t)g_batCanPollIdx - (g_batCanPollGroup * SOFARCAN_SUBRECS + g_bms.modules);
					}
				} else {
					g_batCanPollCnt = g_batCanPollIdx = g_batCanPollGroup = 0;
					return;
				}
			} else {
				g_batCanPollCnt = g_batCanPollIdx = g_batCanPollGroup = 0;
				return;
			}
			BatCan_SendBurst(g_batCanModule, g_batCanSubIdx, g_batCanReqId);
			if (g_batCanRx605Mask == SOFARCAN_MODULE_ALL || g_batCanRx705Mask == SOFARCAN_SUBREC_ALL) {
				g_batCanPollIdx++;
				if (g_batCanSubIdx == SOFARCAN_SUBRECS - 1)
					g_batCanPollGroup++;
				g_batCanRx705Mask = g_batCanRx605Mask = 0;
			} else {
				g_batCanRetries++;
				if (g_batCanRetries >= 3)
					g_batCanPollIdx = g_batCanRetries = 0;
			}
		}
	}
}
