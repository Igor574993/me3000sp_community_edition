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
#include "me3k/battery.h"
#include "me3k/ce.h"
#include "me3k/system.h"
#include "me3k/inv_status.h"
#include "me3k/bms.h"
#include "me3k/os.h"
#include "me3k/modbus.h"
#include "me3k/hw.h"

/* Received message as Sofar's CAN driver lays it out (not NXP's CAN_MSG_Type): CAN data bytes 0..3
 * at +4, bytes 4..7 at +0xA, DLC at +0xE. */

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
#define g_mbInfoRegsAlarm (*(MbAlarmView_t *)g_mbInfoRegs)   /* g_mbInfoRegs (me3k/modbus.h) seen as its
                                                              * alarm bits of registers 0x23F..0x241 */

/* BMS CAN driver table (0x2007F588), filled by BmsCan_InitOps. */

/* 0x00051E6C: g_bmsOps.onRx, called from CAN_IRQHandler for every received frame. */
void BmsCan_OnRx(BmsCanMsg_t msg)
{
	/* CE_MODIFIED: keep the battery's frames for "Stack Details" and the cell protections
	 * (gcc/port/ce_menu.c) */
	CE_Pyl_Record(msg.id, msg.d0, msg.d4, msg.len);
#ifdef CE_CAN_MONITOR
	CE_Can_Record(msg.id, msg.unkF, (uint8_t)msg.unk10, msg.d0, msg.d4, msg.len);   /* CE_MODIFIED: CAN Monitor (developer build option), only while its screen is up */
#endif
	CE_Mod_Record(msg.id, msg.unkF, msg.d0, msg.d4, msg.len);   /* CE_MODIFIED: Per-Module Details: the replies to 0x4000000 / 0x5000000 while its screen is open or a Modbus read runs */
	if (g_bmsOps.testMode == 0)
	{
		if (g_bms.type >= BATTYPE_COUNT)
		{
			return;
		}
		if (g_bmsCanRxIndex[g_bms.type] == 0xFFFF)
		{
			return;
		}
		g_bmsOps.rx[g_bmsCanRxIndex[g_bms.type]](msg);
	}
	else if (msg.id == BMSCAN_305_KEEPALIVE)
	{
		if ((msg.d0[0] == g_canTestFrame[0].data[0]) && (msg.d0[1] == g_canTestFrame[0].data[1]) &&
		    (msg.d0[2] == g_canTestFrame[0].data[2]) && (msg.d0[3] == g_canTestFrame[0].data[3]) &&
		    (msg.d4[0] == g_canTestFrame[0].data[4]) && (msg.d4[1] == g_canTestFrame[0].data[5]) &&
		    (msg.d4[2] == g_canTestFrame[0].data[6]) && (msg.d4[3] == g_canTestFrame[0].data[7]))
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
	case BMSCAN_359_STATUS:     /* protection / alarm flags, module count, "PN" */
		g_pylonCan.alarm.w[0] = msg.d0[0] | (msg.d0[1] << 8);
		g_pylonCan.alarm.w[1] = msg.d0[2] | (msg.d0[3] << 8);
		g_bms.alarms.a0 = (uint8_t)g_pylonCan.alarm.w[0] >> 7;
		g_bms.alarms.b0 = g_pylonCan.alarm.w[0] >> 8;
		g_bms.modules = msg.d4[0];
		if (g_bms.type != BATTYPE_PYLON)
		{
			g_bms.alarms.a2 = (uint8_t)g_pylonCan.alarm.w[0] >> 1;
		}
		g_bms.alarms.a3 = (uint8_t)g_pylonCan.alarm.w[0] >> 2;
		g_bms.alarms.a4 = (g_pylonCan.alarm.b[0] | g_pylonCan.alarm.b[2]) >> 3;
		g_bms.alarms.a5 = (g_pylonCan.alarm.b[0] | g_pylonCan.alarm.b[2]) >> 3;
		g_bms.alarms.a6 = (g_pylonCan.alarm.b[0] | g_pylonCan.alarm.b[2]) >> 4;
		g_bms.alarms.a7 = (g_pylonCan.alarm.b[0] | g_pylonCan.alarm.b[2]) >> 4;
		g_bms.alarms.b1 = (g_pylonCan.alarm.w[0] >> 11) & 1;
		/* The writes to the high bytes of the Modbus registers (+0x7F, +0x83) keep the base address
		 * in r0 and the byte in r2: only a block-local value plus an inner block-local pointer
		 * compiles like that (probably a macro in the original). */
		{
			uint8_t v = (g_pylonCan.alarm.w[0] & 0xF000) >> 12;
			{
				MbAlarmView_t *p = &g_mbInfoRegsAlarm;
				p->r7f_0 = v;
			}
		}
		{
			uint8_t v = (g_pylonCan.alarm.w[0] & 0xC000) >> 14;
			{
				MbAlarmView_t *p = &g_mbInfoRegsAlarm;
				p->r7f_2 = v;
			}
		}
		g_mbInfoRegsAlarm.r80_2 = (uint8_t)g_pylonCan.alarm.w[1] >> 1;
		g_mbInfoRegsAlarm.r80_4 = (unsigned int)g_pylonCan.alarm.b[2] >> 2;
		{
			uint8_t v = (g_pylonCan.alarm.b[2] & 0x80) >> 7;
			{
				MbAlarmView_t *p = &g_mbInfoRegsAlarm;
				p->r83_2 = v;
			}
		}
		g_mbInfoRegsAlarm.r82_0 = (g_pylonCan.alarm.w[1] & 0x100) >> 8;
		g_mbInfoRegsAlarm.r82_6 = (g_pylonCan.alarm.w[1] & 0x800) >> 11;
		{
			uint8_t v = (g_pylonCan.alarm.w[1] & 0xF000) >> 12;
			{
				MbAlarmView_t *p = &g_mbInfoRegsAlarm;
				p->r83_0 = v;
			}
		}
		if ((g_bmsCapChangePending == 0) && (msg.len > 4))
		{
			/* Pylontech CAN carries no capacity: modules x configured module size. */
			if (g_bms.ahChoice.w == AHCHOICE_74AH)
			{
				if (g_bms.capacity != 74 * msg.d4[0])
				{
					g_bms.capacity = 74 * msg.d4[0];
					g_bmsCapChangePending = 1;
				}
			}
			else if (g_bms.ahChoice.w == AHCHOICE_50AH)
			{
				if (g_bms.capacity != 50 * msg.d4[0])
				{
					g_bms.capacity = 50 * msg.d4[0];
					g_bmsCapChangePending = 1;
				}
			}
			else if (g_bms.ahChoice.w == AHCHOICE_100AH)
			{
				if (g_bms.capacity != 100 * msg.d4[0])
				{
					g_bms.capacity = 100 * msg.d4[0];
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
	case BMSCAN_351_LIMITS:     /* charge voltage, charge / discharge current limits */
		g_pylonCan.chgVoltage = msg.d0[0] | (msg.d0[1] << 8);
		if ((g_pylonCan.chgVoltage < BMS_V_VALID_MIN) || (g_pylonCan.chgVoltage > BMS_V_VALID_MAX))
		{
			bad = 1;
			break;
		}
		g_pylonCan.chgCurrent = msg.d0[2] | (msg.d0[3] << 8);
		g_pylonCan.dischgCurrent = msg.d4[0] | (msg.d4[1] << 8);
		Bms_SetCurrentLimits(g_pylonCan.chgCurrent * 10, g_pylonCan.dischgCurrent * 10);
		if (g_pylonCan.chgVoltage < BMS_CHGV_MIN)
		{
			g_pylonCan.chgVoltage = BMS_CHGV_MIN;
		}
		else if (g_pylonCan.chgVoltage > BMS_CHGV_MAX)
		{
			g_pylonCan.chgVoltage = BMS_CHGV_MAX;
		}
		g_bms.maxChargeV = g_pylonCan.chgVoltage;
		g_bms.overVProt = g_pylonCan.chgVoltage + BMS_OVP_MARGIN;
		if (g_bms.overVProt > BMS_OVP_MAX)
		{
			g_bms.overVProt = BMS_OVP_MAX;
		}
		else if (g_bms.overVProt < BMS_OVP_MIN)
		{
			g_bms.overVProt = BMS_OVP_MIN;
		}
		g_bmsCapChangePending = 1;
		break;
	case BMSCAN_355_SOC:     /* SOC, SOH */
		g_pylonCan.soc = msg.d0[0];
		g_pylonCan.soh = msg.d0[2] | (msg.d0[3] << 8);
		g_invStatus.soc = g_pylonCan.soc;
		g_bms.soh = g_pylonCan.soh;
		break;
	case BMSCAN_356_MEASURED:     /* voltage, current, temperature */
		g_pylonCan.voltage = msg.d0[0] | (msg.d0[1] << 8);
		g_bms.voltage = g_pylonCan.voltage / 10;
		g_pylonCan.current = (int16_t)(msg.d0[2] | (msg.d0[3] << 8));
		g_bms.current = g_pylonCan.current * 10;
		g_pylonCan.temp = msg.d4[0] | (msg.d4[1] << 8);
		g_invStatus.battTempC = (int16_t)g_pylonCan.temp / 10;   /* CE_MODIFIED: signed, as for the other batteries (original: below 0 degC about 6548) */
		g_bms.tempC = (int16_t)g_pylonCan.temp / 10;             /* CE_MODIFIED: signed */
		break;
	case BMSCAN_35A_ALARMS:     /* a General Lithium (Sofar protocol) battery - but Pylontech sends it too */
		if (g_pylonNameSeen)
		{
			break;
		}
		/* CE_MODIFIED: never with battery type Pylontech. Pylontech batteries send 0x35A
		 * too (a US2000B always, newer ones after the inverter's 0x307, see bmscan_poll.c), in
		 * the same burst as 0x359 "PN". When the inverter starts listening between the two,
		 * g_pylonNameSeen is still 0 and the original switches the battery type to General
		 * Lithium (EEPROM 0x31 / 0x4031) until the next 0x359 switches it back, 1-2 s later
		 * (seen in the emulator). Someone who connects a General Lithium battery to an inverter
		 * set to Pylontech now selects the type in the menu. docs/pylontech-can.md */
		if (g_bms.type == BATTYPE_PYLON)
		{
			break;
		}
		g_batTypeChangeReq = 1;
		g_batTypeRequested = BATTYPE_GENERAL;
		break;
	case BMSCAN_71C_LG:     /* battery type 2 */
		if (g_bms.type != BATTYPE_LG)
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
			if ((g_bms.capacity != ah) && (ah > 0))
			{
				g_bms.capacity = ah;
				g_bmsCapChangePending = 1;
			}
		}
		break;
	case BMSCAN_35E_NAME:     /* manufacturer name */
		if ((msg.d0[0] == 'P') && (msg.d0[1] == 'Y') && (msg.d0[2] == 'L') && (msg.d0[3] == 'O') &&
		    (msg.d4[0] == 'N'))
		{
			if (g_bms.type != BATTYPE_PYLON)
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


/* 0x51D48 - battery type 6: name frames decide the protocol: 0x359 "..PN" or 0x35E "PYLON" ->
 * Pylontech (type 1), 0x35E "AM.." twice -> type 0 (AMASS / Sofar protocol), "GT.." -> type 0
 * with the GTX5000S firmware update offered, other 0x35E names -> type 4, 0x71C -> type 2 */
void BmsCan_RxType6(BmsCanMsg_t m)
{
	switch (m.id) {
	case BMSCAN_359_STATUS:
		if (m.d4[1] == 'P' && m.d4[2] == 'N') {
			g_batTypeChangeReq = 1;
			g_pylonNameSeen = 1;
			g_batTypeRequested = BATTYPE_PYLON;
		}
		g_rx359Seen = 1;
		break;
	case BMSCAN_71C_LG:
		g_batTypeChangeReq = 1;
		g_batTypeRequested = BATTYPE_LG;
		break;
	case BMSCAN_35E_NAME:
		if (m.d0[0] == 'P' && m.d0[1] == 'Y' && m.d0[2] == 'L' && m.d0[3] == 'O' && m.d4[0] == 'N') {
			g_batTypeChangeReq = 1;
			g_pylonNameSeen = 1;
			g_batTypeRequested = BATTYPE_PYLON;
			break;
		} else if (m.d0[0] == 'A' && m.d0[1] == 'M') {
			if (g_rx359Seen) {
				g_batTypeChangeReq = 1;
				g_batTypeRequested = BATTYPE_AMASS;
				g_batCanWakeAmass = 1;
				g_pylonNameSeen = 0;
				g_rx359Seen = 0;
			} else {
				g_batTypeChangeReq = 1;
				g_batTypeRequested = BATTYPE_GENERAL;
			}
		} else if (m.d0[0] == 'G' && m.d0[1] == 'T') {
			g_batTypeChangeReq = 1;
			g_batTypeRequested = BATTYPE_AMASS;
			g_batUpgradeAvail = 1;
			g_batCanWakeAmass = 1;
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
