/* 0x52994 - BMS CAN receive, battery type 5 (another 0x35x protocol: alarms 0x359, limits
 * 0x351 with the current direction from the 0x35C permission flags, SOC/SOH 0x355, voltage /
 * current 0x356, name 0x35E, temperature 0x370; 0x371/0x373/0x380/0x381/0x71C ignored). */
#include <stdint.h>
#include "me3k/battery.h"
#include "me3k/system.h"
#include "me3k/inv_status.h"
#include "me3k/bms.h"
#include "me3k/hw.h"
#include "LPC17xx.h"







void BmsCan_RxType5(BmsCanMsg_t m)
{
	int16_t s;
	uint16_t v;
	uint16_t w;
	uint8_t f;
	uint8_t upd;
	uint8_t bad;
	uint32_t id;

	bad = 0;
	v = 0;
	s = 0;
	id = 0;
	f = 0;
	upd = 0;
	id = m.id;
	if (g_bmsCanFrameCnt > BMS_CAN_MAX_FRAMES) {
		CAN_IRQCmd(LPC_CAN2, CANDRV_INT_RX, 0);
		return;
	}
	g_bmsCanFrameCnt++;
	switch (id) {
	case BMSCAN_359_STATUS:
		g_pylonCan.alarm.w[0] = m.d0[0] | (m.d0[1] << 8);
		g_pylonCan.alarm.w[1] = m.d0[2] | (m.d0[3] << 8);
		g_bms.modules = m.d4[0];
		g_bms.capacity = m.d4[1] | (m.d4[2] << 8);
		g_bms.alarms.a2 = (g_pylonCan.alarm.b[0] & 0x02) >> 1;
		g_bms.alarms.a3 = (g_pylonCan.alarm.b[0] & 0x04) >> 2;
		g_bms.alarms.a4 = (g_pylonCan.alarm.b[0] & 0x08) >> 3;
		g_bms.alarms.a5 = (g_pylonCan.alarm.b[0] & 0x10) >> 4;
		g_bms.alarms.a0 = (g_pylonCan.alarm.w[0] & 0x180) ? 1 : 0;
		g_bms.alarms.a1 = (g_pylonCan.alarm.w[0] & 0x180) ? 1 : 0;
		break;
	case BMSCAN_351_LIMITS:
		bad = 0;
		v = m.d0[0] | (m.d0[1] << 8);
		if (v < BMS_CHGV_MIN)
			v = BMS_CHGV_MIN;
		else if (v > BMS_CHGV_MAX)
			v = BMS_CHGV_MAX;
		g_bms.maxChargeV = v;
		if ((g_bms.perm.w & BMSPERM_CHG_OK) || (g_bms.perm.w & BMSPERM_FORCE_CHG))
			s = (int16_t)((m.d0[2] | (m.d0[3] << 8)) * 10);
		else
			s = 0;
		if (s < 0)
			g_pylonCan.chgCurrent = -s;
		else
			g_pylonCan.chgCurrent = s;
		if (g_bms.perm.w & BMSPERM_DIS_OK)
			s = (int16_t)((m.d4[0] | (m.d4[1] << 8)) * 10);
		else
			s = 0;
		if (s < 0)
			g_pylonCan.dischgCurrent = -s;
		else
			g_pylonCan.dischgCurrent = s;
		v = m.d4[2] | (m.d4[3] << 8);
		if (v < BMS_DISV_MIN)
			v = BMS_DISV_MIN;
		else if (v > BMS_DISV_MAX)
			v = BMS_DISV_MAX;
		g_bms.minDischargeV = v;
		w = g_bms.maxChargeV + BMS_OVP_MARGIN;
		if (w > BMS_OVP_MAX)
			w = BMS_OVP_MAX;
		else if (w < BMS_OVP_MIN)
			w = BMS_OVP_MIN;
		g_bms.overVProt = w;
		g_bmsCapChangePending = 1;
		Bms_SetCurrentLimits(g_pylonCan.chgCurrent * 10, g_pylonCan.dischgCurrent * 10);
		break;
	case BMSCAN_355_SOC:
		g_pylonCan.soc = m.d0[0] | (m.d0[1] << 8);
		g_pylonCan.soh = m.d0[2] | (m.d0[3] << 8);
		g_invStatus.soc = g_pylonCan.soc;
		g_bms.soh = g_pylonCan.soh;
		upd = 1;
		break;
	case BMSCAN_356_MEASURED:
		g_pylonCan.voltage = m.d0[0] | (m.d0[1] << 8);
		g_bms.voltage = g_pylonCan.voltage / 10;
		g_pylonCan.current = (int16_t)(m.d0[2] | (m.d0[3] << 8));
		g_bms.current = g_pylonCan.current * 10;
		upd = 1;
		break;
	case BMSCAN_35E_NAME:
		g_bmsMfrName[0] = m.d0[0];
		g_bmsMfrName[1] = m.d0[1];
		g_bmsMfrName[2] = m.d0[2];
		g_bmsMfrName[3] = m.d0[3];
		g_bmsMfrName[4] = m.unk8;        /* the same bytes as the original's m.d0[4] / m.d0[5], without indexing past the array */
		g_bmsMfrName[5] = m.unk9;
		break;
	case BMSCAN_35C_REQUESTS:
		g_bms.perm.w = 0;
		f = m.d0[0];
		if (f & PYL35C_CHG_EN)
			g_bms.perm.w |= BMSPERM_CHG_OK;
		else
			g_bms.perm.w &= ~BMSPERM_CHG_OK;
		if (f & PYL35C_DIS_EN)
			g_bms.perm.w |= BMSPERM_DIS_OK;
		else
			g_bms.perm.w &= ~BMSPERM_DIS_OK;
		if (f & PYL35C_FORCE_ANY)
			g_bms.perm.w |= BMSPERM_FORCE_CHG;
		else
			g_bms.perm.w &= ~BMSPERM_FORCE_CHG;
		g_bms.cycles = m.d0[1] | (m.d0[2] << 8);
		g_invStatus.battCycles = g_bms.cycles;
		upd = 1;
		break;
	case BMSCAN_370_TEMP:
		g_pylonCan.temp = m.d0[0] | (m.d0[1] << 8);
		g_invStatus.battTempC = (int16_t)g_pylonCan.temp / 10;
		g_bms.tempC = (int16_t)g_pylonCan.temp / 10;
		break;
	case 0x371:
		break;
	case 0x373:
		break;
	case 0x380:
		break;
	case 0x381:
		break;
	case BMSCAN_71C_LG:
		break;
	default:
		bad = 1;
		break;
	}
	if (upd == 1)
		upd = 0;
	if (bad == 0)
		g_bmsCommLost = 0;
}
