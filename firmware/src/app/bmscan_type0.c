/* 0x51570 - BMS CAN receive, battery type 0 (Pylontech-protocol CAN: 0x351, 0x355, 0x356, 0x359,
 * 0x35A, 0x35E, 0x35F, 0x30F, 0x71C). Every frame also goes to the battery upgrade and the Sofar
 * cluster receivers. Charge / discharge current limits are released only when the permission
 * word (0x30F) allows it and no protection flag is set. */
#include <stdint.h>
#include "me3k_enums.h"

#define u8  uint8_t
#define u16 uint16_t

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
} PylonCan0_t;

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
	uint8_t  b0 : 1;         /* +0x2B  protection bits */
	uint8_t  b1 : 1;
	uint8_t  b2 : 1;
	uint8_t  b3 : 1;
	uint8_t  b4 : 1;
	uint8_t  noCap : 1;      /* bit 5: 0x35F capacity word = 0xFFFF */
	uint8_t  noVer : 1;      /* bit 6: 0x359 version word = 0xFFFF */
	uint8_t  newVer : 1;     /* bit 7: BMS reports a newer version than k_bmsCompatVersion */
	int16_t  current;        /* +0x2C  0.01 A */
	uint16_t voltage;        /* +0x2E  0.1 V */
	uint16_t soh;            /* +0x30 */
	int16_t  tempC;          /* +0x32 */
	uint8_t  unk34[2];
	uint8_t  x36;            /* +0x36  0x359 byte 4 (1..8) */
	uint8_t  x37;            /* +0x37  0x359 byte 7 */
	uint16_t ver;            /* +0x38  0x359 bytes 5..6 */
	uint16_t x3a;            /* +0x3A  0x35F bytes 2..3 */
	uint16_t x3c;            /* +0x3C  0x35F bytes 0..1 */
	uint16_t x3e;            /* +0x3E  0x355 bytes 6..7 */
	uint8_t  x40[4];         /* +0x40  0x359 bytes 0..3 */
} BmsView0_t;

typedef struct
{
	uint8_t  unk00[0x36];
	int16_t  battTempC;      /* +0x36 */
	uint8_t  unk38[0x20];
	uint16_t battSoc;        /* +0x58 */
} StatusView0_t;

extern PylonCan0_t   g_pylonCan;
extern BmsView0_t    g_bms;
extern StatusView0_t g_invStatus;   /* 0x100014D6 */
extern uint8_t       g_bmsType0Hold, g_unk_2007c151;   /* 0x2007C15E */
extern uint8_t       g_bmsCapChangePending, g_batTypeChangeReq;   /* 0x10000406 0x10000407 */
extern uint16_t      g_batTypeRequested;   /* 0x10000408 */
extern uint8_t       g_pylonNameSeen, g_batUpgradeAvail, g_bmsCommLost;
extern char          g_bmsMfrName[9];
extern uint8_t       g_forceChargeEn;
extern u8 g_clockBcd[7];         /* 0x2007C0A6 BCD clock: +1 minute, +2 hour */
extern struct { u16 a; u16 pad; u16 b; } g_forceChargeTimeEe;   /* 0x2007C26E */
extern u16 g_forceChargeStart, g_forceChargeEnd;   /* 0x2007C23C 0x2007C23E */
extern const char k_bmsCompatVersion[];   /* 0x59DE5 */
extern void Bms_SetCurrentLimits(uint16_t chg, uint16_t dischg);
extern void BatUpg_RxMsg(BmsCanMsg_t m);
extern void maybe_SofarCan_RxCluster(BmsCanMsg_t m);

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
	maybe_SofarCan_RxCluster(m);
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
		if (!(g_bms.perm & 1) && !(g_bms.perm & 4))
			chg = 0;
		else
			chg = g_pylonCan.chgCurrent * 10;
		if (!(g_bms.perm & 2))
			dis = 0;
		else
			dis = g_pylonCan.dischgCurrent * 10;
		if (g_bms.noCap || g_bms.noVer || g_bms.newVer) {
			chg = 0;
			dis = 0;
		}
		Bms_SetCurrentLimits(chg, dis);
		break;
	case 0x355:
		g_pylonCan.soc = m.d0[0] | (m.d0[1] << 8);
		g_invStatus.battSoc = g_pylonCan.soc;
		if (m.len > 2)
			g_bms.soh = m.d0[2] | (m.d0[3] << 8);
		g_bms.x3e = m.d4[2] | (m.d4[3] << 8);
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
		g_bms.a0 = m.d0[1] >> 6;
		g_bms.a1 = m.d0[2] >> 4;
		g_bms.a2 = m.d0[0] >> 2;
		g_bms.a3 = m.d0[0] >> 4;
		g_bms.a4 = m.d0[0] >> 6;
		g_bms.a5 = m.d0[1] >> 2;
		g_bms.a6 = m.d0[1];
		g_bms.a7 = m.d0[1] >> 4;
		g_bms.b0 = m.d0[2];
		g_bms.b1 = m.d0[2] >> 6;
		g_bms.b2 = m.d0[3] >> 2;
		g_bms.b3 = m.d0[3] >> 4;
		g_bms.b4 = m.d0[3] >> 6;
		break;
	case 0x35F:
		g_bms.x3c = m.d0[0] | (m.d0[1] << 8);
		v = m.d0[2] | (m.d0[3] << 8);
		g_bms.x3a = v;
		if (g_bmsCapChangePending == 0) {
			v = m.d4[0] | (m.d4[1] << 8);
			if (g_bms.capacitySum != v) {
				g_bms.capacitySum = v;
				g_bmsCapChangePending = 1;
			}
		}
		if (g_bms.x3a == 0xFFFF)
			g_bms.noCap = 1;
		else
			g_bms.noCap = 0;
		break;
	case 0x35E:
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
	case 0x30F:
		g_bms.perm = 0;
		if (m.d0[0] == 1) {
		} else if (m.d0[0] == 2) {
			g_bms.perm &= ~2;
			g_bms.perm &= ~1;
			g_bms.perm &= ~4;
		} else if (m.d0[0] == 3) {
			now = (g_clockBcd[2] << 8) | (g_clockBcd[1] & 0xFF);   /* BCD hhmm */
			g_forceChargeStart = g_forceChargeTimeEe.a;
			g_forceChargeEnd = g_forceChargeTimeEe.b;
			if (((g_forceChargeEnd > g_forceChargeStart && now <= g_forceChargeEnd && now >= g_forceChargeStart) ||
			     (g_forceChargeEnd < g_forceChargeStart && (now <= g_forceChargeEnd || now >= g_forceChargeStart))) &&
			    g_forceChargeEn == SETTING_ON)
				g_bms.perm |= 4;
			else
				g_bms.perm &= ~4;
		} else {
			g_bms.perm |= 2;
			g_bms.perm |= 1;
			g_bms.perm &= ~4;
		}
		v = m.d0[1];
		if (v & 1) {
			g_bms.perm |= 1;
		} else {
			g_bms.perm &= ~1;
			g_bms.perm &= ~4;
		}
		if (v & 2)
			g_bms.perm |= 2;
		else
			g_bms.perm &= ~2;
		g_bmsType0Hold = 10;
		break;
	case 0x359:
		if (m.d4[1] == 'P' && m.d4[2] == 'N') {
			g_batTypeChangeReq = 1;
			g_batTypeRequested = BATTYPE_PYLON;
			break;
		}
		g_bms.x40[0] = m.d0[0];
		g_bms.x40[1] = m.d0[1];
		g_bms.x40[2] = m.d0[2];
		g_bms.x40[3] = m.d0[3];
		g_bms.x36 = m.d4[0];
		if (g_bms.x36 > 8)
			g_bms.x36 = 1;
		g_bms.ver = m.d4[1] | (m.d4[2] << 8);
		g_bms.x37 = m.d4[3];
		ver = (k_bmsCompatVersion[0] - '0') * 10000 + (k_bmsCompatVersion[2] - '0') * 1000 +
		      (k_bmsCompatVersion[4] - '0') * 100 + (k_bmsCompatVersion[5] - '0') * 10 + (k_bmsCompatVersion[6] - '0');
		if (g_bms.ver == 0xFFFF) {
			g_bms.noVer = 1;
			g_bms.newVer = 0;
		} else if (g_bms.ver > ver) {
			g_bms.noVer = 0;
			g_bms.newVer = 1;
		} else {
			g_bms.noVer = 0;
			g_bms.newVer = 0;
		}
		break;
	case 0x71C:
		g_batTypeChangeReq = 1;
		g_batTypeRequested = BATTYPE_LG;
		break;
	default:
		bad = 1;
		break;
	}
	if (!bad) {
		g_bmsCommLost = 0;
		g_unk_2007c151 = 1;
	}
}
