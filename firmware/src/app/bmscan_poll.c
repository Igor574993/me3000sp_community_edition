/* What the inverter sends to the battery on CAN2: the periodic poll (g_bmsOps.poll, every Task09
 * pass for CAN battery types) and the CAN link test (g_bmsOps.poll2, battery type 6).
 * The two are far apart in the image (0x3D5E8 / 0x4B358), so they were in different files. */
#include <stdint.h>
#include "me3k_enums.h"
#include "me3k/battery.h"
#include "me3k/bms.h"
#include "me3k/os.h"
#include "me3k/hw.h"
#include "me3k/ce.h"
#include "LPC17xx.h"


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
	if (g_bms.type >= BATTYPE_COUNT)
	{
		return 0;
	}
	if (g_bmsCanRxIndex[g_bms.type] == 0xFFFF)
	{
		return 0;
	}
	cfg = g_bmsCanPollCfg[g_bmsCanRxIndex[g_bms.type]];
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
		/* CE_MODIFIED: with Community Extras -> CAN 0x305 Values on, 0x305 carries the battery's
		 * voltage, current, temperature and SOC in the layout of SMA's Sunny Island (original: 8 zero
		 * bytes always; gcc/port/ce_menu.c, CE_Can305_Fill). A Pylontech that talks for 20 s without
		 * cell data gets 5 zero frames once, so that it sends its extended frames again */
		if (cfg.frames[i].id == BMSCAN_305_KEEPALIVE && cfg.format == CANMSG_STD_ID)
			CE_Can305_Fill(g_bmsOps.txMsg.dataA, g_bmsOps.txMsg.dataB);
		CAN_SendMsg(LPC_CAN2, &g_bmsOps.txMsg);
		OSSemPend(g_semUart2Rx, cfg.timeout, &err);
		if ((err == OS_TIMEOUT) && (cfg.timeout > 30))            /* OS_TIMEOUT */
		{
			return 0;
		}
	}
	/* CE_MODIFIED: for Pylontech also the "inverter identification" 0x307 that a Victron
	 * sends once a second (12 34 56 78 'V' 'I' 'C' 00). Newer Pylontech firmware sends its
	 * extended frames only after it: 0x35A (alarm bits), 0x372 (modules online / blocking /
	 * offline), 0x373 (lowest / highest cell voltage and temperature, what Stack Details shows),
	 * 0x374..0x377 (where they are), 0x379 (capacity). Seen on a US5000 stack (B69.26, 2025):
	 * without 0x307 only 0x351..0x35E arrive. A US2000B sends them anyway, with or without it.
	 * The values the inverter works with (0x351, 0x355, 0x356, 0x359, 0x35C) did not change.
	 * Details: docs/pylontech-can.md. */
	if (cfg.format == CANMSG_STD_ID && g_bms.type == BATTYPE_PYLON)
	{
		static const uint8_t vic[8] = { 0x12, 0x34, 0x56, 0x78, 'V', 'I', 'C', 0x00 };

		g_bmsOps.txMsg.id = BMSCAN_307_INVERTER_ID;
		for (i = 0; i < 4; i++)
		{
			g_bmsOps.txMsg.dataA[i] = vic[i];
			g_bmsOps.txMsg.dataB[i] = vic[i + 4];
		}
		CAN_SendMsg(LPC_CAN2, &g_bmsOps.txMsg);
		OSSemPend(g_semUart2Rx, cfg.timeout, &err);
		/* CE_MODIFIED: while Per-Module Details is on the screen, or when a Modbus client
		 * asked (register 0x1300), a 29-bit request for the details of every module (0x4000000)
		 * or their barcodes (0x5000000), see gcc/port/ce_menu.c, CE_Mod_Request; otherwise nothing */
		g_bmsOps.txMsg.id = CE_Mod_Request();
		if (g_bmsOps.txMsg.id)
		{
			g_bmsOps.txMsg.format = CANMSG_EXT_ID;
			for (i = 0; i < 4; i++)
			{
				g_bmsOps.txMsg.dataA[i] = 0;
				g_bmsOps.txMsg.dataB[i] = 0;
			}
			CAN_SendMsg(LPC_CAN2, &g_bmsOps.txMsg);
			OSSemPend(g_semUart2Rx, cfg.timeout, &err);
			g_bmsOps.txMsg.format = CANMSG_STD_ID;
		}
	}
	return 1;
}

/* 0x0004B358: CAN link test: send g_canTestFrame (0x305, 00..07) with testMode set, so that
 * BmsCan_OnRx posts g_semUart2Rx when the same frame comes back; wait up to 120 ticks. */
int BmsCan_Poll2(void)
{
	uint8_t err;
	uint8_t i;

	g_bmsOps.txMsg.format = CANMSG_STD_ID;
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
