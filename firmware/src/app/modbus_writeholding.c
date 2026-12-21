/* 0x35FE8 - write one holding register of the extended map (FC 0x06 / 0x10): 0 ok, 2 illegal
 * address (also: the low half of a 32-bit passive set-point without its high half just
 * before), 3 illegal value, 4 DSP refused, 7 locked (0x1200..0x1210 while the Work Mode menu is open, g_sysFlags.b3.inWorkMode),
 * 8 bad value. Counterpart of Modbus_ReadHoldingReg. */
#include <stdint.h>
#include "me3k_enums.h"
#include "me3k/battery.h"
#include "me3k/ce.h"
#include "me3k/dsplink.h"
#include "me3k/energy.h"
#include "me3k/modbus.h"
#include "me3k/settings.h"
#include "me3k/ui.h"
#include "me3k/as_built.h"
#include "me3k/events.h"
#include "me3k/sys_flags.h"
#include "me3k/system.h"
#include "me3k/os.h"
ME3K_AS_BUILT(uint8_t, TouEdit_SplitValue_u16, TouEdit_SplitValue, (uint8_t f, uint16_t v));   /* defined with an int16_t v; see me3k/as_built.h */

/* CE_MODIFIED: under the lock (DspCmdQueue_Run in Task08 takes them; Task07, Task09 and Task10 add).
 * Full at 19: the new command is dropped (written to the unused e[19]), as Sofar's. */
#define QUEUE_PUSH(q, x) \
	do { \
		OS_ENTER_CRITICAL(); \
		(q).e[(q).count] = (x); \
		if ((q).count < 19) \
			(q).count++; \
		OS_EXIT_CRITICAL(); \
	} while (0)

uint8_t Modbus_WriteHoldingReg(uint16_t reg, uint16_t val)
{
	DspCmd_t cmd;
	uint32_t t;
	uint8_t r = 0;

	if (reg >= REG_WORK_MODE && reg <= REG_MENU_LOCK_LAST && g_sysFlags.b3.inWorkMode)
		return MB_EX_LOCKED;
	switch (reg) {
	case REG_REMOTE_SWITCH:
		if (val == LOGICIF_RUN || val == LOGICIF_STOP) {
			t = (uint8_t)val;
			ILink_SetRemoteSwitchLocked((uint8_t *)&t);
		} else {
			r = MB_EX_BAD_VALUE;
		}
		break;
	case REG_WORK_MODE:
		if (WorkMode_Allowed((uint8_t)val)) {
			r = MB_EX_BAD_VALUE;
		} else {
			cmd.cmd = reg;
			cmd.val = val;
			QUEUE_PUSH(g_dspCmdQueue, cmd);
		}
		break;
	case REG_TIMING_CHG_START:
		if (TouEdit_SplitValue_u16(0, val))
			r = MB_EX_BAD_VALUE;
		break;
	case REG_TIMING_CHG_END:
		if (TouEdit_SplitValue_u16(1, val))
			r = MB_EX_BAD_VALUE;
		break;
	case REG_TIMING_DIS_START:
		if (TouEdit_SplitValue_u16(3, val))
			r = MB_EX_BAD_VALUE;
		break;
	case REG_TIMING_DIS_END:
		if (TouEdit_SplitValue_u16(4, val))
			r = MB_EX_BAD_VALUE;
		break;
	case REG_TIMING_CHG_POWER:
		if (TouEdit_SplitValue_u16(2, val))
			r = MB_EX_BAD_VALUE;
		break;
	case REG_TIMING_DIS_POWER:
		if (TouEdit_SplitValue_u16(5, val))
			r = MB_EX_BAD_VALUE;
		break;
	case REG_TOU_RULE:
		if (TouEdit_WriteReg(0, val))
			r = MB_EX_BAD_VALUE;
		break;
	case REG_TOU_START:
		if (TouEdit_WriteReg(2, val))
			r = MB_EX_BAD_VALUE;
		break;
	case REG_TOU_END:
		if (TouEdit_WriteReg(3, val))
			r = MB_EX_BAD_VALUE;
		break;
	case REG_TOU_SOC:
		if (TouEdit_WriteReg(4, val))
			r = MB_EX_BAD_VALUE;
		break;
	case REG_TOU_POWER:
		if (TouEdit_WriteReg(5, val))
			r = MB_EX_BAD_VALUE;
		break;
	case REG_TOU_FROM_DATE:
		if (TouEdit_WriteReg(6, val))
			r = MB_EX_BAD_VALUE;
		break;
	case REG_TOU_TO_DATE:
		if (TouEdit_WriteReg(7, val))
			r = MB_EX_BAD_VALUE;
		break;
	case REG_TOU_WEEKDAYS:
		if (TouEdit_WriteReg(8, val))
			r = MB_EX_BAD_VALUE;
		break;
	case REG_TOU_ENABLE:
		if (TouEdit_WriteReg(1, val))
			r = MB_EX_BAD_VALUE;
		break;
	case REG_PASSIVE_HEARTBEAT:
		r = Sofar_ExecPassiveCmd(SOFAR_FN_HEARTBEAT, (int16_t)val, 1);
		break;
	case REG_PASSIVE_STANDBY:
		r = Sofar_ExecPassiveCmd(SOFAR_FN_STANDBY, (int16_t)val, 1);
		break;
	case REG_PASSIVE_DISCHARGE:
		r = Sofar_ExecPassiveCmd(SOFAR_FN_DISCHARGE, (int16_t)val, 1);
		break;
	case REG_PASSIVE_CHARGE:
		r = Sofar_ExecPassiveCmd(SOFAR_FN_CHARGE, (int16_t)val, 1);
		break;
	case REG_PASSIVE_AUTO:
		r = Sofar_ExecPassiveCmd(SOFAR_FN_AUTO, (int16_t)val, 1);
		break;
	case REG_PASSIVE_REMOTE_TIMEOUT:
		r = Sofar_ExecPassiveCmd(SOFAR_FN_REMOTE_TIMEOUT, (int16_t)val, 1);
		break;
	case REG_BATTERY_TYPE:
		if (BatType_Set(val))
			r = MB_EX_BAD_VALUE;
		else if (BatSet_SendToDsp())
			r = MB_EX_DSP_REFUSED;
		break;
	case REG_PASSIVE_BAND_OFFSET_HI:
		r = Sofar_ExecPassiveCmd(SOFAR_FN_BAND_OFFSET_HI, (int16_t)val, 1);
		break;
	case REG_PASSIVE_BAND_OFFSET_LO:
		if (reg - 1 != g_mbLastWriteReg)
			r = MB_EX_BAD_REG;
		else
			r = Sofar_ExecPassiveCmd(SOFAR_FN_BAND_OFFSET_LO, (int16_t)val, 1);
		break;
	case REG_PASSIVE_BAND_MIN_HI:
		r = Sofar_ExecPassiveCmd(SOFAR_FN_BAND_MIN_HI, (int16_t)val, 1);
		break;
	case REG_PASSIVE_BAND_MIN_LO:
		if (reg - 1 != g_mbLastWriteReg)
			r = MB_EX_BAD_REG;
		else
			r = Sofar_ExecPassiveCmd(SOFAR_FN_BAND_MIN_LO, (int16_t)val, 1);
		break;
	case REG_PASSIVE_BAND_MAX_HI:
		r = Sofar_ExecPassiveCmd(SOFAR_FN_BAND_MAX_HI, (int16_t)val, 1);
		break;
	case REG_PASSIVE_BAND_MAX_LO:
		if (reg - 1 != g_mbLastWriteReg)
			r = MB_EX_BAD_REG;
		else
			r = Sofar_ExecPassiveCmd(SOFAR_FN_BAND_MAX_LO, (int16_t)val, 1);
		break;
	case REG_PASSIVE_BEFORE_OFFSET_HI:
		r = Sofar_ExecPassiveCmd(SOFAR_FN_BEFORE_OFFSET_HI, (int16_t)val, 1);
		break;
	case REG_PASSIVE_BEFORE_OFFSET_LO:
		if (reg - 1 != g_mbLastWriteReg)
			r = MB_EX_BAD_REG;
		else
			r = Sofar_ExecPassiveCmd(SOFAR_FN_BEFORE_OFFSET_LO, (int16_t)val, 1);
		break;
	case REG_PASSIVE_BEFORE_MIN_HI:
		r = Sofar_ExecPassiveCmd(SOFAR_FN_BEFORE_MIN_HI, (int16_t)val, 1);
		break;
	case REG_PASSIVE_BEFORE_MIN_LO:
		if (reg - 1 != g_mbLastWriteReg)
			r = MB_EX_BAD_REG;
		else
			r = Sofar_ExecPassiveCmd(SOFAR_FN_BEFORE_MIN_LO, (int16_t)val, 1);
		break;
	case REG_PASSIVE_BEFORE_MAX_HI:
		r = Sofar_ExecPassiveCmd(SOFAR_FN_BEFORE_MAX_HI, (int16_t)val, 1);
		break;
	case REG_PASSIVE_BEFORE_MAX_LO:
		if (reg - 1 != g_mbLastWriteReg)
			r = MB_EX_BAD_REG;
		else
			r = Sofar_ExecPassiveCmd(SOFAR_FN_BEFORE_MAX_LO, (int16_t)val, 1);
		break;
	case REG_PASSIVE_DURING_OFFSET_HI:
		r = Sofar_ExecPassiveCmd(SOFAR_FN_DURING_OFFSET_HI, (int16_t)val, 1);
		break;
	case REG_PASSIVE_DURING_OFFSET_LO:
		if (reg - 1 != g_mbLastWriteReg)
			r = MB_EX_BAD_REG;
		else
			r = Sofar_ExecPassiveCmd(SOFAR_FN_DURING_OFFSET_LO, (int16_t)val, 1);
		break;
	case REG_PASSIVE_DURING_MIN_HI:
		r = Sofar_ExecPassiveCmd(SOFAR_FN_DURING_MIN_HI, (int16_t)val, 1);
		break;
	case REG_PASSIVE_DURING_MIN_LO:
		if (reg - 1 != g_mbLastWriteReg)
			r = MB_EX_BAD_REG;
		else
			r = Sofar_ExecPassiveCmd(SOFAR_FN_DURING_MIN_LO, (int16_t)val, 1);
		break;
	case REG_PASSIVE_DURING_MAX_HI:
		r = Sofar_ExecPassiveCmd(SOFAR_FN_DURING_MAX_HI, (int16_t)val, 1);
		break;
	case REG_PASSIVE_DURING_MAX_LO:
		if (reg - 1 != g_mbLastWriteReg)
			r = MB_EX_BAD_REG;
		else
			r = Sofar_ExecPassiveCmd(SOFAR_FN_DURING_MAX_LO, (int16_t)val, 1);
		break;
	case REG_PASSIVE_WINDOW_START_HI:
		r = Sofar_ExecPassiveCmd(SOFAR_FN_WINDOW_START_HI, (int16_t)val, 1);
		break;
	case REG_PASSIVE_WINDOW_START_LO:
		if (reg - 1 != g_mbLastWriteReg)
			r = MB_EX_BAD_REG;
		else
			r = Sofar_ExecPassiveCmd(SOFAR_FN_WINDOW_START_LO, (int16_t)val, 1);
		break;
	case REG_PASSIVE_WINDOW_LENGTH_HI:
		r = Sofar_ExecPassiveCmd(SOFAR_FN_WINDOW_LENGTH_HI, (int16_t)val, 1);
		break;
	case REG_PASSIVE_WINDOW_LENGTH_LO:
		if (reg - 1 != g_mbLastWriteReg)
			r = MB_EX_BAD_REG;
		else
			r = Sofar_ExecPassiveCmd(SOFAR_FN_WINDOW_LENGTH_LO, (int16_t)val, 1);
		break;
	case REG_PASSIVE_CTRL_STATE:
		r = Sofar_ExecPassiveCmd(SOFAR_FN_CTRL_STATE, (int16_t)val, 1);
		break;
	case REG_EPS_MODE:
		if (val == SETTING_ON || val == SETTING_OFF) {
			g_epsMode = val;
			EpsMode_Save();
		} else {
			r = MB_EX_BAD_VALUE;
		}
		break;
	case 0x1241:
		break;
	case 0x1242:
		break;
	case 0x1243:
		break;
	case 0x1244:
		break;
	case 0x1245:
		break;
	case REG_LOGIC_IF:
		if (val == SETTING_ON || val == SETTING_OFF) {
			g_logicIf = val;
			LogicIf_Save();
		} else {
			r = MB_EX_BAD_VALUE;
		}
		break;
	case REG_CT_DIRECTION:
		if (val == 0 || val == 1) {
			g_ctDirection = val;
			CtDirection_Save();
		} else {
			r = MB_EX_BAD_VALUE;
		}
		break;
	case REG_CT_CALIB:
		if ((int16_t)val <= 300 && (int16_t)val >= -300) {
			g_ctCalib = (int16_t)val;
			CtCalib_Save();
		} else {
			r = MB_EX_BAD_VALUE;
		}
		break;
	case REG_ENERGY_CALIB_FIRST:
	case REG_ENERGY_CALIB_FIRST + 1:
	case REG_ENERGY_CALIB_FIRST + 2:
	case REG_ENERGY_CALIB_FIRST + 3:
	case REG_ENERGY_CALIB_FIRST + 4:
	case REG_ENERGY_CALIB_FIRST + 5:
	case REG_ENERGY_CALIB_FIRST + 6:
	case REG_ENERGY_CALIB_FIRST + 7:
		if (val >= ENERGY_CALIB_MIN && val <= ENERGY_CALIB_MAX) {
			g_energyCalib[reg - REG_ENERGY_CALIB_FIRST] = val;
			EnergyCalib_Save();
		} else {
			r = MB_EX_BAD_VALUE;
		}
		break;
	case REG_FORCE_CHG_EN:
		if (val == SETTING_ON || val == SETTING_OFF) {
			g_forceChargeEn = val;
			ForceChargeEn_Save();
		} else {
			r = MB_EX_BAD_VALUE;
		}
		break;
	case REG_FORCE_CHG_START:
		if ((val >> 8) > 23 || (uint8_t)val > 59)
			r = MB_EX_BAD_VALUE;
		else
			g_forceChargeTimeEe.start = val;
		break;
	case REG_FORCE_CHG_END:
		if ((val >> 8) > 23 || (uint8_t)val > 59)
			r = MB_EX_BAD_VALUE;
		else
			g_forceChargeTimeEe.end = val;
		break;
	case REG_REACTIVE_MODE:
		cmd.cmd = reg;
		cmd.val = val;
		QUEUE_PUSH(g_dspCmdQueue, cmd);
		break;
	case REG_REACTIVE_POWER: {
		int16_t v = val;
		if (v > 1450 || v < -1450) {
			r = MB_EX_BAD_VALUE;
		} else {
			cmd.cmd = reg;
			cmd.val = val;
			QUEUE_PUSH(g_dspCmdQueue, cmd);
		}
		break;
	}
	case REG_COUNTRY_INVALID:
		if (val != 0) {
			r = MB_EX_BAD_VALUE;
		} else {
			SYSF_B2_SET(SYSF_B2_IN_WIZARD, 0);   /* CE_MODIFIED: locked */
			CountryValid_Save();
		}
		break;
	case REG_FW_UPDATE_TARGET:
		if (!CE_Wifi_UpdateAllowed())   /* CE_MODIFIED: Updates by Wi-Fi off (the default): refused, nothing stored */
			r = MB_EX_LOCKED;
		else if (val != FWUPD_ARM && val != FWUPD_DSP_M && val != FWUPD_DSP_S)
			r = MB_EX_LOCKED;
		else
			g_fwUpdateReq.mode = val;
		break;
	case REG_FW_UPDATE_START:
		if (!CE_Wifi_UpdateAllowed()) {   /* CE_MODIFIED: Updates by Wi-Fi off: refused, no update */
			r = MB_EX_LOCKED;
		} else if (reg - 1 != g_mbLastWriteReg) {
			r = MB_EX_BAD_REG;
		} else if (val != FWUPD_BAUD_9600 && val != 0) {
			r = MB_EX_BAD_FW_VALUE;
		} else {
			g_fwUpdateReq.baud = 100 * val;
			g_fwUpdatePending = 1;
		}
		break;
	default:
		r = CE_WriteHoldingReg(reg, val);   /* CE_MODIFIED: the Timing registers of the Community Edition's block and 0x1300 (read the modules), else 2 */
		break;
	}
	if (r)
		g_mbLastWriteReg = 0xFFFF;
	else
		g_mbLastWriteReg = reg;
	return r;
}
