/* Sofar application code: passive-mode (remote control) command executor.
 * Called by the Modbus FC 0x42 / 0x49 handlers with src = 0, and by the register writes
 * 0x1211..0x122F (function 0x10, Modbus_WriteHoldingReg) with src = 1, which get an alternative set
 * of result codes. Both paths are open on RS485 and on the Wi-Fi module's port (UART0).
 * See docs/passive_commands.md.
 * CE_MODIFIED (whole file): the original's __nop() fillers are left out (one cycle each, no timing role). */
#include <stdint.h>
#include "me3k_enums.h"
#include "me3k/ce.h"
#include "me3k/dsplink.h"
#include "me3k/energy.h"
#include "me3k/modbus.h"
#include "me3k/sys_flags.h"
#include "me3k/inv_status.h"



/* Status block at 0x100014D6. The Modbus handlers read byte +0x42 whole (>> 4 = state);
 * here its top bits are bit-fields. */

/* Signedness read from the code: armcc extracts the high byte of a signed 16-bit value with LSR
 * and of an unsigned one with ASR (after int promotion), and the firmware has ASR, ASR, LSR. */


/* CE_MODIFIED: the reason bits of its own holds (cell protections, pause, Soft charge rest) for the reply to
 * Sofar's functions 0x42 / 0x49 (modbus_sofar_fn.c): only the holds of the direction the passive
 * mode asks for, after the command of this request. A hold of the other direction does not stop
 * what the inverter is told to do, so it is not a reason. Outside the work mode Passive: none.
 *   charge: high cell, pause, rest of Soft charge   discharge: low cell, pause   auto, band: all   standby: none */
uint8_t CE_PassiveReasonBits(void)
{
	const uint8_t chg = SOFAR_BUSY_HI_BYTE_REASON_BAT_CELL_PROTECT_HIGH | SOFAR_BUSY_HI_BYTE_REASON_BAT_PAUSED
	                    | SOFAR_BUSY_HI_BYTE_REASON_BAT_SOFT_REST;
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
		if (g_sysFlags.b2.forcedCharge)
		{
			ret = src ? MB_EX_LOCKED : SOFAR_LO_BYTE_BUSY;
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
			g_passive.ctrlState = PASSIVECTRL_FIXED;
		}
		else
		{
			ret = src ? MB_EX_BAD_VALUE : SOFAR_LO_BYTE_INVALID_DATA;
		}
		break;
	case SOFAR_FN_DISCHARGE:     /* discharge; BUSY while it is not possible, the mode is taken over anyway */
		if (g_invStatus.alerts.dischargeBlocked || g_sysFlags.b2.dischargeBlocked
		    || (CE_BlockReasonBits() & (SOFAR_BUSY_HI_BYTE_REASON_BAT_CELL_PROTECT_LOW
		                                | SOFAR_BUSY_HI_BYTE_REASON_BAT_PAUSED)))   /* CE_MODIFIED: also BUSY while the Community Edition holds this direction */
		{
			ret = src ? MB_EX_LOCKED : SOFAR_LO_BYTE_BUSY;
		}
		g_passive.mode = PASSIVE_MODE_DISCHARGE;
		g_passive.ctrlState = PASSIVECTRL_FIXED;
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
		if (g_invStatus.alerts.chargeBlocked
		    || (CE_BlockReasonBits() & (SOFAR_BUSY_HI_BYTE_REASON_BAT_CELL_PROTECT_HIGH
		                                | SOFAR_BUSY_HI_BYTE_REASON_BAT_PAUSED
		                                | SOFAR_BUSY_HI_BYTE_REASON_BAT_SOFT_REST))
		    || CE_ChgHeldByTemp())   /* CE_MODIFIED: also BUSY while the Community Edition holds this direction (Cell Temp protections: no reason bit, register 0x1278) */
		{
			ret = src ? MB_EX_LOCKED : SOFAR_LO_BYTE_BUSY;
		}
		g_passive.mode = PASSIVE_MODE_CHARGE;
		g_passive.ctrlState = PASSIVECTRL_FIXED;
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
			g_passive.ctrlState = PASSIVECTRL_AUTO;
			g_passive.powerW = 0;
		}
		else if (((value > 0) ? value : -value) < 10000)
		{
			g_passive.autoOffsetW = value;
			g_passive.mode = PASSIVE_MODE_AUTO;
			g_passive.ctrlState = PASSIVECTRL_AUTO;
			g_passive.powerW = 0;
		}
		else
		{
			ret = src ? MB_EX_BAD_VALUE : SOFAR_LO_BYTE_INVALID_DATA;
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
			ret = src ? MB_EX_BAD_VALUE : SOFAR_LO_BYTE_INVALID_DATA;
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
			g_passive.ctrlState = PASSIVECTRL_BAND;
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
			g_passive.ctrlState = PASSIVECTRL_BAND;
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
			g_passive.ctrlState = PASSIVECTRL_BAND;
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
		if ((value >= PASSIVECTRL_FIXED) || (value < 0))
		{
			ret = 3;
		}
		else
		{
			if ((g_passive.ctrlState != PASSIVECTRL_WINDOW) && (value == PASSIVECTRL_WINDOW))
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
			ret = src ? MB_EX_BAD_VALUE : SOFAR_LO_BYTE_INVALID_DATA;
		}
		break;
	default:
		ret = src ? MB_EX_BAD_REG : SOFAR_LO_BYTE_INVALID_DATA;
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
		rec[6] = (uint8_t)(g_sysFlags.b2.forcedCharge + (g_sysFlags.b2.dischargeBlocked << 1) + (g_dspCmdMode << 2));
		InternalLink_SendLocked(DSPVARS_POWER_CMD, rec, 7);
	}
	return ret;
}
