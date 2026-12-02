/* Sofar application code: passive-mode (remote control) command executor.
 * Called by the Modbus FC 0x42 / 0x49 handlers with src = 0, and by a second command source
 * (src != 0, likely the WiFi/remote path) which gets an alternative set of result codes.
 * See docs/passive_commands.md. */
#include <stdint.h>
#include "me3k_enums.h"

typedef struct
{
	uint8_t  unk00;          /* +0x00 */
	uint8_t  mode;           /* +0x01  0 standby, 1 discharge, 2 charge, 3 auto, 4 set-points */
	uint16_t powerW;         /* +0x02  charge/discharge power, 0..3000 */
	int16_t  autoOffsetW;    /* +0x04  auto-mode offset, |v| < 10000 */
	uint8_t  remoteAlive;    /* +0x06  set by heartbeat / handled Modbus frames */
	uint8_t  unk07;          /* +0x07 */
	uint16_t cmd104Value;    /* +0x08 */
	int16_t  unk0A;          /* +0x0A */
	int32_t  sp106;          /* +0x0C  +-10000, mode 4 */
	int32_t  sp108;          /* +0x10  +-3000, mode 4, min of pair with sp10A */
	int32_t  sp10A;          /* +0x14  +-3000, mode 4, max of pair */
	int32_t  sp10C;          /* +0x18  +-10000 */
	int32_t  sp10E;          /* +0x1C  +-3000, min of pair with sp110 */
	int32_t  sp110;          /* +0x20  +-3000, max of pair */
	int32_t  sp112;          /* +0x24  +-10000 */
	int32_t  sp114;          /* +0x28  +-3000, min of pair with sp116 */
	int32_t  sp116;          /* +0x2C  +-3000, max of pair */
	int32_t  sp118;          /* +0x30  no range check */
	int32_t  sp11A;          /* +0x34  no range check */
	uint16_t ctrlState;      /* +0x38  3 after standby/charge/discharge, 0 auto, 1 set-points */
} PassiveCtrl_t;

typedef struct
{
	uint8_t b0;
	uint8_t b1;
	uint8_t f0 : 1;
	uint8_t f1 : 1;
	uint8_t f2 : 1;
	uint8_t f3 : 1;
	uint8_t f4 : 1;
	uint8_t cmdBlocked : 1;      /* bit 5: remote commands rejected */
	uint8_t dischargeBlocked : 1;/* bit 6 */
	uint8_t f7 : 1;
} SysFlags_t;

/* Status block at 0x100014D6. The Modbus handlers read byte +0x42 whole (>> 4 = state);
 * here its top bits are bit-fields. */
typedef struct
{
	uint8_t unk00[0x42];
	uint8_t s0 : 1;
	uint8_t s1 : 1;
	uint8_t s2 : 1;
	uint8_t s3 : 1;
	uint8_t s4 : 1;
	uint8_t s5 : 1;
	uint8_t chargeBlocked : 1;     /* bit 6 */
	uint8_t dischargeBlocked : 1;  /* bit 7 */
} StatusBlock_t;

extern PassiveCtrl_t g_passive;          /* 0x2007C278 */
extern SysFlags_t    g_sysFlags;         /* 0x2007C148 */
extern uint8_t       g_storageMode;      /* 0x1000043C, 3 = Passive */
extern StatusBlock_t g_invStatus;     /* 0x100014D6 */
extern int32_t       g_cmdLatch32;       /* 0x1000086C, high word of a 32-bit set-point */
extern uint8_t       g_dspCmdMode;   /* 0x2007C1E0 */
/* Signedness read from the code: armcc extracts the high byte of a signed 16-bit value with LSR
 * and of an unsigned one with ASR (after int promotion), and the firmware has ASR, ASR, LSR. */
extern uint16_t      g_dspChargePowerW;   /* 0x2007C1E2 */
extern uint16_t      g_dspDischargePowerW;   /* 0x2007C1E4 */
extern int16_t       g_dspPowerOffsetW;   /* 0x2007C1E6 */

extern void PassiveCmd104_Save(void);
extern uint8_t CE_BlockReasonBits(void);   /* gcc/port/ce_menu.c: what the Community Edition holds now */
extern void PassiveCtrl_Snapshot(void);
extern void EnergyMode_Run(void);
extern uint8_t InternalLink_SendLocked(uint8_t id, uint8_t *data, uint8_t len);

/* Community Edition: the reason bits of its own holds (cell protections, pause) for the reply to
 * Sofar's functions 0x42 / 0x49 (modbus_sofar_fn.c): only the holds of the direction the passive
 * mode asks for, after the command of this request. A hold of the other direction does not stop
 * what the inverter is told to do, so it is not a reason. Outside the work mode Passive: none.
 *   charge: high cell, pause   discharge: low cell, pause   auto, band: all   standby: none */
uint8_t CE_PassiveReasonBits(void)
{
	const uint8_t chg = SOFAR_BUSY_HI_BYTE_REASON_BAT_CELL_PROTECT_HIGH | SOFAR_BUSY_HI_BYTE_REASON_BAT_PAUSED;
	const uint8_t dis = SOFAR_BUSY_HI_BYTE_REASON_BAT_CELL_PROTECT_LOW | SOFAR_BUSY_HI_BYTE_REASON_BAT_PAUSED;
	uint8_t all = CE_BlockReasonBits();

	if (g_storageMode != WORKMODE_PASSIVE)
		return 0;
	switch (g_passive.mode)                  /* the direction, as EnergyMode_PassiveApply gives it to the DSPs */
	{
	case PASSIVE_MODE_CHARGE:
	case PASSIVE_MODE_BAND_CHARGE:
		return all & chg;
	case PASSIVE_MODE_DISCHARGE:
	case PASSIVE_MODE_BAND_DISCHARGE:
		return all & dis;
	case PASSIVE_MODE_AUTO:                  /* becomes BAND_AUTO with the next evaluation */
	case PASSIVE_MODE_BAND:
	case PASSIVE_MODE_BAND_AUTO:
		return all;
	default:                                 /* PASSIVE_MODE_STANDBY */
		return 0;
	}
}

/* 0x0003A6D0 */
uint8_t Sofar_ExecPassiveCmd(uint16_t cmd, int16_t value, uint8_t src)
{
	uint8_t ret = 0;
	uint8_t rec[7];

	if ((cmd != SOFAR_FN_REMOTE_TIMEOUT) && (cmd != SOFAR_FN_HEARTBEAT))
	{
		if (g_storageMode != WORKMODE_PASSIVE)
		{
			ret = SOFAR_LO_BYTE_INVALID_MODE;
			return ret;
		}
		if (g_sysFlags.cmdBlocked)
		{
			ret = src ? 7 : SOFAR_LO_BYTE_BUSY;
			return ret;
		}
	}

	switch (cmd)
	{
	case SOFAR_FN_STANDBY:     /* standby */
		if (value == SOFAR_PARAM_STANDBY)
		{
			g_passive.mode = PASSIVE_MODE_STANDBY;
			g_passive.powerW = 0;
			g_passive.ctrlState = 3;
		}
		else
		{
			ret = src ? 3 : SOFAR_LO_BYTE_INVALID_DATA;
		}
		break;
	case SOFAR_FN_DISCHARGE:     /* discharge; BUSY while it is not possible, the mode is taken over anyway */
		if (g_invStatus.dischargeBlocked || g_sysFlags.dischargeBlocked
		    || (CE_BlockReasonBits() & (SOFAR_BUSY_HI_BYTE_REASON_BAT_CELL_PROTECT_LOW
		                                | SOFAR_BUSY_HI_BYTE_REASON_BAT_PAUSED)))   /* Community Edition */
		{
			ret = src ? 7 : SOFAR_LO_BYTE_BUSY;
		}
		g_passive.mode = PASSIVE_MODE_DISCHARGE;
		g_passive.ctrlState = 3;
		if ((value >= 0) && (value <= 3000))
		{
			g_passive.powerW = value;
		}
		else
		{
			g_passive.powerW = 3000;
		}
		break;
	case SOFAR_FN_CHARGE:     /* charge; BUSY while it is not possible, the mode is taken over anyway */
		if (g_invStatus.chargeBlocked
		    || (CE_BlockReasonBits() & (SOFAR_BUSY_HI_BYTE_REASON_BAT_CELL_PROTECT_HIGH
		                                | SOFAR_BUSY_HI_BYTE_REASON_BAT_PAUSED)))   /* Community Edition */
		{
			ret = src ? 7 : SOFAR_LO_BYTE_BUSY;
		}
		g_passive.mode = PASSIVE_MODE_CHARGE;
		g_passive.ctrlState = 3;
		if ((value >= 0) && (value <= 3000))
		{
			g_passive.powerW = value;
		}
		else
		{
			g_passive.powerW = 3000;
		}
		break;
	case SOFAR_FN_AUTO:     /* auto */
		if (value == SOFAR_PARAM_STANDBY)
		{
			g_passive.autoOffsetW = 0;
			g_passive.mode = PASSIVE_MODE_AUTO;
			g_passive.ctrlState = 0;
			g_passive.powerW = 0;
		}
		else if (((value > 0) ? value : -value) < 10000)
		{
			g_passive.autoOffsetW = value;
			g_passive.mode = PASSIVE_MODE_AUTO;
			g_passive.ctrlState = 0;
			g_passive.powerW = 0;
		}
		else
		{
			ret = src ? 3 : 4;
		}
		break;
	case SOFAR_FN_REMOTE_TIMEOUT:
		if ((value < 9999) || (value == 0xFFFF))
		{
			g_passive.cmd104Value = value;
			PassiveCmd104_Save();
		}
		else
		{
			ret = src ? 3 : 4;
		}
		break;
	case SOFAR_FN_BAND_OFFSET_HI:
		g_cmdLatch32 = value << 16;
		break;
	case SOFAR_FN_BAND_OFFSET_LO:
		g_cmdLatch32 |= (uint16_t)value;
		if ((g_cmdLatch32 > 10000) || (g_cmdLatch32 < -10000))
		{
			ret = 3;
		}
		else
		{
			g_passive.sp106 = g_cmdLatch32;
			g_passive.ctrlState = 1;
			g_passive.mode = PASSIVE_MODE_BAND;
		}
		break;
	case SOFAR_FN_BAND_MIN_HI:
		g_cmdLatch32 = value << 16;
		break;
	case SOFAR_FN_BAND_MIN_LO:
		g_cmdLatch32 |= (uint16_t)value;
		if ((g_cmdLatch32 > 3000) || (g_cmdLatch32 < -3000))
		{
			ret = 3;
		}
		else
		{
			g_passive.sp108 = g_cmdLatch32;
			g_passive.ctrlState = 1;
			g_passive.mode = PASSIVE_MODE_BAND;
			if (g_passive.sp108 > g_passive.sp10A)
			{
				g_passive.sp10A = g_passive.sp108;
			}
		}
		break;
	case SOFAR_FN_BAND_MAX_HI:
		g_cmdLatch32 = value << 16;
		break;
	case SOFAR_FN_BAND_MAX_LO:
		g_cmdLatch32 |= value;          /* original lacks the (uint16_t) cast used elsewhere */
		if ((g_cmdLatch32 > 3000) || (g_cmdLatch32 < -3000))
		{
			ret = 3;
		}
		else
		{
			g_passive.sp10A = g_cmdLatch32;
			g_passive.ctrlState = 1;
			g_passive.mode = PASSIVE_MODE_BAND;
			if (g_passive.sp108 > g_passive.sp10A)
			{
				g_passive.sp108 = g_passive.sp10A;
			}
		}
		break;
	case SOFAR_FN_BEFORE_OFFSET_HI:
		g_cmdLatch32 = value << 16;
		break;
	case SOFAR_FN_BEFORE_OFFSET_LO:
		g_cmdLatch32 |= (uint16_t)value;
		if ((g_cmdLatch32 > 10000) || (g_cmdLatch32 < -10000))
		{
			ret = 3;
		}
		else
		{
			g_passive.sp10C = g_cmdLatch32;
		}
		break;
	case SOFAR_FN_BEFORE_MIN_HI:
		g_cmdLatch32 = value << 16;
		break;
	case SOFAR_FN_BEFORE_MIN_LO:
		g_cmdLatch32 |= (uint16_t)value;
		if ((g_cmdLatch32 > 3000) || (g_cmdLatch32 < -3000))
		{
			ret = 3;
		}
		else
		{
			g_passive.sp10E = g_cmdLatch32;
			if (g_passive.sp10E > g_passive.sp110)
			{
				g_passive.sp110 = g_passive.sp10E;
			}
		}
		break;
	case SOFAR_FN_BEFORE_MAX_HI:
		g_cmdLatch32 = value << 16;
		break;
	case SOFAR_FN_BEFORE_MAX_LO:
		g_cmdLatch32 |= (uint16_t)value;
		if ((g_cmdLatch32 > 3000) || (g_cmdLatch32 < -3000))
		{
			ret = 3;
		}
		else
		{
			g_passive.sp110 = g_cmdLatch32;
			if (g_passive.sp10E > g_passive.sp110)
			{
				g_passive.sp10E = g_passive.sp110;
			}
		}
		break;
	case SOFAR_FN_DURING_OFFSET_HI:
		g_cmdLatch32 = value << 16;
		break;
	case SOFAR_FN_DURING_OFFSET_LO:
		g_cmdLatch32 |= (uint16_t)value;
		if ((g_cmdLatch32 > 10000) || (g_cmdLatch32 < -10000))
		{
			ret = 3;
		}
		else
		{
			g_passive.sp112 = g_cmdLatch32;
		}
		break;
	case SOFAR_FN_DURING_MIN_HI:
		g_cmdLatch32 = value << 16;
		break;
	case SOFAR_FN_DURING_MIN_LO:
		g_cmdLatch32 |= (uint16_t)value;
		if ((g_cmdLatch32 > 3000) || (g_cmdLatch32 < -3000))
		{
			ret = 3;
		}
		else
		{
			g_passive.sp114 = g_cmdLatch32;
			if (g_passive.sp114 > g_passive.sp116)
			{
				g_passive.sp116 = g_passive.sp114;
			}
		}
		break;
	case SOFAR_FN_DURING_MAX_HI:
		g_cmdLatch32 = value << 16;
		break;
	case SOFAR_FN_DURING_MAX_LO:
		g_cmdLatch32 |= (uint16_t)value;
		if ((g_cmdLatch32 > 3000) || (g_cmdLatch32 < -3000))
		{
			ret = 3;
		}
		else
		{
			g_passive.sp116 = g_cmdLatch32;
			if (g_passive.sp114 > g_passive.sp116)
			{
				g_passive.sp114 = g_passive.sp116;
			}
		}
		break;
	case SOFAR_FN_WINDOW_START_HI:
		g_cmdLatch32 = value << 16;
		break;
	case SOFAR_FN_WINDOW_START_LO:
		g_cmdLatch32 |= (uint16_t)value;
		g_passive.sp118 = g_cmdLatch32;
		break;
	case SOFAR_FN_WINDOW_LENGTH_HI:
		g_cmdLatch32 = value << 16;
		break;
	case SOFAR_FN_WINDOW_LENGTH_LO:
		g_cmdLatch32 |= (uint16_t)value;
		g_passive.sp11A = g_cmdLatch32;
		break;
	case SOFAR_FN_CTRL_STATE:
		if ((value >= 3) || (value < 0))
		{
			ret = 3;
		}
		else
		{
			if ((g_passive.ctrlState != 2) && (value == 2))
			{
				PassiveCtrl_Snapshot();
			}
			g_passive.ctrlState = value;
		}
		break;
	case SOFAR_FN_HEARTBEAT:    /* heartbeat */
		if ((value == SOFAR_PARAM_HEARTBEAT) || (value == SOFAR_PARAM_STANDBY))
		{
			g_passive.remoteAlive = 1;
		}
		else
		{
			ret = src ? 3 : 4;
		}
		break;
	default:
		ret = src ? 2 : 4;
		break;
	}

	if (ret == 0)
	{
		EnergyMode_Run();
		rec[0] = g_dspChargePowerW >> 8;
		rec[1] = g_dspChargePowerW;
		rec[2] = g_dspDischargePowerW >> 8;
		rec[3] = g_dspDischargePowerW;
		rec[4] = g_dspPowerOffsetW >> 8;
		rec[5] = g_dspPowerOffsetW;
		rec[6] = (uint8_t)(g_sysFlags.cmdBlocked + (g_sysFlags.dischargeBlocked << 1) + (g_dspCmdMode << 2));
		InternalLink_SendLocked(0, rec, 7);
		__nop();
	}
	return ret;
}
