/* 0x51260 - BMS CAN receive, battery type 3 (29-bit ids 0x0CF100C0, 0x181F17F3, 0x18F212F3,
 * 0x18F214F3; a J1939-style protocol): charge / discharge permission and current limits, SOC,
 * voltage, current, capacity, temperature and the alarm bits. Any known frame clears
 * g_bmsCommLost. */
#include <stdint.h>
#include "me3k_enums.h"
#include "me3k/battery.h"

/* Bms_SetCurrentLimits: apply BMS charge/discharge current requests (0.01 A units). Each call
 * moves the active limit at most 10 A (1000) towards the request, then caps it at the configured
 * maximum. BmsCan_RxType3 is in this file because its frame (push {r0-r3}; push {r4-r7,lr}) has
 * no alignment pad: armcc knew the callee. */

typedef struct
{
	uint32_t id;
	uint8_t  d0[4];          /* CAN bytes 0..3 */
	uint8_t  unk8;
	uint8_t  unk9;
	uint8_t  d4[4];          /* CAN bytes 4..7 */
	uint8_t  len;
	uint8_t  unkF;
	uint32_t unk10;
} BmsCanMsg_t;

typedef struct
{
	uint16_t batteryType;    /* +0x00 */
	uint16_t capacitySum;    /* +0x02  Ah */
	uint16_t unk04;
	uint16_t chgVoltLimit;   /* +0x06  0.1 V */
	uint16_t maxChgCurrent;  /* +0x08  configured maximum, 0.01 A */
	uint16_t chgVoltLimit2;  /* +0x0A  0.1 V */
	uint16_t unk0C;
	uint16_t maxDischgCurrent; /* +0x0E */
	uint8_t  unk10[0x0A];
	union {
		uint16_t w;
		struct { uint16_t chgOk : 1; uint16_t dischgOk : 1; uint16_t chgOk2 : 1; uint16_t f3 : 13; } f;
	} perm;                  /* +0x1A  1 = charge allowed, 2 = discharge allowed, 4 = forced charge */
	uint16_t capacity;       /* +0x1C */
	uint8_t  unk1E[0x0C];
	uint8_t  a0 : 1;         /* +0x2A  alarm bits */
	uint8_t  a1 : 1;
	uint8_t  a2 : 1;
	uint8_t  a3 : 1;
	uint8_t  a4 : 1;
	uint8_t  a5 : 1;
	uint8_t  a6 : 1;
	uint8_t  a7 : 1;
	uint8_t  b2b;
	int16_t  current;        /* +0x2C  0.01 A */
	uint16_t voltage;        /* +0x2E  0.1 V */
	uint16_t soh;            /* +0x30 */
	int16_t  tempC;          /* +0x32 */
} BmsView3_t;

typedef struct
{
	uint16_t state;          /* +0x00 */
	uint8_t  unk02[0x34];
	int16_t  battTempC;      /* +0x36 */
	uint8_t  unk38[0x20];
	uint16_t battSoc;        /* +0x58 */
} Status3View_t;

extern BmsView3_t    g_bms;
extern Status3View_t g_invStatus;   /* 0x100014D6 */
extern uint8_t       g_bmsCapChangePending;      /* 0x10000406 capacity change pending on the internal link */
extern uint8_t       g_bmsType3Mode;      /* 0x10000423 battery model code (0x18 = 56 Ah modules) */
extern uint8_t       g_bmsCommLost;

extern uint16_t g_bmsChgLimitActive;       /* 0x2007C1E8 */
extern uint16_t g_bmsDischgLimitActive;    /* 0x2007C1EA */

/* 0x000345E8 */
void Bms_SetCurrentLimits(uint16_t chg, uint16_t dischg)
{
	uint16_t v;

	v = g_bmsChgLimitActive;
	if (v != chg)
	{
		if (v > chg + 1000)
		{
			v = v - 1000;
		}
		else if (v + 1000 < chg)
		{
			v = v + 1000;
		}
		else
		{
			v = chg;
		}
		if (g_bms.maxChgCurrent < v)
		{
			g_bmsChgLimitActive = g_bms.maxChgCurrent;
		}
		else
		{
			g_bmsChgLimitActive = v;
		}
	}
	v = g_bmsDischgLimitActive;
	if (v != dischg)
	{
		if (v > dischg + 1000)
		{
			v = v - 1000;
		}
		else if (v + 1000 < dischg)
		{
			v = v + 1000;
		}
		else
		{
			v = dischg;
		}
		if (g_bms.maxDischgCurrent < v)
		{
			g_bmsDischgLimitActive = g_bms.maxDischgCurrent;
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
	case 0x0CF100C0:
		g_bms.perm.w = 0;
		if ((m.d0[0] & 0xC0) == 0x40)
			g_bms.perm.w |= 1;
		else if ((m.d0[0] & 0xC0) == 0x80)
			g_bms.perm.w |= 4;
		if ((m.d0[0] & 0x30) == 0x10)
			g_bms.perm.w |= 2;
		if (!g_bms.perm.f.chgOk && !(g_bms.perm.w & 4))
			chg = 0;
		else if (g_bms.voltage > 300) {
			v = m.d0[3] << 8 | m.d4[0];
			chg = 1000 * v / g_bms.voltage;
		} else
			chg = g_bmsChgLimitActive;
		if (!(g_bms.perm.w & 2))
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
			if (g_bms.capacitySum != v) {
				g_bms.capacitySum = v;
				g_bmsCapChangePending = 1;
			}
		}
		break;
	case 0x18F212F3:
		v = m.d0[0] * 4 / 10;
		if (g_bms.perm.f.chgOk && g_invStatus.state == INVSTATE_CHARGE && v >= 100)
			v = 99;
		g_invStatus.battSoc = v;
		v = m.d0[1] << 8 | m.d0[2];
		g_bms.voltage = v / 5;
		v = m.d0[3] << 8 | m.d4[0];
		g_bms.current = (int16_t)((v - 32000) * 10);
		v = m.d4[1] << 8 | m.d4[2];
		g_bms.capacity = v % 100 + v / 100 * 10000;
		if (g_bmsCapChangePending == 0) {
			g_bmsType3Mode = m.d4[3];
			if (g_bmsType3Mode == 3 || g_bmsType3Mode == 13) {
				if (g_bms.chgVoltLimit != 540) {
					g_bms.chgVoltLimit2 = 570;
					g_bms.chgVoltLimit = 540;
					g_bmsCapChangePending = 1;
				}
			} else if (g_bms.chgVoltLimit != 576) {
				g_bms.chgVoltLimit2 = 585;
				g_bms.chgVoltLimit = 576;
				g_bmsCapChangePending = 1;
			}
		}
		break;
	case 0x181F17F3:
		v = m.d4[0] - 40;
		g_bms.tempC = g_invStatus.battTempC = (int16_t)v;
		break;
	case 0x18F214F3:
g_bms.a0 = ((m.d0[2] & 0x20) >> 5) | ((m.d0[3] & 0x20) >> 5);
g_bms.a2 = (m.d4[0] & 0x20) >> 5;
		g_bms.a3 = (m.d4[2] & 0x20) >> 5;
		g_bms.a4 = (m.d0[0] & 0x20) >> 5;
		g_bms.a5 = (m.d0[0] & 0x20) >> 5;
		g_bms.a6 = (m.d4[1] & 0x20) >> 5;
		g_bms.a7 = (m.d4[1] & 0x20) >> 5;
		break;
	default:
		unknown = 1;
		break;
	}
	if (!unknown)
		g_bmsCommLost = 0;
}
