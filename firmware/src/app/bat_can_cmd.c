/* 0x1A5A0 - battery CAN command burst (GTX5000S updater): sends the frame
 * id { a, i, b, 0xFF, FF FF FF FF } for i = 0..16 on CAN2, waiting up to 10 ticks for the answer
 * (g_semUart2Rx is posted by the CAN receive handler); for id 0x705 the first frame is repeated
 * twice more with 250-tick waits while no answer comes. */
#include <stdint.h>
#include "me3k_enums.h"
#include "me3k/battery.h"

#define u8  uint8_t
#define u32 uint32_t

typedef struct OS_EVENT OS_EVENT;

typedef struct
{
	uint32_t id;
	uint8_t  dataA[4];
	uint8_t  unk8[2];
	uint8_t  dataB[4];
	uint8_t  len;
	uint8_t  format;
	uint8_t  type;
} CanMsg_t;

typedef struct LPC_CAN_TypeDef LPC_CAN_TypeDef;
#define LPC_CAN2 ((LPC_CAN_TypeDef *)0x40048000)

extern uint32_t CAN_SendMsg(LPC_CAN_TypeDef *CANx, CanMsg_t *msg);
extern void OSSemPend(OS_EVENT *pevent, uint16_t timeout, uint8_t *err);
extern OS_EVENT *g_semUart2Rx;

void likely_BatCan_SendBurst(u8 a, u8 b, u32 id)
{
	u8 err;
	CanMsg_t msg;
	u8 i;

	msg.format = 0;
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
		if (err == OS_TIMEOUT && i == 0 && id == 0x705) {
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
void likely_BatCan_Send606(u8 a)
{
	u8 err;
	CanMsg_t msg;

	msg.format = 0;
	msg.type = 0;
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

#define u16 uint16_t
extern u8 g_unk_1000042a, g_unk_10000400, g_unk_10000401, g_unk_2007c151;
extern u16 g_batCanPollCnt, g_batCanPollIdx;   /* 0x10000426 0x10000428 */
extern u8 g_batCanModule, g_batCanSubIdx, g_batCanPollGroup, g_unk_1000042c;   /* 0x1000042B 0x10000414 0x10000418 */
extern u16 g_batCanReqId, g_unk_1000041a, g_unk_1000041c;   /* 0x10000416 */
extern struct { u8 b[0x36]; u8 modules; } g_bms;
extern struct { u8 b[0x84A]; u8 verCheck; } g_batUpgState;   /* 0x10005474 */
extern void OSTimeDly(u16 ticks);

/* 0x24944 - BMS CAN polling, every second call: request block pos of the modules (0x605 per
 * module, then 0x705 in groups of 5), next block when the answer came (or was 0xFFFF / 0x7FFF);
 * a pending wake-up (flags) first sends 0x606 to modules 1..3 three times */
void likely_BatCan_PollStep(void)
{
	u8 j = 0;
	u8 i = 0;
	u8 k = 0;

	if ((g_unk_1000042a || g_unk_10000400 || g_unk_10000401) && g_unk_2007c151 == 1) {
		for (i = 0; i < 3; i++)
			for (j = 1; j <= 3; j++) {
				likely_BatCan_Send606(j);
				OSTimeDly(5);
			}
		if (g_unk_1000042a)
			g_unk_1000042a = 0;
		if (g_unk_10000400)
			g_unk_10000400 = 0;
		if (g_unk_10000401)
			g_unk_10000401 = 0;
		g_unk_2007c151 = 0;
		return;
	} else {
		g_batCanPollCnt++;
		if (g_batCanPollCnt % 2 == 0) {
			if (g_bms.modules > 8)
				g_bms.modules = 8;
			if (g_bms.modules == 0) {
				g_bms.modules = 1;
				return;
			}
			if (g_bms.modules > g_batCanPollIdx || g_batUpgState.verCheck == 1) {
				g_batCanModule = g_batCanPollIdx;
				g_batCanSubIdx = 0;
				g_batCanReqId = 0x605;
			} else if (g_bms.modules * 5 + g_bms.modules > g_batCanPollIdx) {
				if (g_bms.modules > g_batCanPollGroup) {
					g_batCanReqId = 0x705;
					if ((g_batCanPollGroup + 1) * 5 + g_bms.modules > g_batCanPollIdx) {
						g_batCanModule = g_batCanPollGroup;
						g_batCanSubIdx = (u8)g_batCanPollIdx - (g_batCanPollGroup * 5 + g_bms.modules);
					}
				} else {
					g_batCanPollCnt = g_batCanPollIdx = g_batCanPollGroup = 0;
					return;
				}
			} else {
				g_batCanPollCnt = g_batCanPollIdx = g_batCanPollGroup = 0;
				return;
			}
			likely_BatCan_SendBurst(g_batCanModule, g_batCanSubIdx, g_batCanReqId);
			if (g_unk_1000041a == 0xFFFF || g_unk_1000041c == 0x7FFF) {
				g_batCanPollIdx++;
				if (g_batCanSubIdx == 4)
					g_batCanPollGroup++;
				g_unk_1000041c = g_unk_1000041a = 0;
			} else {
				g_unk_1000042c++;
				if (g_unk_1000042c >= 3)
					g_batCanPollIdx = g_unk_1000042c = 0;
			}
		}
	}
}
