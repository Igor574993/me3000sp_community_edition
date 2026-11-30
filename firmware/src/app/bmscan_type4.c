/* 0x52484 - BMS CAN receive, battery type 4 (Sofar / "General Lithium" CAN protocol, ids
 * 0x30F, 0x351, 0x355, 0x356, 0x359, 0x35A, 0x35E, 0x35F, 0x71C). At most 10 frames per
 * second (g_bmsCanFrameCnt, reset by Task09); above that the CAN2 receive interrupt is switched
 * off. */
#include <stdint.h>
#include "me3k_enums.h"

typedef struct
{
	uint32_t id;
	uint8_t  d0[4];          /* CAN bytes 0..3 */
	uint8_t  unk8;
	uint8_t  unk9;
	uint8_t  d4[4];          /* CAN bytes 4..7 */
	uint8_t  len;            /* DLC */
	uint8_t  unkF;
	uint32_t unk10;
} BmsCanMsg_t;

typedef struct
{
	uint16_t alarm[2];       /* +0x00 */
	uint16_t chgVoltage;     /* +0x04  0.1 V */
	uint16_t chgCurrent;     /* +0x06  0.1 A */
	uint16_t dischgCurrent;  /* +0x08  0.1 A */
	uint16_t dischgVoltage;  /* +0x0A  0.1 V */
	uint16_t soc;            /* +0x0C */
	uint16_t soh;            /* +0x0E */
	uint16_t voltage;        /* +0x10  0.01 V */
	int16_t  current;        /* +0x12  0.1 A */
	uint16_t temp;           /* +0x14  0.1 deg C, signed */
} PylonCan4_t;

typedef struct
{
	uint16_t batteryType;    /* +0x00 */
	uint16_t capacitySum;    /* +0x02  Ah */
	uint16_t unk04;
	uint16_t chgVoltLimit;   /* +0x06  0.1 V */
	uint16_t unk08;
	uint16_t chgVoltLimit2;  /* +0x0A  0.1 V */
	uint16_t dischgVoltLimit; /* +0x0C 0.1 V */
	uint8_t  unk0E[0x0C];
	uint16_t perm;           /* +0x1A  1 = charge allowed, 2 = discharge allowed, 4 = forced charge */
	uint16_t capacity;       /* +0x1C */
	uint8_t  unk1E[4];
	uint16_t x22;            /* +0x22 */
	uint8_t  unk24[6];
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
} BmsView4_t;

typedef struct
{
	uint8_t  unk00[0x36];
	int16_t  battTempC;      /* +0x36 */
	uint8_t  unk38[0x20];
	uint16_t battSoc;        /* +0x58 */
} StatusView4_t;

typedef struct LPC_CAN_TypeDef LPC_CAN_TypeDef;
#define LPC_CAN2 ((LPC_CAN_TypeDef *)0x40048000)
extern void CAN_IRQCmd(LPC_CAN_TypeDef *CANx, uint32_t arg, uint32_t NewState);

extern PylonCan4_t   g_pylonCan;
extern BmsView4_t    g_bms;
extern StatusView4_t g_invStatus;   /* 0x100014D6 */
extern uint8_t       g_bmsCanFrameCnt;      /* 0x2007C162 frames this second */
extern uint8_t       g_bmsType0Hold;   /* 0x2007C15E */
extern uint8_t       g_bmsCapChangePending, g_batTypeChangeReq, g_unk_10000401, g_unk_10000424;   /* 0x10000406 0x10000407 */
extern uint16_t      g_batTypeRequested;   /* 0x10000408 */
extern uint8_t       g_pylonNameSeen, g_batUpgradeAvail, g_bmsCommLost;
extern char          g_bmsMfrName[9];
extern void Bms_SetCurrentLimits(uint16_t chg, uint16_t dischg);

void BmsCan_RxType4(BmsCanMsg_t m)
{
	uint16_t v;
	uint8_t bad = 0;

	if (g_bmsCanFrameCnt > 10) {
		CAN_IRQCmd(LPC_CAN2, 0, 0);
		return;
	}
	g_bmsCanFrameCnt++;
	switch (m.id) {
	case 0x351:
		g_pylonCan.chgVoltage = m.d0[0] | (m.d0[1] << 8);
		if (g_pylonCan.chgVoltage < 300 || g_pylonCan.chgVoltage > 620) {
			bad = 1;
			break;
		}
		g_pylonCan.chgCurrent = m.d0[2] | (m.d0[3] << 8);
		g_pylonCan.dischgCurrent = m.d4[0] | (m.d4[1] << 8);
		if (m.len > 6) {
			g_pylonCan.dischgVoltage = m.d4[2] | (m.d4[3] << 8);
			if (g_pylonCan.dischgVoltage < 300 || g_pylonCan.dischgVoltage > 620) {
				bad = 1;
				break;
			}
		} else {
			g_pylonCan.dischgVoltage = 450;
		}
		if (g_pylonCan.chgVoltage < 460)
			g_pylonCan.chgVoltage = 460;
		else if (g_pylonCan.chgVoltage > 589)
			g_pylonCan.chgVoltage = 589;
		g_bms.chgVoltLimit = g_pylonCan.chgVoltage;
		if (g_pylonCan.dischgVoltage < 450)
			g_pylonCan.dischgVoltage = 450;
		else if (g_pylonCan.dischgVoltage > 520)
			g_pylonCan.dischgVoltage = 520;
		g_bms.dischgVoltLimit = g_pylonCan.dischgVoltage;
		v = g_pylonCan.chgVoltage + 10;
		if (v > 593)
			v = 593;
		else if (v < 470)
			v = 470;
		g_bms.chgVoltLimit2 = v;
		g_bmsCapChangePending = 1;
		Bms_SetCurrentLimits(g_pylonCan.chgCurrent * 10, g_pylonCan.dischgCurrent * 10);
		break;
	case 0x355:
		g_pylonCan.soc = m.d0[0] | (m.d0[1] << 8);
		g_invStatus.battSoc = g_pylonCan.soc;
		if (m.len > 2)
			g_bms.soh = m.d0[2] | (m.d0[3] << 8);
		break;
	case 0x356:
		g_pylonCan.voltage = m.d0[0] | (m.d0[1] << 8);
		g_bms.voltage = g_pylonCan.voltage / 10;
		g_pylonCan.current = (int16_t)(m.d0[2] | (m.d0[3] << 8));
		g_bms.current = g_pylonCan.current * 10;
		g_pylonCan.temp = m.d4[0] | (m.d4[1] << 8);
		g_invStatus.battTempC = (int16_t)g_pylonCan.temp / 10;
		g_bms.tempC = (int16_t)g_pylonCan.temp / 10;
		if (m.len > 6)
			g_bms.x22 = m.d4[2] | (m.d4[3] << 8);
		break;
	case 0x35A:
		g_bms.a0 = m.d0[2] | (m.d0[1] >> 6);
		g_bms.a1 = (m.d0[2] & 0x10) >> 4;
		g_bms.a2 = (m.d0[0] & 0x04) >> 2;
		g_bms.a3 = (m.d0[0] & 0x10) >> 4;
		g_bms.a4 = (m.d0[0] & 0x40) >> 6;
		g_bms.a5 = (m.d0[0] & 0x40) >> 6;
g_bms.a6 = m.d0[1] & 1;
		g_bms.a7 = m.d0[1] & 1;
		break;
	case 0x35F:
		v = m.d0[2] | (m.d0[3] << 8);
		g_bms.capacity = v;
		if (g_bmsCapChangePending == 0) {
			v = m.d4[0] | (m.d4[1] << 8);
			if (g_bms.capacitySum != v) {
				g_bms.capacitySum = v;
				g_bmsCapChangePending = 1;
			}
		}
		break;
	case 0x35E:
		if (m.d0[0] == 'P' && m.d0[1] == 'Y' && m.d0[2] == 'L' && m.d0[3] == 'O' && m.d4[0] == 'N') {
			g_batTypeChangeReq = 1;
			g_pylonNameSeen = 1;
			g_batTypeRequested = BATTYPE_PYLON;
			break;
		} else if (m.d0[0] == 'A' && m.d0[1] == 'M') {
			if (g_unk_10000424) {
				g_batTypeChangeReq = 1;
				g_batTypeRequested = BATTYPE_AMASS;
				g_unk_10000401 = 1;
				g_pylonNameSeen = 0;
				g_unk_10000424 = 0;
				break;
			}
		} else if (m.d0[0] == 'G' && m.d0[1] == 'T') {
			g_batTypeChangeReq = 1;
			g_batTypeRequested = BATTYPE_AMASS;
			g_batUpgradeAvail = 1;
			g_unk_10000401 = 1;
			g_pylonNameSeen = 0;
		}
		for (v = 0; v < 4; v++)
			g_bmsMfrName[v] = m.d0[v];
		for (v = 0; v < 4; v++)
			g_bmsMfrName[4 + v] = m.d4[v];
		break;
	case 0x30F:
		g_bms.perm = 0;
		if (m.d0[0] == 1) {
			g_bms.perm |= 4;
		} else if (m.d0[0] == 2) {
			g_bms.perm &= ~2;
			g_bms.perm &= ~1;
			g_bms.perm &= ~4;
		} else {
			g_bms.perm |= 2;
			g_bms.perm |= 1;
			g_bms.perm &= ~4;
		}
		g_bmsType0Hold = 10;
		break;
	case 0x359:
		if (m.d4[1] == 'P' && m.d4[2] == 'N') {
			g_batTypeChangeReq = 1;
			g_batTypeRequested = BATTYPE_PYLON;
			g_pylonNameSeen = 1;
		}
		g_unk_10000424 = 1;
		break;
	case 0x71C:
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
