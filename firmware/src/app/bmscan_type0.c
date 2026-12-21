/* 0x51570 - BMS CAN receive, battery type 0 (Pylontech-protocol CAN: 0x351, 0x355, 0x356, 0x359,
 * 0x35A, 0x35E, 0x35F, 0x30F, 0x71C). Every frame also goes to the battery upgrade and the Sofar
 * cluster receivers. Charge / discharge current limits are released only when the permission
 * word (0x30F) allows it and no protection flag is set. */
#include <stdint.h>
#include "me3k_enums.h"
#include "me3k/battery.h"
#include "me3k/energy.h"
#include "me3k/inv_status.h"
#include "me3k/bms.h"
#include "me3k/clock.h"
#include "me3k/hw.h"

/* NO BIN MATCH, SAME EFFECT (BmsCan_RxType0): 4 bytes shorter than the original; the bitfield stores of g_bms +0x2A/+0x2B use the bic-r1 shape in the original (address reloaded for each clear) */
void BmsCan_RxType0(BmsCanMsg_t m)
{
	uint16_t v;
	uint16_t now;
	uint16_t chg;
	uint16_t dis;
	uint16_t ver;
	int bad = 0;

	BatUpg_RxMsg(m);
	SofarCan_RxCluster(m);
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
		if (!(g_bms.perm.w & BMSPERM_CHG_OK) && !(g_bms.perm.w & BMSPERM_FORCE_CHG))
			chg = 0;
		else
			chg = g_pylonCan.chgCurrent * 10;
		if (!(g_bms.perm.w & BMSPERM_DIS_OK))
			dis = 0;
		else
			dis = g_pylonCan.dischgCurrent * 10;
		if (g_bms.alarms.noCap || g_bms.alarms.noVer || g_bms.alarms.newVer) {
			chg = 0;
			dis = 0;
		}
		Bms_SetCurrentLimits(chg, dis);
		break;
	case BMSCAN_355_SOC:
		g_pylonCan.soc = m.d0[0] | (m.d0[1] << 8);
		g_invStatus.soc = g_pylonCan.soc;
		if (m.len > 2)
			g_bms.soh = m.d0[2] | (m.d0[3] << 8);
		g_bms.x3e = m.d4[2] | (m.d4[3] << 8);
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
		g_bms.alarms.a0 = m.d0[1] >> 6;
		g_bms.alarms.a1 = m.d0[2] >> 4;
		g_bms.alarms.a2 = m.d0[0] >> 2;
		g_bms.alarms.a3 = m.d0[0] >> 4;
		g_bms.alarms.a4 = m.d0[0] >> 6;
		g_bms.alarms.a5 = m.d0[1] >> 2;
		g_bms.alarms.a6 = m.d0[1];
		g_bms.alarms.a7 = m.d0[1] >> 4;
		g_bms.alarms.b0 = m.d0[2];
		g_bms.alarms.b1 = m.d0[2] >> 6;
		g_bms.alarms.b2 = m.d0[3] >> 2;
		g_bms.alarms.b3 = m.d0[3] >> 4;
		g_bms.alarms.b4 = m.d0[3] >> 6;
		break;
	case BMSCAN_35F_CAPACITY:
		g_bms.x3c = m.d0[0] | (m.d0[1] << 8);
		v = m.d0[2] | (m.d0[3] << 8);
		g_bms.x3a = v;
		if (g_bmsCapChangePending == 0) {
			v = m.d4[0] | (m.d4[1] << 8);
			if (g_bms.capacity != v) {
				g_bms.capacity = v;
				g_bmsCapChangePending = 1;
			}
		}
		if (g_bms.x3a == 0xFFFF)
			g_bms.alarms.noCap = 1;
		else
			g_bms.alarms.noCap = 0;
		break;
	case BMSCAN_35E_NAME:
		if (m.d0[0] == 'P' && m.d0[1] == 'Y' && m.d0[2] == 'L' && m.d0[3] == 'O' && m.d4[0] == 'N') {
			g_batTypeChangeReq = 1;
			g_pylonNameSeen = 1;
			g_batTypeRequested = BATTYPE_PYLON;
			break;
		}
		if (m.d0[0] == 'G' && m.d0[1] == 'T') {
			g_batTypeChangeReq = 1;
			g_batTypeRequested = BATTYPE_AMASS;
			g_batUpgradeAvail = 1;
			g_pylonNameSeen = 0;
		} else if (m.d0[0] != 'A' && m.d0[1] != 'M') {
			g_batTypeChangeReq = 1;
			g_batTypeRequested = BATTYPE_GENERAL;
			g_batUpgradeAvail = 0;
			g_pylonNameSeen = 0;
			break;
		}
		for (v = 0; v < 4; v++)
			g_bmsMfrName[v] = m.d0[v];
		for (v = 0; v < 4; v++)
			g_bmsMfrName[4 + v] = m.d4[v];
		break;
	case BMSCAN_30F_PERMISSIONS:
		g_bms.perm.w = 0;
		if (m.d0[0] == 1) {
		} else if (m.d0[0] == 2) {
			g_bms.perm.w &= ~BMSPERM_DIS_OK;
			g_bms.perm.w &= ~BMSPERM_CHG_OK;
			g_bms.perm.w &= ~BMSPERM_FORCE_CHG;
		} else if (m.d0[0] == 3) {
			now = (g_clockBcd.hour << 8) | (g_clockBcd.min & 0xFF);   /* BCD hhmm */
			g_forceChargeStart = g_forceChargeTimeEe.start;
			g_forceChargeEnd = g_forceChargeTimeEe.end;
			if (((g_forceChargeEnd > g_forceChargeStart && now <= g_forceChargeEnd && now >= g_forceChargeStart) ||
			     (g_forceChargeEnd < g_forceChargeStart && (now <= g_forceChargeEnd || now >= g_forceChargeStart))) &&
			    g_forceChargeEn == SETTING_ON)
				g_bms.perm.w |= BMSPERM_FORCE_CHG;
			else
				g_bms.perm.w &= ~BMSPERM_FORCE_CHG;
		} else {
			g_bms.perm.w |= BMSPERM_DIS_OK;
			g_bms.perm.w |= BMSPERM_CHG_OK;
			g_bms.perm.w &= ~BMSPERM_FORCE_CHG;
		}
		v = m.d0[1];
		if (v & 1) {
			g_bms.perm.w |= BMSPERM_CHG_OK;
		} else {
			g_bms.perm.w &= ~BMSPERM_CHG_OK;
			g_bms.perm.w &= ~BMSPERM_FORCE_CHG;
		}
		if (v & 2)
			g_bms.perm.w |= BMSPERM_DIS_OK;
		else
			g_bms.perm.w &= ~BMSPERM_DIS_OK;
		g_bmsType0Hold = BMS_PERM_HOLD_MINUTES;
		break;
	case BMSCAN_359_STATUS:
		if (m.d4[1] == 'P' && m.d4[2] == 'N') {
			g_batTypeChangeReq = 1;
			g_batTypeRequested = BATTYPE_PYLON;
			break;
		}
		g_bms.b40 = m.d0[0];
		g_bms.b41 = m.d0[1];
		g_bms.b42 = m.d0[2];
		g_bms.b43 = m.d0[3];
		g_bms.modules = m.d4[0];
		if (g_bms.modules > SOFARCAN_MODULES_MAX)
			g_bms.modules = 1;
		g_bms.ver = m.d4[1] | (m.d4[2] << 8);
		g_bms.b37 = m.d4[3];
		ver = (k_bmsCompatVersion[0] - '0') * 10000 + (k_bmsCompatVersion[2] - '0') * 1000 +
		      (k_bmsCompatVersion[4] - '0') * 100 + (k_bmsCompatVersion[5] - '0') * 10 + (k_bmsCompatVersion[6] - '0');
		if (g_bms.ver == 0xFFFF) {
			g_bms.alarms.noVer = 1;
			g_bms.alarms.newVer = 0;
		} else if (g_bms.ver > ver) {
			g_bms.alarms.noVer = 0;
			g_bms.alarms.newVer = 1;
		} else {
			g_bms.alarms.noVer = 0;
			g_bms.alarms.newVer = 0;
		}
		break;
	case BMSCAN_71C_LG:
		g_batTypeChangeReq = 1;
		g_batTypeRequested = BATTYPE_LG;
		break;
	default:
		bad = 1;
		break;
	}
	if (!bad) {
		g_bmsCommLost = 0;
		g_bmsType0Answered = 1;
	}
}
