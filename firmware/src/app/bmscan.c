/* Sofar application code, BMS CAN receive path (the per-type handlers sit together at 0x51260+):
 * BmsCan_OnRx dispatches each frame from CAN_IRQHandler (CAN2) by battery type; BmsCan_RxPylon
 * handles types 1 (Pylontech) and 2 (the battery announcing itself with ID 0x71C, likely Darfon).
 * See docs/battery_types.md.
 *
 * BmsCan_OnRx matching note: the self-test frame must be one data[8] array - with separate
 * dataA[4]/dataB[4] members the first compare against dataB[0] takes the other register order.
 *
 * Matching notes: the message struct is 20 bytes (r0-r3 + one stacked word -> separate
 * push {r0-r3} / ldr pc,[sp],#0x14); module capacity is "74 * count" (constant first -> MULS);
 * the 0x351 range check is "bad = 1; break;" (branch straight to the switch end); the 0x71C
 * capacity local is uint16_t. The shift forms of the Modbus-bit writes ("(x & m) >> n",
 * "(unsigned int)x >> n", "(uint8_t)x >> n") each pick a different r0/r1 assignment. */
#include <stdint.h>
#include "me3k_enums.h"

/* Received message as Sofar's CAN driver lays it out (not NXP's CAN_MSG_Type): CAN data bytes 0..3
 * at +4, bytes 4..7 at +0xA, DLC at +0xE. */
typedef struct
{
	uint32_t id;
	uint8_t  d0[4];          /* CAN bytes 0..3 */
	uint8_t  unk8;
	uint8_t  unk9;
	uint8_t  d4[4];          /* CAN bytes 4..7 */
	uint8_t  len;            /* DLC */
	uint8_t  unkF;
	uint32_t unk10;          /* 20 bytes in all: passed in r0-r3 plus one stacked word, hence the
	                            separate push {r0-r3} / ldr pc,[sp],#0x14 in the original */
} BmsCanMsg_t;

/* Last values received from a Pylontech-protocol battery (0x2007F570). */
typedef struct
{
	union
	{
		uint16_t w[2];
		uint8_t  b[4];
	} alarm;                 /* +0x00  0x359 bytes 0..3 (protection / alarm flags) */
	uint16_t chgVoltage;     /* +0x04  0x351, 0.1 V */
	uint16_t chgCurrent;     /* +0x06  0x351, 0.1 A */
	uint16_t dischgCurrent;  /* +0x08  0x351, 0.1 A */
	uint16_t unk0A;
	uint16_t soc;            /* +0x0C  0x355, % */
	uint16_t soh;            /* +0x0E  0x355, % */
	uint16_t voltage;        /* +0x10  0x356, 0.01 V */
	int16_t  current;        /* +0x12  0x356, 0.1 A */
	uint16_t temp;           /* +0x14  0x356, 0.1 deg C */
} PylonCan_t;

typedef struct
{
	uint16_t batteryType;    /* +0x00 */
	uint16_t capacitySum;    /* +0x02  Ah */
	uint16_t unk04;
	uint16_t chgVoltLimit;   /* +0x06  0.1 V */
	uint16_t unk08;
	uint16_t chgVoltLimit2;  /* +0x0A  0.1 V, chgVoltLimit + 1.0 V */
	uint8_t  unk0C[0x1E];
	uint8_t  a0 : 1;         /* +0x2A  BMS protection / alarm bits (16-bit word) */
	uint8_t  a1 : 1;
	uint8_t  a2 : 1;
	uint8_t  a3 : 1;
	uint8_t  a4 : 1;
	uint8_t  a5 : 1;
	uint8_t  a6 : 1;
	uint8_t  a7 : 1;
	uint8_t  b0 : 1;         /* +0x2B */
	uint8_t  b1 : 1;
	uint8_t  b2_7 : 6;
	int16_t  current;        /* +0x2C  0.01 A */
	uint16_t voltage;        /* +0x2E  0.1 V */
	uint16_t soh;            /* +0x30  % */
	int16_t  tempC;          /* +0x32 */
	uint16_t moduleAh;       /* +0x34  0 = 50 Ah, 1 = 74 Ah, 2 = 100 Ah per module */
	uint8_t  moduleCount;    /* +0x36 */
} BmsView_t;

/* Alarm bits inside the Modbus info-register table (bytes 0x7F..0x83 of 0x1000153C). */
typedef struct
{
	uint8_t  unk00[0x7F];
	uint8_t  r7f_0 : 1;     /* +0x7F  (Modbus register 0x23F high byte) */
	uint8_t  r7f_1 : 1;
	uint8_t  r7f_2 : 1;
	uint8_t  r7f_3 : 5;
	uint8_t  r80_0 : 2;     /* +0x80  (register 0x240 low byte) */
	uint8_t  r80_2 : 1;
	uint8_t  r80_3 : 1;
	uint8_t  r80_4 : 1;
	uint8_t  r80_5 : 3;
	uint8_t  unk81;
	uint8_t  r82_0 : 1;     /* +0x82  (register 0x241) */
	uint8_t  r82_1 : 5;
	uint8_t  r82_6 : 1;
	uint8_t  r82_7 : 1;
	uint8_t  r83_0 : 1;
	uint8_t  r83_1 : 1;
	uint8_t  r83_2 : 1;
	uint8_t  r83_3 : 5;
} MbAlarmView_t;

typedef struct
{
	uint8_t  unk00[0x36];
	int16_t  battTempC;      /* +0x36 */
	uint8_t  unk38[0x20];
	uint16_t battSocMin;     /* +0x58 */
} StatusView_t;

extern PylonCan_t    g_pylonCan;          /* 0x2007F570 */
extern BmsView_t     g_bms;               /* 0x2007F49C */
extern MbAlarmView_t g_mbInfoRegs;        /* 0x1000153C */
extern StatusView_t  g_invStatus;      /* 0x100014D6 */
extern uint8_t       g_bmsCapChangePending;      /* 0x10000406 capacity change pending on the internal link */
extern uint8_t       g_batTypeChangeReq;      /* 0x10000407 battery-type change request */
extern uint16_t      g_batTypeRequested;      /* 0x10000408 requested battery type */
extern uint8_t       g_pylonNameSeen;     /* 0x10000405 */
extern uint8_t       g_batUpgradeAvail;   /* 0x1000041E */
extern uint8_t       g_bmsCommLost;       /* 0x2007C150 */

extern void Bms_SetCurrentLimits(uint16_t chg, uint16_t dischg);

typedef void (*BmsCanRxFn)(BmsCanMsg_t msg);

/* BMS CAN driver table (0x2007F588), filled by BmsCan_InitOps. */
typedef struct
{
	BmsCanMsg_t txMsg;         /* +0x00  frame sent to the battery */
	uint8_t     testMode;      /* +0x14  != 0: CAN self-test, only the 0x305 test frame is checked */
	void      (*poll)(void);   /* +0x18 */
	void      (*poll2)(void);  /* +0x1C */
	BmsCanRxFn  onRx;          /* +0x20  BmsCan_OnRx */
	BmsCanRxFn  rx[7];         /* +0x24  per handler index (g_bmsCanRxIndex) */
} BmsOps_t;

/* Self-test frame (flash 0x6333C): ID 0x305, data 00 01 .. 07. */
typedef struct
{
	uint32_t id;
	uint8_t  data[8];
} CanTestFrame_t;

typedef struct os_event OS_EVENT;
extern uint8_t OSSemPost(OS_EVENT *pevent);

extern BmsOps_t             g_bmsOps;            /* 0x2007F588 */
extern const uint16_t       g_bmsCanRxIndex[7];  /* 0x63314: battery type -> rx[] index, 0xFFFF = none */
extern const CanTestFrame_t g_canTestFrame;      /* 0x6333C */
extern OS_EVENT            *g_semUart2Rx;        /* 0x2007C03C */

/* 0x00051E6C: g_bmsOps.onRx, called from CAN_IRQHandler for every received frame. */
#ifndef __CC_ARM
extern void CE_Pyl_Record(uint32_t id, const uint8_t *d0, const uint8_t *d4, uint8_t len);
#ifdef CE_CAN_MONITOR
extern void CE_Can_Record(uint32_t id, uint8_t ext, uint8_t rtr, const uint8_t *d0, const uint8_t *d4, uint8_t len);
#endif
#endif
void BmsCan_OnRx(BmsCanMsg_t msg)
{
#ifndef __CC_ARM
	/* Community Edition: keep the battery's frames for "Pylontech Details" when that is
	 * switched on (gcc/port/ce_menu.c) */
	CE_Pyl_Record(msg.id, msg.d0, msg.d4, msg.len);
#ifdef CE_CAN_MONITOR
	CE_Can_Record(msg.id, msg.unkF, (uint8_t)msg.unk10, msg.d0, msg.d4, msg.len);   /* CAN Monitor (developer build option), only while its screen is up */
#endif
#endif
	if (g_bmsOps.testMode == 0)
	{
		if (g_bms.batteryType >= BATTYPE_COUNT)
		{
			return;
		}
		if (g_bmsCanRxIndex[g_bms.batteryType] == 0xFFFF)
		{
			return;
		}
		g_bmsOps.rx[g_bmsCanRxIndex[g_bms.batteryType]](msg);
	}
	else if (msg.id == 0x305)
	{
		if ((msg.d0[0] == g_canTestFrame.data[0]) && (msg.d0[1] == g_canTestFrame.data[1]) &&
		    (msg.d0[2] == g_canTestFrame.data[2]) && (msg.d0[3] == g_canTestFrame.data[3]) &&
		    (msg.d4[0] == g_canTestFrame.data[4]) && (msg.d4[1] == g_canTestFrame.data[5]) &&
		    (msg.d4[2] == g_canTestFrame.data[6]) && (msg.d4[3] == g_canTestFrame.data[7]))
		{
			OSSemPost(g_semUart2Rx);
		}
	}
}

/* 0x00051F40 */
void BmsCan_RxPylon(BmsCanMsg_t msg)
{
	uint8_t bad = 0;

	switch (msg.id)
	{
	case 0x359:     /* protection / alarm flags, module count, "PN" */
		g_pylonCan.alarm.w[0] = msg.d0[0] | (msg.d0[1] << 8);
		g_pylonCan.alarm.w[1] = msg.d0[2] | (msg.d0[3] << 8);
		g_bms.a0 = (uint8_t)g_pylonCan.alarm.w[0] >> 7;
		g_bms.b0 = g_pylonCan.alarm.w[0] >> 8;
		g_bms.moduleCount = msg.d4[0];
		if (g_bms.batteryType != BATTYPE_PYLON)
		{
			g_bms.a2 = (uint8_t)g_pylonCan.alarm.w[0] >> 1;
		}
		g_bms.a3 = (uint8_t)g_pylonCan.alarm.w[0] >> 2;
		g_bms.a4 = (g_pylonCan.alarm.b[0] | g_pylonCan.alarm.b[2]) >> 3;
		g_bms.a5 = (g_pylonCan.alarm.b[0] | g_pylonCan.alarm.b[2]) >> 3;
		g_bms.a6 = (g_pylonCan.alarm.b[0] | g_pylonCan.alarm.b[2]) >> 4;
		g_bms.a7 = (g_pylonCan.alarm.b[0] | g_pylonCan.alarm.b[2]) >> 4;
		g_bms.b1 = (g_pylonCan.alarm.w[0] >> 11) & 1;
		/* The writes to the high bytes of the Modbus registers (+0x7F, +0x83) keep the base address
		 * in r0 and the byte in r2: only a block-local value plus an inner block-local pointer
		 * compiles like that (probably a macro in the original). */
		{
			uint8_t v = (g_pylonCan.alarm.w[0] & 0xF000) >> 12;
			{
				MbAlarmView_t *p = &g_mbInfoRegs;
				p->r7f_0 = v;
			}
		}
		{
			uint8_t v = (g_pylonCan.alarm.w[0] & 0xC000) >> 14;
			{
				MbAlarmView_t *p = &g_mbInfoRegs;
				p->r7f_2 = v;
			}
		}
		g_mbInfoRegs.r80_2 = (uint8_t)g_pylonCan.alarm.w[1] >> 1;
		g_mbInfoRegs.r80_4 = (unsigned int)g_pylonCan.alarm.b[2] >> 2;
		{
			uint8_t v = (g_pylonCan.alarm.b[2] & 0x80) >> 7;
			{
				MbAlarmView_t *p = &g_mbInfoRegs;
				p->r83_2 = v;
			}
		}
		g_mbInfoRegs.r82_0 = (g_pylonCan.alarm.w[1] & 0x100) >> 8;
		g_mbInfoRegs.r82_6 = (g_pylonCan.alarm.w[1] & 0x800) >> 11;
		{
			uint8_t v = (g_pylonCan.alarm.w[1] & 0xF000) >> 12;
			{
				MbAlarmView_t *p = &g_mbInfoRegs;
				p->r83_0 = v;
			}
		}
		if ((g_bmsCapChangePending == 0) && (msg.len > 4))
		{
			/* Pylontech CAN carries no capacity: modules x configured module size. */
			if (g_bms.moduleAh == 1)
			{
				if (g_bms.capacitySum != 74 * msg.d4[0])
				{
					g_bms.capacitySum = 74 * msg.d4[0];
					g_bmsCapChangePending = 1;
				}
			}
			else if (g_bms.moduleAh == 0)
			{
				if (g_bms.capacitySum != 50 * msg.d4[0])
				{
					g_bms.capacitySum = 50 * msg.d4[0];
					g_bmsCapChangePending = 1;
				}
			}
			else if (g_bms.moduleAh == 2)
			{
				if (g_bms.capacitySum != 100 * msg.d4[0])
				{
					g_bms.capacitySum = 100 * msg.d4[0];
					g_bmsCapChangePending = 1;
				}
			}
		}
		if ((msg.d4[1] == 'P') && (msg.d4[2] == 'N'))
		{
			g_batTypeChangeReq = 1;
			g_batTypeRequested = BATTYPE_PYLON;
			g_pylonNameSeen = 1;
		}
		break;
	case 0x351:     /* charge voltage, charge / discharge current limits */
		g_pylonCan.chgVoltage = msg.d0[0] | (msg.d0[1] << 8);
		if ((g_pylonCan.chgVoltage < 300) || (g_pylonCan.chgVoltage > 620))
		{
			bad = 1;
			break;
		}
		g_pylonCan.chgCurrent = msg.d0[2] | (msg.d0[3] << 8);
		g_pylonCan.dischgCurrent = msg.d4[0] | (msg.d4[1] << 8);
		Bms_SetCurrentLimits(g_pylonCan.chgCurrent * 10, g_pylonCan.dischgCurrent * 10);
		if (g_pylonCan.chgVoltage < 460)
		{
			g_pylonCan.chgVoltage = 460;
		}
		else if (g_pylonCan.chgVoltage > 589)
		{
			g_pylonCan.chgVoltage = 589;
		}
		g_bms.chgVoltLimit = g_pylonCan.chgVoltage;
		g_bms.chgVoltLimit2 = g_pylonCan.chgVoltage + 10;
		if (g_bms.chgVoltLimit2 > 593)
		{
			g_bms.chgVoltLimit2 = 593;
		}
		else if (g_bms.chgVoltLimit2 < 470)
		{
			g_bms.chgVoltLimit2 = 470;
		}
		g_bmsCapChangePending = 1;
		break;
	case 0x355:     /* SOC, SOH */
		g_pylonCan.soc = msg.d0[0];
		g_pylonCan.soh = msg.d0[2] | (msg.d0[3] << 8);
		g_invStatus.battSocMin = g_pylonCan.soc;
		g_bms.soh = g_pylonCan.soh;
		break;
	case 0x356:     /* voltage, current, temperature */
		g_pylonCan.voltage = msg.d0[0] | (msg.d0[1] << 8);
		g_bms.voltage = g_pylonCan.voltage / 10;
		g_pylonCan.current = (int16_t)(msg.d0[2] | (msg.d0[3] << 8));
		g_bms.current = g_pylonCan.current * 10;
		g_pylonCan.temp = msg.d4[0] | (msg.d4[1] << 8);
		g_invStatus.battTempC = g_pylonCan.temp / 10;
		g_bms.tempC = g_pylonCan.temp / 10;
		break;
	case 0x35A:     /* a General Lithium (Sofar protocol) battery - but Pylontech sends it too */
		if (g_pylonNameSeen)
		{
			break;
		}
#ifndef __CC_ARM
		/* Community Edition: never with battery type Pylontech. Pylontech batteries send 0x35A
		 * too (a US2000B always, newer ones after the inverter's 0x307, see bmscan_poll.c), in
		 * the same burst as 0x359 "PN". When the inverter starts listening between the two,
		 * g_pylonNameSeen is still 0 and the original switches the battery type to General
		 * Lithium (EEPROM 0x31 / 0x4031) until the next 0x359 switches it back, 1-2 s later
		 * (seen in the emulator). Someone who connects a General Lithium battery to an inverter
		 * set to Pylontech now selects the type in the menu. docs/pylontech-can.md */
		if (g_bms.batteryType == BATTYPE_PYLON)
		{
			break;
		}
#endif
		g_batTypeChangeReq = 1;
		g_batTypeRequested = BATTYPE_GENERAL;
		break;
	case 0x71C:     /* battery type 2 */
		if (g_bms.batteryType != BATTYPE_LG)
		{
			g_batTypeChangeReq = 1;
			g_batTypeRequested = BATTYPE_LG;
		}
		if (g_bmsCapChangePending == 0)
		{
			uint16_t ah = 0;
			switch (msg.d4[2])
			{
			case 1:
				ah = 63;
				break;
			case 2:
				ah = 126;
				break;
			case 3:
				ah = 189;
				break;
			case 7:
				ah = 252;
				break;
			default:
				ah = 3;
				break;
			}
			if ((g_bms.capacitySum != ah) && (ah > 0))
			{
				g_bms.capacitySum = ah;
				g_bmsCapChangePending = 1;
			}
		}
		break;
	case 0x35E:     /* manufacturer name */
		if ((msg.d0[0] == 'P') && (msg.d0[1] == 'Y') && (msg.d0[2] == 'L') && (msg.d0[3] == 'O') &&
		    (msg.d4[0] == 'N'))
		{
			if (g_bms.batteryType != BATTYPE_PYLON)
			{
				g_batTypeChangeReq = 1;
				g_pylonNameSeen = 1;
				g_batTypeRequested = BATTYPE_PYLON;
			}
		}
		else if ((msg.d0[0] == 'G') && (msg.d0[1] == 'T'))
		{
			g_batTypeChangeReq = 1;
			g_batTypeRequested = BATTYPE_AMASS;
			g_batUpgradeAvail = 1;
		}
		else
		{
			g_pylonNameSeen = 0;
		}
		break;
	default:
		bad = 1;
		break;
	}
	if (!bad)
	{
		g_bmsCommLost = 0;
	}
}

extern uint8_t g_unk_10000425;            /* "AM" seen once (AMASS) */
extern uint8_t g_unk_10000401;

/* 0x51D48 - battery type 6: name frames decide the protocol: 0x359 "..PN" or 0x35E "PYLON" ->
 * Pylontech (type 1), 0x35E "AM.." twice -> type 0 (AMASS / Sofar protocol), "GT.." -> type 0
 * with the GTX5000S firmware update offered, other 0x35E names -> type 4, 0x71C -> type 2 */
void BmsCan_RxType6(BmsCanMsg_t m)
{
	switch (m.id) {
	case 0x359:
		if (m.d4[1] == 'P' && m.d4[2] == 'N') {
			g_batTypeChangeReq = 1;
			g_pylonNameSeen = 1;
			g_batTypeRequested = BATTYPE_PYLON;
		}
		g_unk_10000425 = 1;
		break;
	case 0x71C:
		g_batTypeChangeReq = 1;
		g_batTypeRequested = BATTYPE_LG;
		break;
	case 0x35E:
		if (m.d0[0] == 'P' && m.d0[1] == 'Y' && m.d0[2] == 'L' && m.d0[3] == 'O' && m.d4[0] == 'N') {
			g_batTypeChangeReq = 1;
			g_pylonNameSeen = 1;
			g_batTypeRequested = BATTYPE_PYLON;
			break;
		} else if (m.d0[0] == 'A' && m.d0[1] == 'M') {
			if (g_unk_10000425) {
				g_batTypeChangeReq = 1;
				g_batTypeRequested = BATTYPE_AMASS;
				g_unk_10000401 = 1;
				g_pylonNameSeen = 0;
				g_unk_10000425 = 0;
			} else {
				g_batTypeChangeReq = 1;
				g_batTypeRequested = BATTYPE_GENERAL;
			}
		} else if (m.d0[0] == 'G' && m.d0[1] == 'T') {
			g_batTypeChangeReq = 1;
			g_batTypeRequested = BATTYPE_AMASS;
			g_batUpgradeAvail = 1;
			g_unk_10000401 = 1;
			g_pylonNameSeen = 0;
		} else {
			g_batTypeChangeReq = 1;
			g_batTypeRequested = BATTYPE_GENERAL;
		}
		break;
	default:
		break;
	}
}
