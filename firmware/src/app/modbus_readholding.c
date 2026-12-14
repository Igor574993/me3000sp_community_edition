/* 0x34AE4 - read one holding register of the extended map (0x1200.., 0x1400.., 0x1600) into *val;
 * 2 = illegal data address. Counterpart of Modbus_WriteHoldingReg. */
#include <stdint.h>
#include "me3k_enums.h"
#include "me3k/ce.h"
#include "me3k/energy.h"
#include "me3k/modbus.h"
#include "me3k/ui.h"
#include "me3k/battery.h"
#include "me3k/events.h"
#include "me3k/lcd.h"

uint8_t Modbus_ReadHoldingReg(uint16_t *val, uint16_t reg)
{
	uint8_t r = 0;

	switch (reg) {
	case REG_WORK_MODE:
		*val = g_storageMode;
		break;
	case REG_TIMING_CHG_START:
		*val = TimingCfg_GetValue(0);
		break;
	case REG_TIMING_CHG_END:
		*val = TimingCfg_GetValue(1);
		break;
	case REG_TIMING_DIS_START:
		*val = TimingCfg_GetValue(3);
		break;
	case REG_TIMING_DIS_END:
		*val = TimingCfg_GetValue(4);
		break;
	case REG_TIMING_CHG_POWER:
		*val = TimingCfg_GetValue(2);
		break;
	case REG_TIMING_DIS_POWER:
		*val = TimingCfg_GetValue(5);
		break;
	case REG_TOU_RULE:
		*val = TouEdit_FieldToReg(0);
		break;
	case REG_TOU_START:
		*val = TouEdit_FieldToReg(2);
		break;
	case REG_TOU_END:
		*val = TouEdit_FieldToReg(3);
		break;
	case REG_TOU_SOC:
		*val = TouEdit_FieldToReg(4);
		break;
	case REG_TOU_POWER:
		*val = TouEdit_FieldToReg(5);
		break;
	case REG_TOU_FROM_DATE:
		*val = TouEdit_FieldToReg(6);
		break;
	case REG_TOU_TO_DATE:
		*val = TouEdit_FieldToReg(7);
		break;
	case REG_TOU_WEEKDAYS:
		*val = TouEdit_FieldToReg(8);
		break;
	case REG_TOU_ENABLE:
		*val = TouEdit_FieldToReg(1);
		break;
	case REG_PASSIVE_BAND_OFFSET_HI:
		*val = g_passive.sp106 >> 16;
		break;
	case REG_PASSIVE_BAND_OFFSET_LO:
		*val = g_passive.sp106;
		break;
	case REG_PASSIVE_BAND_MIN_HI:
		*val = g_passive.sp108 >> 16;
		break;
	case REG_PASSIVE_BAND_MIN_LO:
		*val = g_passive.sp108;
		break;
	case REG_PASSIVE_BAND_MAX_HI:
		*val = g_passive.sp10A >> 16;
		break;
	case REG_PASSIVE_BAND_MAX_LO:
		*val = g_passive.sp10A;
		break;
	case REG_PASSIVE_BEFORE_OFFSET_HI:
		*val = g_passive.sp10C >> 16;
		break;
	case REG_PASSIVE_BEFORE_OFFSET_LO:
		*val = g_passive.sp10C;
		break;
	case REG_PASSIVE_BEFORE_MIN_HI:
		*val = g_passive.sp10E >> 16;
		break;
	case REG_PASSIVE_BEFORE_MIN_LO:
		*val = g_passive.sp10E;
		break;
	case REG_PASSIVE_BEFORE_MAX_HI:
		*val = g_passive.sp110 >> 16;
		break;
	case REG_PASSIVE_BEFORE_MAX_LO:
		*val = g_passive.sp110;
		break;
	case REG_PASSIVE_DURING_OFFSET_HI:
		*val = g_passive.sp112 >> 16;
		break;
	case REG_PASSIVE_DURING_OFFSET_LO:
		*val = g_passive.sp112;
		break;
	case REG_PASSIVE_DURING_MIN_HI:
		*val = g_passive.sp114 >> 16;
		break;
	case REG_PASSIVE_DURING_MIN_LO:
		*val = g_passive.sp114;
		break;
	case REG_PASSIVE_DURING_MAX_HI:
		*val = g_passive.sp116 >> 16;
		break;
	case REG_PASSIVE_DURING_MAX_LO:
		*val = g_passive.sp116;
		break;
	case REG_PASSIVE_WINDOW_START_HI:
		*val = (uint32_t)g_passive.sp118 >> 16;
		break;
	case REG_PASSIVE_WINDOW_START_LO:
		*val = (uint32_t)g_passive.sp118;
		break;
	case REG_PASSIVE_WINDOW_LENGTH_HI:
		*val = (uint32_t)g_passive.sp11A >> 16;
		break;
	case REG_PASSIVE_WINDOW_LENGTH_LO:
		*val = (uint32_t)g_passive.sp11A;
		break;
	case REG_PASSIVE_CTRL_STATE:
		*val = g_passive.ctrlState;
		break;
	case REG_EPS_MODE:
		*val = g_epsMode;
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
		*val = g_logicIf;
		break;
	case REG_CT_DIRECTION:
		*val = g_ctDirection;
		break;
	case REG_CT_CALIB:
		*val = g_ctCalib;
		break;
	case REG_ENERGY_CALIB_FIRST:
	case REG_ENERGY_CALIB_FIRST + 1:
	case REG_ENERGY_CALIB_FIRST + 2:
	case REG_ENERGY_CALIB_FIRST + 3:
	case REG_ENERGY_CALIB_FIRST + 4:
	case REG_ENERGY_CALIB_FIRST + 5:
	case REG_ENERGY_CALIB_FIRST + 6:
	case REG_ENERGY_CALIB_FIRST + 7:
		*val = g_energyCalib[reg - REG_ENERGY_CALIB_FIRST];
		break;
	case REG_FORCE_CHG_EN:
		*val = g_forceChargeEn;
		break;
	case REG_FORCE_CHG_START:
		*val = g_forceChargeTimeEe.start;
		break;
	case REG_FORCE_CHG_END:
		*val = g_forceChargeTimeEe.end;
		break;
	case REG_SCREEN_SETUP:
		*val = g_lcdPanelType;
		break;
	case 0x1400:
	case 0x1401:
		*val = g_mbInfoRegs[0x256 - 0x200];
		break;
	case REG_BMS_DIS_LIMIT:
		*val = g_bmsDischgLimitActive;
		break;
	case REG_BMS_CHG_LIMIT:
		*val = g_bmsChgLimitActive;
		break;
	case REG_REACTIVE_MODE:
		break;
	default:
		r = CE_ReadHoldingReg(val, reg);   /* CE_MODIFIED: the Community Edition's registers 0x1270..0x128F and the per-module data 0x1300.., else 2 */
		break;
	}
	return r;
}
