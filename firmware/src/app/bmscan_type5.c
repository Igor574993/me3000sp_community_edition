/* 0x52994 - BMS CAN receive, battery type 5 (another 0x35x protocol: alarms 0x359, limits
 * 0x351 with the current direction from the 0x35C permission flags, SOC/SOH 0x355, voltage /
 * current 0x356, name 0x35E, temperature 0x370; 0x371/0x373/0x380/0x381/0x71C ignored). */
#include <stdint.h>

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
	union { uint16_t w[2]; uint8_t b[4]; } alarm; /* +0x00 */
	uint16_t chgVoltage;     /* +0x04  0.1 V */
	uint16_t chgCurrent;     /* +0x06  0.1 A */
	uint16_t dischgCurrent;  /* +0x08  0.1 A */
	uint16_t dischgVoltage;  /* +0x0A  0.1 V */
	uint16_t soc;            /* +0x0C */
	uint16_t soh;            /* +0x0E */
	uint16_t voltage;        /* +0x10  0.01 V */
	int16_t  current;        /* +0x12  0.1 A */
	uint16_t temp;           /* +0x14  0.1 deg C, signed */
} PylonCan5_t;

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
	uint16_t unk34;
	uint8_t  moduleCount;    /* +0x36 */
} BmsView5_t;

typedef struct
{
	uint8_t  unk00[0x36];
	int16_t  battTempC;      /* +0x36 */
	uint8_t  unk38[0x20];
	uint16_t battSoc;        /* +0x58 */
	uint8_t  unk5a[6];
	uint16_t x60;            /* +0x60 */
} StatusView5_t;

typedef struct LPC_CAN_TypeDef LPC_CAN_TypeDef;
#define LPC_CAN2 ((LPC_CAN_TypeDef *)0x40048000)
extern void CAN_IRQCmd(LPC_CAN_TypeDef *CANx, uint32_t arg, uint32_t NewState);

extern PylonCan5_t   g_pylonCan;
extern BmsView5_t    g_bms;
extern StatusView5_t g_invStatus;   /* 0x100014D6 */
extern uint8_t       g_bmsCanFrameCnt;      /* 0x2007C162 frames this second */
extern uint8_t       g_bmsType0Hold;   /* 0x2007C15E */
extern uint8_t       g_bmsCapChangePending, g_batTypeChangeReq, g_unk_10000401, g_unk_10000424;   /* 0x10000406 0x10000407 */
extern uint16_t      g_batTypeRequested;   /* 0x10000408 */
extern uint8_t       g_pylonNameSeen, g_batUpgradeAvail, g_bmsCommLost;
extern char          g_bmsMfrName[9];
extern void Bms_SetCurrentLimits(uint16_t chg, uint16_t dischg);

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
	if (g_bmsCanFrameCnt > 10) {
		CAN_IRQCmd(LPC_CAN2, 0, 0);
		return;
	}
	g_bmsCanFrameCnt++;
	switch (id) {
	case 0x359:
		g_pylonCan.alarm.w[0] = m.d0[0] | (m.d0[1] << 8);
		g_pylonCan.alarm.w[1] = m.d0[2] | (m.d0[3] << 8);
		g_bms.moduleCount = m.d4[0];
		g_bms.capacitySum = m.d4[1] | (m.d4[2] << 8);
		g_bms.a2 = (g_pylonCan.alarm.b[0] & 0x02) >> 1;
		g_bms.a3 = (g_pylonCan.alarm.b[0] & 0x04) >> 2;
		g_bms.a4 = (g_pylonCan.alarm.b[0] & 0x08) >> 3;
		g_bms.a5 = (g_pylonCan.alarm.b[0] & 0x10) >> 4;
		g_bms.a0 = (g_pylonCan.alarm.w[0] & 0x180) ? 1 : 0;
		g_bms.a1 = (g_pylonCan.alarm.w[0] & 0x180) ? 1 : 0;
		break;
	case 0x351:
		bad = 0;
		v = m.d0[0] | (m.d0[1] << 8);
		if (v < 460)
			v = 460;
		else if (v > 589)
			v = 589;
		g_bms.chgVoltLimit = v;
		if ((g_bms.perm & 1) || (g_bms.perm & 4))
			s = (int16_t)((m.d0[2] | (m.d0[3] << 8)) * 10);
		else
			s = 0;
		if (s < 0)
			g_pylonCan.chgCurrent = -s;
		else
			g_pylonCan.chgCurrent = s;
		if (g_bms.perm & 2)
			s = (int16_t)((m.d4[0] | (m.d4[1] << 8)) * 10);
		else
			s = 0;
		if (s < 0)
			g_pylonCan.dischgCurrent = -s;
		else
			g_pylonCan.dischgCurrent = s;
		v = m.d4[2] | (m.d4[3] << 8);
		if (v < 450)
			v = 450;
		else if (v > 520)
			v = 520;
		g_bms.dischgVoltLimit = v;
		w = g_bms.chgVoltLimit + 10;
		if (w > 593)
			w = 593;
		else if (w < 470)
			w = 470;
		g_bms.chgVoltLimit2 = w;
		g_bmsCapChangePending = 1;
		Bms_SetCurrentLimits(g_pylonCan.chgCurrent * 10, g_pylonCan.dischgCurrent * 10);
		break;
	case 0x355:
		g_pylonCan.soc = m.d0[0] | (m.d0[1] << 8);
		g_pylonCan.soh = m.d0[2] | (m.d0[3] << 8);
		g_invStatus.battSoc = g_pylonCan.soc;
		g_bms.soh = g_pylonCan.soh;
		upd = 1;
		break;
	case 0x356:
		g_pylonCan.voltage = m.d0[0] | (m.d0[1] << 8);
		g_bms.voltage = g_pylonCan.voltage / 10;
		g_pylonCan.current = (int16_t)(m.d0[2] | (m.d0[3] << 8));
		g_bms.current = g_pylonCan.current * 10;
		upd = 1;
		break;
	case 0x35E:
		g_bmsMfrName[0] = m.d0[0];
		g_bmsMfrName[1] = m.d0[1];
		g_bmsMfrName[2] = m.d0[2];
		g_bmsMfrName[3] = m.d0[3];
#ifdef __CC_ARM
		g_bmsMfrName[4] = m.d0[4];       /* bytes +8/+9: the original indexes past d0[3] */
		g_bmsMfrName[5] = m.d0[5];
#else
		g_bmsMfrName[4] = m.unk8;        /* the same bytes, without indexing past the array */
		g_bmsMfrName[5] = m.unk9;
#endif
		break;
	case 0x35C:
		g_bms.perm = 0;
		f = m.d0[0];
		if (f & 0x80)
			g_bms.perm |= 1;
		else
			g_bms.perm &= ~1;
		if (f & 0x40)
			g_bms.perm |= 2;
		else
			g_bms.perm &= ~2;
		if (f & 0x30)
			g_bms.perm |= 4;
		else
			g_bms.perm &= ~4;
		g_bms.x22 = m.d0[1] | (m.d0[2] << 8);
		g_invStatus.x60 = g_bms.x22;
		upd = 1;
		break;
	case 0x370:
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
	case 0x71C:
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
