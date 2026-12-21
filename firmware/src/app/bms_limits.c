/* 0x51260 - BMS CAN receive, battery type 3 (29-bit ids 0x0CF100C0, 0x181F17F3, 0x18F212F3,
 * 0x18F214F3; a J1939-style protocol): charge / discharge permission and current limits, SOC,
 * voltage, current, capacity, temperature and the alarm bits. Any known frame clears
 * g_bmsCommLost. */
#include <stdint.h>
#include "me3k_enums.h"
#include "me3k/battery.h"
#include "me3k/inv_status.h"
#include "me3k/bms.h"
#include "me3k/hw.h"

/* Bms_SetCurrentLimits: apply BMS charge/discharge current requests (0.01 A units). Each call
 * moves the active limit at most 10 A (1000) towards the request, then caps it at the configured
 * maximum. BmsCan_RxType3 is in this file because its frame (push {r0-r3}; push {r4-r7,lr}) has
 * no alignment pad: armcc knew the callee. */






/* 0x000345E8 */
void Bms_SetCurrentLimits(uint16_t chg, uint16_t dischg)
{
	uint16_t v;

	v = g_bmsChgLimitActive;
	if (v != chg)
	{
		if (v > chg + BMS_LIMIT_STEP)
		{
			v = v - BMS_LIMIT_STEP;
		}
		else if (v + BMS_LIMIT_STEP < chg)
		{
			v = v + BMS_LIMIT_STEP;
		}
		else
		{
			v = chg;
		}
		if (g_bms.maxChargeA < v)
		{
			g_bmsChgLimitActive = g_bms.maxChargeA;
		}
		else
		{
			g_bmsChgLimitActive = v;
		}
	}
	v = g_bmsDischgLimitActive;
	if (v != dischg)
	{
		if (v > dischg + BMS_LIMIT_STEP)
		{
			v = v - BMS_LIMIT_STEP;
		}
		else if (v + BMS_LIMIT_STEP < dischg)
		{
			v = v + BMS_LIMIT_STEP;
		}
		else
		{
			v = dischg;
		}
		if (g_bms.maxDischargeA < v)
		{
			g_bmsDischgLimitActive = g_bms.maxDischargeA;
		}
		else
		{
			g_bmsDischgLimitActive = v;
		}
	}
}

/* 0x51260 */
void BmsCan_RxType3(BmsCanMsg_t m)
{
	uint16_t v;
	uint16_t chg;
	uint16_t dis;
	uint8_t unknown = 0;

	switch (m.id) {
	case ALPHACAN_LIMITS:
		g_bms.perm.w = 0;
		if ((m.d0[0] & 0xC0) == 0x40)
			g_bms.perm.w |= BMSPERM_CHG_OK;
		else if ((m.d0[0] & 0xC0) == 0x80)
			g_bms.perm.w |= BMSPERM_FORCE_CHG;
		if ((m.d0[0] & 0x30) == 0x10)
			g_bms.perm.w |= BMSPERM_DIS_OK;
		if (!g_bms.perm.chgOk && !(g_bms.perm.w & BMSPERM_FORCE_CHG))
			chg = 0;
		else if (g_bms.voltage > 300) {
			v = m.d0[3] << 8 | m.d4[0];
			chg = 1000 * v / g_bms.voltage;
		} else
			chg = g_bmsChgLimitActive;
		if (!(g_bms.perm.w & BMSPERM_DIS_OK))
			dis = 0;
		else if (g_bms.voltage > 300) {
			v = m.d0[1] << 8 | m.d0[2];
			dis = 1000 * v / g_bms.voltage;
		} else
			dis = g_bmsDischgLimitActive;
		Bms_SetCurrentLimits(chg, dis);
		if (g_bmsCapChangePending == 0) {
			if (g_bmsType3Mode == 0x18)
				v = m.d4[2] * 56;
			else
				v = m.d4[2] * 112;
			if (g_bms.capacity != v) {
				g_bms.capacity = v;
				g_bmsCapChangePending = 1;
			}
		}
		break;
	case ALPHACAN_MEASURED:
		v = m.d0[0] * 4 / 10;
		if (g_bms.perm.chgOk && g_invStatus.state == INVSTATE_CHARGE && v >= 100)
			v = 99;
		g_invStatus.soc = v;
		v = m.d0[1] << 8 | m.d0[2];
		g_bms.voltage = v / 5;
		v = m.d0[3] << 8 | m.d4[0];
		g_bms.current = (int16_t)((v - 32000) * 10);
		v = m.d4[1] << 8 | m.d4[2];
		g_bms.bmsCapacity = v % 100 + v / 100 * 10000;
		if (g_bmsCapChangePending == 0) {
			g_bmsType3Mode = m.d4[3];
			if (g_bmsType3Mode == 3 || g_bmsType3Mode == 13) {
				if (g_bms.maxChargeV != 540) {
					g_bms.overVProt = 570;
					g_bms.maxChargeV = 540;
					g_bmsCapChangePending = 1;
				}
			} else if (g_bms.maxChargeV != 576) {
				g_bms.overVProt = 585;
				g_bms.maxChargeV = 576;
				g_bmsCapChangePending = 1;
			}
		}
		break;
	case ALPHACAN_TEMP:
		v = m.d4[0] - 40;
		g_bms.tempC = g_invStatus.battTempC = (int16_t)v;
		break;
	case ALPHACAN_ALARMS:
g_bms.alarms.a0 = ((m.d0[2] & 0x20) >> 5) | ((m.d0[3] & 0x20) >> 5);
g_bms.alarms.a2 = (m.d4[0] & 0x20) >> 5;
		g_bms.alarms.a3 = (m.d4[2] & 0x20) >> 5;
		g_bms.alarms.a4 = (m.d0[0] & 0x20) >> 5;
		g_bms.alarms.a5 = (m.d0[0] & 0x20) >> 5;
		g_bms.alarms.a6 = (m.d4[1] & 0x20) >> 5;
		g_bms.alarms.a7 = (m.d4[1] & 0x20) >> 5;
		break;
	default:
		unknown = 1;
		break;
	}
	if (!unknown)
		g_bmsCommLost = 0;
}
