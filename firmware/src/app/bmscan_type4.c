/* 0x52484 - BMS CAN receive, battery type 4 (Sofar / "General Lithium" CAN protocol, ids
 * 0x30F, 0x351, 0x355, 0x356, 0x359, 0x35A, 0x35E, 0x35F, 0x71C). At most 10 frames per
 * second (g_bmsCanFrameCnt, reset by Task09); above that the CAN2 receive interrupt is switched
 * off. */
#include <stdint.h>
#include "me3k_enums.h"
#include "me3k/battery.h"
#include "me3k/system.h"
#include "me3k/inv_status.h"
#include "me3k/bms.h"
#include "me3k/hw.h"
#include "LPC17xx.h"







void BmsCan_RxType4(BmsCanMsg_t m)
{
	uint16_t v;
	uint8_t bad = 0;

	if (g_bmsCanFrameCnt > BMS_CAN_MAX_FRAMES) {
		CAN_IRQCmd(LPC_CAN2, CANDRV_INT_RX, 0);
		return;
	}
	g_bmsCanFrameCnt++;
	switch (m.id) {
	case BMSCAN_351_LIMITS:
		g_pylonCan.chgVoltage = m.d0[0] | (m.d0[1] << 8);
		if (g_pylonCan.chgVoltage < BMS_V_VALID_MIN || g_pylonCan.chgVoltage > BMS_V_VALID_MAX) {
			bad = 1;
			break;
		}
		g_pylonCan.chgCurrent = m.d0[2] | (m.d0[3] << 8);
		g_pylonCan.dischgCurrent = m.d4[0] | (m.d4[1] << 8);
		if (m.len > 6) {
			g_pylonCan.dischgVoltage = m.d4[2] | (m.d4[3] << 8);
			if (g_pylonCan.dischgVoltage < BMS_V_VALID_MIN || g_pylonCan.dischgVoltage > BMS_V_VALID_MAX) {
				bad = 1;
				break;
			}
		} else {
			g_pylonCan.dischgVoltage = BMS_DISV_MIN;
		}
		if (g_pylonCan.chgVoltage < BMS_CHGV_MIN)
			g_pylonCan.chgVoltage = BMS_CHGV_MIN;
		else if (g_pylonCan.chgVoltage > BMS_CHGV_MAX)
			g_pylonCan.chgVoltage = BMS_CHGV_MAX;
		g_bms.maxChargeV = g_pylonCan.chgVoltage;
		if (g_pylonCan.dischgVoltage < BMS_DISV_MIN)
			g_pylonCan.dischgVoltage = BMS_DISV_MIN;
		else if (g_pylonCan.dischgVoltage > BMS_DISV_MAX)
			g_pylonCan.dischgVoltage = BMS_DISV_MAX;
		g_bms.minDischargeV = g_pylonCan.dischgVoltage;
		v = g_pylonCan.chgVoltage + BMS_OVP_MARGIN;
		if (v > BMS_OVP_MAX)
			v = BMS_OVP_MAX;
		else if (v < BMS_OVP_MIN)
			v = BMS_OVP_MIN;
		g_bms.overVProt = v;
		g_bmsCapChangePending = 1;
		Bms_SetCurrentLimits(g_pylonCan.chgCurrent * 10, g_pylonCan.dischgCurrent * 10);
		break;
	case BMSCAN_355_SOC:
		g_pylonCan.soc = m.d0[0] | (m.d0[1] << 8);
		g_invStatus.soc = g_pylonCan.soc;
		if (m.len > 2)
			g_bms.soh = m.d0[2] | (m.d0[3] << 8);
		break;
	case BMSCAN_356_MEASURED:
		g_pylonCan.voltage = m.d0[0] | (m.d0[1] << 8);
		g_bms.voltage = g_pylonCan.voltage / 10;
		g_pylonCan.current = (int16_t)(m.d0[2] | (m.d0[3] << 8));
		g_bms.current = g_pylonCan.current * 10;
		g_pylonCan.temp = m.d4[0] | (m.d4[1] << 8);
		g_invStatus.battTempC = (int16_t)g_pylonCan.temp / 10;
		g_bms.tempC = (int16_t)g_pylonCan.temp / 10;
		if (m.len > 6)
			g_bms.cycles = m.d4[2] | (m.d4[3] << 8);
		break;
	case BMSCAN_35A_ALARMS:
		g_bms.alarms.a0 = m.d0[2] | (m.d0[1] >> 6);
		g_bms.alarms.a1 = (m.d0[2] & 0x10) >> 4;
		g_bms.alarms.a2 = (m.d0[0] & 0x04) >> 2;
		g_bms.alarms.a3 = (m.d0[0] & 0x10) >> 4;
		g_bms.alarms.a4 = (m.d0[0] & 0x40) >> 6;
		g_bms.alarms.a5 = (m.d0[0] & 0x40) >> 6;
g_bms.alarms.a6 = m.d0[1] & 1;
		g_bms.alarms.a7 = m.d0[1] & 1;
		break;
	case BMSCAN_35F_CAPACITY:
		v = m.d0[2] | (m.d0[3] << 8);
		g_bms.bmsCapacity = v;
		if (g_bmsCapChangePending == 0) {
			v = m.d4[0] | (m.d4[1] << 8);
			if (g_bms.capacity != v) {
				g_bms.capacity = v;
				g_bmsCapChangePending = 1;
			}
		}
		break;
	case BMSCAN_35E_NAME:
		if (m.d0[0] == 'P' && m.d0[1] == 'Y' && m.d0[2] == 'L' && m.d0[3] == 'O' && m.d4[0] == 'N') {
			g_batTypeChangeReq = 1;
			g_pylonNameSeen = 1;
			g_batTypeRequested = BATTYPE_PYLON;
			break;
		} else if (m.d0[0] == 'A' && m.d0[1] == 'M') {
			if (g_rx359SeenType4) {
				g_batTypeChangeReq = 1;
				g_batTypeRequested = BATTYPE_AMASS;
				g_batCanWakeAmass = 1;
				g_pylonNameSeen = 0;
				g_rx359SeenType4 = 0;
				break;
			}
		} else if (m.d0[0] == 'G' && m.d0[1] == 'T') {
			g_batTypeChangeReq = 1;
			g_batTypeRequested = BATTYPE_AMASS;
			g_batUpgradeAvail = 1;
			g_batCanWakeAmass = 1;
			g_pylonNameSeen = 0;
		}
		for (v = 0; v < 4; v++)
			g_bmsMfrName[v] = m.d0[v];
		for (v = 0; v < 4; v++)
			g_bmsMfrName[4 + v] = m.d4[v];
		break;
	case BMSCAN_30F_PERMISSIONS:
		g_bms.perm.w = 0;
		if (m.d0[0] == 1) {
			g_bms.perm.w |= BMSPERM_FORCE_CHG;
		} else if (m.d0[0] == 2) {
			g_bms.perm.w &= ~BMSPERM_DIS_OK;
			g_bms.perm.w &= ~BMSPERM_CHG_OK;
			g_bms.perm.w &= ~BMSPERM_FORCE_CHG;
		} else {
			g_bms.perm.w |= BMSPERM_DIS_OK;
			g_bms.perm.w |= BMSPERM_CHG_OK;
			g_bms.perm.w &= ~BMSPERM_FORCE_CHG;
		}
		g_bmsType0Hold = BMS_PERM_HOLD_MINUTES;
		break;
	case BMSCAN_359_STATUS:
		if (m.d4[1] == 'P' && m.d4[2] == 'N') {
			g_batTypeChangeReq = 1;
			g_batTypeRequested = BATTYPE_PYLON;
			g_pylonNameSeen = 1;
		}
		g_rx359SeenType4 = 1;
		break;
	case BMSCAN_71C_LG:
		g_batTypeChangeReq = 1;
		g_batTypeRequested = BATTYPE_LG;
		break;
	default:
		bad = 1;
		break;
	}
	if (!bad)
		g_bmsCommLost = 0;
}
