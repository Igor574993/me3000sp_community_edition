/* What the inverter sends to the battery on CAN2: the periodic poll (g_bmsOps.poll, every Task09
 * pass for CAN battery types) and the CAN link test (g_bmsOps.poll2, battery type 6).
 * The two are far apart in the image (0x3D5E8 / 0x4B358), so they were in different files. */
#include <stdint.h>
#include "me3k_enums.h"
#include "me3k/battery.h"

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

typedef struct
{
	CanMsg_t txMsg;            /* +0x00 */
	uint8_t  testMode;         /* +0x14 */
} BmsOpsTx_t;

/* one CAN frame to send (12 bytes) */
typedef struct
{
	uint32_t id;
	uint8_t  data[8];
} BmsCanFrame_t;

/* per handler index: the frames polled each pass */
typedef struct
{
	const BmsCanFrame_t *frames;
	uint8_t  count;
	uint8_t  format;           /* 0 = 11-bit ID, 1 = 29-bit ID */
	uint16_t timeout;          /* OS ticks to wait after each frame */
} BmsCanPollCfg_t;

typedef struct { uint16_t batteryType; } BmsTypeView_t;

typedef struct LPC_CAN_TypeDef LPC_CAN_TypeDef;
#define LPC_CAN2 ((LPC_CAN_TypeDef *)0x40048000)

extern uint32_t CAN_SendMsg(LPC_CAN_TypeDef *CANx, CanMsg_t *msg);
extern void OSSemPend(OS_EVENT *pevent, uint32_t timeout, uint8_t *err);

extern BmsOpsTx_t            g_bmsOps;            /* 0x2007F588 */
extern BmsTypeView_t         g_bms;               /* 0x2007F49C */
extern uint8_t               g_canStarted;        /* 0x2007C163 */
extern const uint16_t        g_bmsCanRxIndex[7];  /* 0x63314 */
extern const BmsCanPollCfg_t g_bmsCanPollCfg[7];  /* 0x6336C */
extern const BmsCanFrame_t   g_canTestFrame[1];   /* 0x6333C */
extern OS_EVENT             *g_semUart2Rx;        /* 0x2007C03C */
extern uint8_t               g_bmsCommLost;       /* 0x2007C150 */

/* 0x0003D5E8 */
int BmsCan_Poll(void)
{
	uint8_t err;
	BmsCanPollCfg_t cfg;
	uint8_t i;

	if (g_canStarted == 0)
	{
		return 0;
	}
	if (g_bms.batteryType >= BATTYPE_COUNT)
	{
		return 0;
	}
	if (g_bmsCanRxIndex[g_bms.batteryType] == 0xFFFF)
	{
		return 0;
	}
	cfg = g_bmsCanPollCfg[g_bmsCanRxIndex[g_bms.batteryType]];
	g_bmsOps.txMsg.format = cfg.format;
	for (i = 0; i < cfg.count; i++)
	{
		g_bmsOps.txMsg.id = cfg.frames[i].id;
		g_bmsOps.txMsg.dataA[0] = cfg.frames[i].data[0];
		g_bmsOps.txMsg.dataA[1] = cfg.frames[i].data[1];
		g_bmsOps.txMsg.dataA[2] = cfg.frames[i].data[2];
		g_bmsOps.txMsg.dataA[3] = cfg.frames[i].data[3];
		g_bmsOps.txMsg.dataB[0] = cfg.frames[i].data[4];
		g_bmsOps.txMsg.dataB[1] = cfg.frames[i].data[5];
		g_bmsOps.txMsg.dataB[2] = cfg.frames[i].data[6];
		g_bmsOps.txMsg.dataB[3] = cfg.frames[i].data[7];
		CAN_SendMsg(LPC_CAN2, &g_bmsOps.txMsg);
		OSSemPend(g_semUart2Rx, cfg.timeout, &err);
		if ((err == OS_TIMEOUT) && (cfg.timeout > 30))            /* OS_TIMEOUT */
		{
			return 0;
		}
	}
#ifndef __CC_ARM
	/* Community Edition: for Pylontech also the "inverter identification" 0x307 that a Victron
	 * sends once a second (12 34 56 78 'V' 'I' 'C' 00). Newer Pylontech firmware sends its
	 * extended frames only after it: 0x35A (alarm bits), 0x372 (modules online / blocking /
	 * offline), 0x373 (lowest / highest cell voltage and temperature, what Pylontech Details shows),
	 * 0x374..0x377 (where they are), 0x379 (capacity). Seen on a US5000 stack (B69.26, 2025):
	 * without 0x307 only 0x351..0x35E arrive. A US2000B sends them anyway, with or without it.
	 * The values the inverter works with (0x351, 0x355, 0x356, 0x359, 0x35C) did not change.
	 * Details: docs/pylontech-can.md. */
	if (cfg.format == 0 && g_bms.batteryType == BATTYPE_PYLON)
	{
		static const uint8_t vic[8] = { 0x12, 0x34, 0x56, 0x78, 'V', 'I', 'C', 0x00 };

		g_bmsOps.txMsg.id = 0x307;
		for (i = 0; i < 4; i++)
		{
			g_bmsOps.txMsg.dataA[i] = vic[i];
			g_bmsOps.txMsg.dataB[i] = vic[i + 4];
		}
		CAN_SendMsg(LPC_CAN2, &g_bmsOps.txMsg);
		OSSemPend(g_semUart2Rx, cfg.timeout, &err);
	}
#endif
	return 1;
}

/* 0x0004B358: CAN link test: send g_canTestFrame (0x305, 00..07) with testMode set, so that
 * BmsCan_OnRx posts g_semUart2Rx when the same frame comes back; wait up to 120 ticks. */
int BmsCan_Poll2(void)
{
	uint8_t err;
	uint8_t i;

	g_bmsOps.txMsg.format = 0;
	g_bmsOps.testMode = 1;
	for (i = 0; i < 1; i++)
	{
		g_bmsOps.txMsg.id = g_canTestFrame[i].id;
		g_bmsOps.txMsg.dataA[0] = g_canTestFrame[i].data[0];
		g_bmsOps.txMsg.dataA[1] = g_canTestFrame[i].data[1];
		g_bmsOps.txMsg.dataA[2] = g_canTestFrame[i].data[2];
		g_bmsOps.txMsg.dataA[3] = g_canTestFrame[i].data[3];
		g_bmsOps.txMsg.dataB[0] = g_canTestFrame[i].data[4];
		g_bmsOps.txMsg.dataB[1] = g_canTestFrame[i].data[5];
		g_bmsOps.txMsg.dataB[2] = g_canTestFrame[i].data[6];
		g_bmsOps.txMsg.dataB[3] = g_canTestFrame[i].data[7];
		CAN_SendMsg(LPC_CAN2, &g_bmsOps.txMsg);
		OSSemPend(g_semUart2Rx, 120, &err);
		if (err == OS_TIMEOUT)                                     /* OS_TIMEOUT */
		{
			g_bmsOps.testMode = 0;
			return 0;
		}
		g_bmsCommLost = 0;
	}
	g_bmsOps.testMode = 0;
	return 1;
}
