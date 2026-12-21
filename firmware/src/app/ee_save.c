/* Setting save functions (0x49800..0x4ADFF, partly): every setting is written to its EEPROM slot
 * A and to the mirror A + 0x4000. docs\eeprom.md / docs\eeprom_map.md list the slots. */
#include <stdint.h>
#include "me3k/battery.h"
#include "me3k/eeprom.h"
#include "me3k/energy.h"
#include "me3k/modbus.h"
#include "me3k/settings.h"
#include "me3k/autotest.h"
#include "me3k/events.h"
#include "me3k/system.h"
#include "me3k/ui.h"
#include "me3k/bms.h"

/* plain copy */
#define EE_SAVE(name, var, addr, len) \
void name(void) \
{ \
	Eeprom_Write(&(var), (addr), (len)); \
	Eeprom_Write(&(var), (addr) + EE_MIRROR, (len)); \
}

/* uint16_t through a little-endian byte buffer */
#define EE_SAVE16(name, var, addr) \
void name(void) \
{ \
	uint8_t b[2]; \
	b[0] = (var); \
	b[1] = (var) >> 8; \
	Eeprom_Write(b, (addr), 2); \
	Eeprom_Write(b, (addr) + EE_MIRROR, 2); \
}

/* uint16_t whose variable is unsigned int-like: the shift is LSRS */
#define EE_SAVE16U(name, var, addr) \
void name(void) \
{ \
	uint8_t b[2]; \
	b[0] = (var); \
	b[1] = (unsigned)(var) >> 8; \
	Eeprom_Write(b, (addr), 2); \
	Eeprom_Write(b, (addr) + EE_MIRROR, 2); \
}

/* g_pccCfg field: count the write, then save */
#define EE_SAVE_PCC(name, off, addr) \
void name(void) \
{ \
	g_pccCfg.writes++; \
	Eeprom_Write((uint8_t *)&g_pccCfg + (off), (addr), 1); \
	Eeprom_Write((uint8_t *)&g_pccCfg + (off), (addr) + EE_MIRROR, 1); \
}

EE_SAVE(ForceChargeState_Save, g_forceChargeTimers, EE_FORCE_CHG_TIMERS, 6)
EE_SAVE16U(CtCalib_Save, *(const uint16_t *)&g_ctCalib, EE_CT_CALIB)   /* the word as it is saved */
EE_SAVE(CtDirection_Save, g_ctDirection, EE_CT_DIRECTION, 1)
EE_SAVE(CountryCode_Save, g_countryCode, EE_COUNTRY, 1)
EE_SAVE(LogicIf_Save, g_logicIf, EE_LOGIC_IF, 1)
EE_SAVE16(EpsChangeoverTime_Save, g_epsChangeoverTime, EE_EPS_CHANGEOVER)
EE_SAVE(EpsMode_Save, g_epsMode, EE_EPS_MODE, 1)
EE_SAVE(SofarFc44Value_Save, g_sofarFc44Value, EE_FC44, 1)
EE_SAVE(EnergyCalib_Save, g_energyCalib, EE_ENERGY_CALIB, 8)
EE_SAVE(ForceChargeEn_Save, g_forceChargeEn, EE_FORCE_CHG_EN, 1)
EE_SAVE_PCC(Pcc_Save49, 0x49, EE_PCC_49)
EE_SAVE_PCC(Pcc_SaveDeviceType, 0x07, EE_PCC_DEVICE_TYPE)
EE_SAVE_PCC(Pcc_SaveFlags, 0x00, EE_PCC_FLAGS)
EE_SAVE_PCC(Pcc_Save01, 0x01, EE_PCC_01)
EE_SAVE_PCC(Pcc_Save02, 0x02, EE_PCC_02)
EE_SAVE_PCC(Pcc_SaveResetCount, 0x2C, EE_PCC_RESET_COUNT)
EE_SAVE_PCC(Pcc_Save0F, 0x0F, EE_PCC_0F)
EE_SAVE_PCC(Pcc_SaveState, 0x0A, EE_PCC_STATE)
EE_SAVE_PCC(Pcc_SaveImportLimit, 0x04, EE_PCC_IMPORT_LIMIT)
EE_SAVE_PCC(Pcc_SaveLimitTime, 0x05, EE_PCC_LIMIT_TIME)
EE_SAVE_PCC(Pcc_SaveExportLimit, 0x03, EE_PCC_EXPORT_LIMIT)
EE_SAVE_PCC(Pcc_SaveProtectTime, 0x06, EE_PCC_PROTECT_TIME)
EE_SAVE16(SofarFc47Value_Save, g_sofarFc47Value, EE_FC47)
EE_SAVE(ModbusAddr_Save, g_modbusAddr, EE_MODBUS_ADDR, 1)
EE_SAVE16(PfTime_Save, g_pfTime, EE_PF_TIME)
EE_SAVE16(CtpvScale_Save, g_ctpvScale, EE_CTPV_SCALE)
EE_SAVE(PassiveCmd104_Save, g_cmd104Value, EE_PASSIVE_104, 2)
EE_SAVE(QvTime_Save, g_qvTime, EE_QV_TIME, 1)
EE_SAVE(SofarFc36Value_Save, g_sofarFc36Value, EE_FC36, 1)
EE_SAVE(Rs485Cfg_Save, g_rs485Cfg, EE_RS485_CFG, 12)
EE_SAVE(WizardDone_Save, g_wizardDone, EE_WIZARD_DONE, 1)
EE_SAVE(PeakShave_Save, g_peakShave, EE_PEAK_SHAVE, 4)
EE_SAVE(DailyRestartDone_Save, g_dailyRestartDone, EE_DAILY_RESTART, 1)
EE_SAVE(ForceChargeDue_Save, g_forceChargeDue, EE_FORCE_CHG_DUE, 1)
EE_SAVE(SofarFc46Value_Save, g_sofarFc46Value, EE_FC46, 1)
EE_SAVE(Language_Save, g_language, EE_LANGUAGE, 1)
EE_SAVE16(AutoTestCount_Save, g_autoTestCount, EE_AUTOTEST_COUNT)       /* 0x1AA50 */

/* country code valid marker */
void CountryValid_Save(void)
{
	g_countryValid = COUNTRY_VALID;
	Eeprom_Write(&g_countryValid, EE_COUNTRY_VALID, 1);
	Eeprom_Write(&g_countryValid, EE_COUNTRY_VALID + EE_MIRROR, 1);
}

/* write-if-changed uint16_t save: read the slot; write both copies if unreadable or different */

#define EE_SAVE16_IFCHANGED(name, var, addr, init) \
void name(void) \
{ \
	uint8_t b[2] init; \
	if (Eeprom_Read(b, (addr), 2)) { \
		if (Eeprom_Read(b, (addr) + EE_MIRROR, 2)) { \
			b[0] = (var); \
			b[1] = (var) >> 8; \
			Eeprom_Write(b, (addr), 2); \
			Eeprom_Write(b, (addr) + EE_MIRROR, 2); \
			return; \
		} \
	} \
	if ((b[0] | (b[1] << 8)) != (var)) { \
		b[0] = (var); \
		b[1] = (var) >> 8; \
		Eeprom_Write(b, (addr), 2); \
		Eeprom_Write(b, (addr) + EE_MIRROR, 2); \
	} \
}

#define INIT_FFFF = { 0xFF, 0xFF }
EE_SAVE16_IFCHANGED(BatType_Save, g_bms.type, EE_BAT_TYPE, INIT_FFFF)
EE_SAVE16_IFCHANGED(AhChoice_Save, g_bms.ahChoice.w, EE_AH_CHOICE, )

/* g_pccCfg time stamps: 8 records of 7 bytes (+0x10 + 7n); bytes 6,5,4,2,1,0 are saved
 * (byte 3, the weekday, is not) to EEPROM a..a+5 */
#define PCC_W(off, addr) \
	Eeprom_Write((uint8_t *)&g_pccCfg + (off), (addr), 1); \
	Eeprom_Write((uint8_t *)&g_pccCfg + (off), (addr) + EE_MIRROR, 1)

#define EE_SAVE_PCC_TIME(name, rec, addr, last) \
void name(void) \
{ \
	g_pccCfg.writes++; \
	PCC_W((rec) + 6, (addr)); \
	PCC_W((rec) + 5, (addr) + 1); \
	PCC_W((rec) + 4, (addr) + 2); \
	PCC_W((rec) + 2, (addr) + 3); \
	PCC_W((rec) + 1, (addr) + 4); \
	PCC_W((rec) + 0, (last)); \
}

EE_SAVE_PCC_TIME(Pcc_SaveTime0, 0x10, EE_PCC_TIME0, EE_PCC_TIME0 + 5)
EE_SAVE_PCC_TIME(Pcc_SaveTime1, 0x17, EE_PCC_TIME1, EE_PCC_TIME1 + 5)
EE_SAVE_PCC_TIME(Pcc_SaveTime2, 0x1E, EE_PCC_TIME2, EE_PCC_TIME2 + 5)
EE_SAVE_PCC_TIME(Pcc_SaveTime3, 0x25, EE_PCC_TIME3, EE_PCC_TIME3 + 5)
EE_SAVE_PCC_TIME(Pcc_SaveTime4, 0x2C + 1, EE_PCC_TIME4, EE_PCC_TIME4 + 5)
EE_SAVE_PCC_TIME(Pcc_SaveTime5, 0x34, EE_PCC_TIME5, EE_PCC_TIME3 + 1)          /* slip: last byte to 0x13E1, not 0x13F1 */
EE_SAVE_PCC_TIME(Pcc_SaveTime6, 0x3B, EE_PCC_TIME6, EE_PCC_TIME6 + 5)
EE_SAVE_PCC_TIME(Pcc_SaveTime7, 0x42, EE_PCC_TIME7, EE_PCC_TIME7 + 5)

/* 0x24B60 */
EE_SAVE_PCC(PccCfg_Save, 0x50, EE_PCC_VALID)
/* 0x537A4: clone of CountryValid_Save (tools/clonegen.py) */
void CountryValid_Save2(void)
{
	g_countryValid = COUNTRY_CLEARED;
	Eeprom_Write(&g_countryValid, EE_COUNTRY_VALID, 1);
	Eeprom_Write(&g_countryValid, EE_COUNTRY_VALID + EE_MIRROR, 1);
}
