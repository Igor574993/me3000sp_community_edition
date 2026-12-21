/* Setting load functions (0x3D000..0x41BFF, partly): read slot A; if the value is out of range read
 * the mirror A + 0x4000; if that is bad too, store the default and save it. */
#include <stdint.h>
#include <string.h>
#include "me3k_enums.h"
#include "me3k/battery.h"
#include "me3k/eeprom.h"
#include "me3k/energy.h"
#include "me3k/modbus.h"
#include "me3k/settings.h"
#include "me3k/events.h"
#include "me3k/system.h"
#include "me3k/ui.h"
#include "me3k/bms.h"
#include "me3k/clock.h"

#define EE_LOAD_MAX(name, var, addr, max, def, save) \
void name(void) \
{ \
	Eeprom_Read(&(var), (addr), sizeof(var)); \
	if ((var) > (max)) { \
		Eeprom_Read(&(var), (addr) + EE_MIRROR, sizeof(var)); \
		if ((var) > (max)) { \
			(var) = (def); \
			save(); \
		} \
	} \
}

#define EE_LOAD_GE(name, var, addr, lim, def, save) \
void name(void) \
{ \
	Eeprom_Read(&(var), (addr), sizeof(var)); \
	if ((var) >= (lim)) { \
		Eeprom_Read(&(var), (addr) + EE_MIRROR, sizeof(var)); \
		if ((var) >= (lim)) { \
			(var) = (def); \
			save(); \
		} \
	} \
}

EE_LOAD_MAX(CountryCode_Load, g_countryCode, EE_COUNTRY, COUNTRY_LAST, COUNTRY_GERMANY_VDE4105, CountryCode_Save)
EE_LOAD_MAX(ModbusAddr_Load, g_modbusAddr, EE_MODBUS_ADDR, 99, 1, ModbusAddr_Save)
EE_LOAD_MAX(SofarFc46Value_Load, g_sofarFc46Value, EE_FC46, 7, 0, SofarFc46Value_Save)
EE_LOAD_GE(Language_Load, g_language, EE_LANGUAGE, LANG_COUNT, LANG_ENGLISH, Language_Save)
/* the original saves the default with ModbusAddr_Save (copy-paste slip) */
EE_LOAD_MAX(Bms26_Load, g_bms.b26, EE_BMS26, 31, 1, ModbusAddr_Save)

/* general form: bad = test on the value just read, fail = what to do when both copies are bad */
#define EE_LOAD(name, var, addr, bad, fail) \
void name(void) \
{ \
	Eeprom_Read(&(var), (addr), sizeof(var)); \
	if (bad) { \
		Eeprom_Read(&(var), (addr) + EE_MIRROR, sizeof(var)); \
		if (bad) { \
			fail; \
		} \
	} \
}

/* by the Eeprom_Read result */
#define EE_LOAD_RC(name, var, addr, fail) \
void name(void) \
{ \
	if (Eeprom_Read(&(var), (addr), sizeof(var))) { \
		if (Eeprom_Read(&(var), (addr) + EE_MIRROR, sizeof(var))) { \
			fail; \
		} \
	} \
}

EE_LOAD(CtDirection_Load, g_ctDirection, EE_CT_DIRECTION, g_ctDirection > 1, (g_ctDirection = 0, CtDirection_Save()))
EE_LOAD(LogicIf_Load, g_logicIf, EE_LOGIC_IF, g_logicIf != SETTING_ON && g_logicIf != SETTING_OFF, (g_logicIf = SETTING_OFF, LogicIf_Save()))
EE_LOAD(EpsMode_Load, g_epsMode, EE_EPS_MODE, g_epsMode != SETTING_ON && g_epsMode != SETTING_OFF, EpsMode_Default())
EE_LOAD(SofarFc44Value_Load, g_sofarFc44Value, EE_FC44, g_sofarFc44Value > 15 || g_sofarFc44Value < 10, (g_sofarFc44Value = 10, SofarFc44Value_Save()))
EE_LOAD(ForceChargeEn_Load, g_forceChargeEn, EE_FORCE_CHG_EN, g_forceChargeEn != SETTING_ON && g_forceChargeEn != SETTING_OFF, ForceChargeEn_Default())
EE_LOAD(QvTime_Load, g_qvTime, EE_QV_TIME, g_qvTime > 30, QvTime_Default())
EE_LOAD(WizardDone_Load, g_wizardDone, EE_WIZARD_DONE, g_wizardDone != 0 && g_wizardDone != WIZARD_DONE, (g_wizardDone = 0, WizardDone_Save()))
EE_LOAD(DailyRestartDone_Load, g_dailyRestartDone, EE_DAILY_RESTART, g_dailyRestartDone > 1, (g_dailyRestartDone = 1, DailyRestartDone_Save()))
EE_LOAD(ForceChargeDue_Load, g_forceChargeDue, EE_FORCE_CHG_DUE, g_forceChargeDue != 0 && g_forceChargeDue != 1, ForceChargeDue_Default())
EE_LOAD_RC(Ee_Load16, g_versionEe16, EE_VERSION, Ee16_Default())
EE_LOAD_RC(Cmd104Value_Load, g_cmd104Value, EE_PASSIVE_104, Cmd104Value_Default())

/* uint16_t from a little-endian buffer; default on read error or when > max */
#define EE_LOAD16(name, var, addr, max, fail) \
void name(void) \
{ \
	uint8_t b[2]; \
	if (Eeprom_Read(b, (addr), 2)) { \
		if (Eeprom_Read(b, (addr) + EE_MIRROR, 2)) { \
			fail; \
			return; \
		} \
	} \
	(var) = b[0] | (b[1] << 8); \
	if ((var) > (max)) { \
		fail; \
	} \
}

EE_LOAD16(EpsChangeoverTime_Load, g_epsChangeoverTime, EE_EPS_CHANGEOVER, 600, (g_epsChangeoverTime = 5, EpsChangeoverTime_Save()))
EE_LOAD16(PfTime_Load, g_pfTime, EE_PF_TIME, 1000, PfTime_Default())

#define EE_LOAD16_2(name, var, addr, max, failRead, failRange) \
void name(void) \
{ \
	uint8_t b[2]; \
	if (Eeprom_Read(b, (addr), 2)) { \
		if (Eeprom_Read(b, (addr) + EE_MIRROR, 2)) { \
			failRead; \
			return; \
		} \
	} \
	(var) = b[0] | (b[1] << 8); \
	if ((var) > (max)) { \
		failRange; \
	} \
}

EE_LOAD16_2(BatType_Load, g_bms.type, EE_BAT_TYPE, BATTYPE_COUNT - 1, BatType_Default(), (g_bms.type = BATTYPE_DEFAULT, BatType_Save()))
EE_LOAD16_2(AhChoice_Load, g_bms.ahChoice.w, EE_AH_CHOICE, AHCHOICE_LAST, AhChoice_Default(), (g_bms.ahChoice.w = AHCHOICE_50AH, AhChoice_Save()))
/* ---- Pcc_LoadAll (0x3E520): load g_pccCfg from EEPROM 0x13BD..0x13FE ---- */

#define PCC_LOAD(field, addr, bad, def, save) \
	Eeprom_Read(&g_pccCfg.field, (addr), 1); \
	if (bad) { \
		Eeprom_Read(&g_pccCfg.field, (addr) + EE_MIRROR, 1); \
		if (bad) { \
			g_pccCfg.field = (def); \
			save(); \
		} \
	}

#define PCC_RD(byte, addr) \
	Eeprom_Read(&(byte), (addr), 1); \
	Eeprom_Read(&(byte), (addr) + EE_MIRROR, 1)

#define PCC_RD_TIME(rec, addr, last) \
	PCC_RD(g_pccCfg.rec.year, (addr)); \
	PCC_RD(g_pccCfg.rec.month, (addr) + 1); \
	PCC_RD(g_pccCfg.rec.day, (addr) + 2); \
	PCC_RD(g_pccCfg.rec.hour, (addr) + 3); \
	PCC_RD(g_pccCfg.rec.min, (addr) + 4); \
	PCC_RD(g_pccCfg.rec.sec, (last))

void Pcc_LoadAll(void)
{
	PCC_LOAD(valid, EE_PCC_VALID, g_pccCfg.valid != PCCCFG_VALID, PCCCFG_VALID, Pcc_SaveAll)
	PCC_LOAD(flags.byte, EE_PCC_FLAGS, g_pccCfg.flags.byte > 0x3F, 0, Pcc_SaveFlags)
	PCC_LOAD(deviceType, EE_PCC_DEVICE_TYPE, g_pccCfg.deviceType > 1, 0, Pcc_SaveDeviceType)
	PCC_LOAD(exportLimit, EE_PCC_EXPORT_LIMIT, g_pccCfg.exportLimit > 100, 100, Pcc_SaveExportLimit)
	PCC_LOAD(importLimit, EE_PCC_IMPORT_LIMIT, g_pccCfg.importLimit > 100, 100, Pcc_SaveImportLimit)
	PCC_LOAD(limitTime, EE_PCC_LIMIT_TIME, g_pccCfg.limitTime > 10000, PCCCFG_DEF_LIMIT_TIME, Pcc_SaveLimitTime)
	PCC_LOAD(protectTime, EE_PCC_PROTECT_TIME, g_pccCfg.protectTime > 10000, PCCCFG_DEF_PROTECT_TIME, Pcc_SaveProtectTime)
	PCC_LOAD(f49, EE_PCC_49, g_pccCfg.f49 > 1, 0, Pcc_Save49)
	PCC_LOAD(state, EE_PCC_STATE, g_pccCfg.state > PCCSTATE_FAULT, PCCSTATE_NORMAL, Pcc_SaveState)
	PCC_LOAD(resetCount, EE_PCC_RESET_COUNT, g_pccCfg.resetCount > 4, 0, Pcc_SaveResetCount)
	PCC_LOAD(f0f, EE_PCC_0F, g_pccCfg.f0f > 1, 0, Pcc_Save0F)
	PCC_LOAD(f01, EE_PCC_01, g_pccCfg.f01 > 2, 0, Pcc_Save01)
	PCC_LOAD(f02, EE_PCC_02, g_pccCfg.f02 > 4, 0, Pcc_Save02)
	if (g_pccCfg.f01) {
		PCC_RD_TIME(t0, EE_PCC_TIME0, EE_PCC_TIME0 + 5);
	}
	if (g_pccCfg.f02) {
		PCC_RD_TIME(t1, EE_PCC_TIME1, EE_PCC_TIME1 + 5);
		PCC_RD_TIME(t2, EE_PCC_TIME2, EE_PCC_TIME2 + 5);
		PCC_RD_TIME(t3, EE_PCC_TIME3, EE_PCC_TIME3 + 5);
	}
	if (g_pccCfg.resetCount) {
		PCC_RD_TIME(t4, EE_PCC_TIME4, EE_PCC_TIME4 + 5);
		PCC_RD_TIME(t5, EE_PCC_TIME5, EE_PCC_TIME3 + 1);      /* same slip as Pcc_SaveTime5 */
		PCC_RD_TIME(t6, EE_PCC_TIME6, EE_PCC_TIME6 + 5);
	}
	if (g_pccCfg.f0f) {
		PCC_RD_TIME(t7, EE_PCC_TIME7, EE_PCC_TIME7 + 5);
	}
	if (g_pccCfg.state == PCCSTATE_LOW_POWER && g_pccCfg.flags.lockEn) {
		g_pccCfg.flags.byte |= 0x08;
		g_pccCfg.changed = 1;
	}
}

/* factory defaults for the PCC limitation scheme, all saved */
void Pcc_SaveAll(void)
{
	g_pccCfg.flags.byte = 0;
	g_pccCfg.deviceType = 0;
	g_pccCfg.exportLimit = 100;
	g_pccCfg.importLimit = 100;
	g_pccCfg.limitTime = PCCCFG_DEF_LIMIT_TIME;
	g_pccCfg.protectTime = PCCCFG_DEF_PROTECT_TIME;
	g_pccCfg.resetReq = 0;
	g_pccCfg.lockClearReq = 0;
	g_pccCfg.f01 = 0;
	g_pccCfg.f02 = 0;
	g_pccCfg.state = PCCSTATE_NORMAL;
	g_pccCfg.faultBits = 0;
	g_pccCfg.resetCount = 0;
	g_pccCfg.f0f = 0;
	g_pccCfg.f49 = 0;
	g_pccCfg.valid = PCCCFG_VALID;
	memset(&g_pccCfg.t4, 0, sizeof(BcdClock_t));
	memset(&g_pccCfg.t5, 0, sizeof(BcdClock_t));
	memset(&g_pccCfg.t6, 0, sizeof(BcdClock_t));
	memset(&g_pccCfg.t7, 0, sizeof(BcdClock_t));
	memset(&g_pccCfg.t0, 0, sizeof(BcdClock_t));
	memset(&g_pccCfg.t1, 0, sizeof(BcdClock_t));
	memset(&g_pccCfg.t2, 0, sizeof(BcdClock_t));
	memset(&g_pccCfg.t3, 0, sizeof(BcdClock_t));
	Pcc_SaveFlags();
	Pcc_SaveDeviceType();
	Pcc_SaveExportLimit();
	Pcc_SaveImportLimit();
	Pcc_SaveLimitTime();
	Pcc_SaveProtectTime();
	Pcc_Save01();
	Pcc_Save02();
	Pcc_SaveState();
	Pcc_SaveResetCount();
	Pcc_Save0F();
	Pcc_SaveTime4();
	Pcc_SaveTime5();
	Pcc_SaveTime6();
	Pcc_SaveTime7();
	Pcc_SaveTime0();
	Pcc_SaveTime1();
	Pcc_SaveTime2();
	Pcc_SaveTime3();
	Pcc_Save49();
	PccCfg_Save();
}
/* 0x25364 - reset the PCC limitation state in RAM only (no save) */
void Pcc_ResetRam(void)
{
	g_pccCfg.flags.byte = 0;
	g_pccCfg.resetReq = 0;
	g_pccCfg.lockClearReq = 0;
	g_pccCfg.f01 = 0;
	g_pccCfg.f02 = 0;
	g_pccCfg.state = PCCSTATE_NORMAL;
	g_pccCfg.faultBits = 0;
	g_pccCfg.f49 = 0;
	g_pccCfg.exportLimit = 100;
	g_pccCfg.importLimit = 100;
	g_pccCfg.limitTime = PCCCFG_DEF_LIMIT_TIME;
	g_pccCfg.protectTime = PCCCFG_DEF_PROTECT_TIME;
	g_pccCfg.resetCount = 0;
	g_pccCfg.f0f = 0;
	memset(&g_pccCfg.t4, 0, sizeof(BcdClock_t));
	memset(&g_pccCfg.t5, 0, sizeof(BcdClock_t));
	memset(&g_pccCfg.t6, 0, sizeof(BcdClock_t));
	memset(&g_pccCfg.t7, 0, sizeof(BcdClock_t));
	memset(&g_pccCfg.t0, 0, sizeof(BcdClock_t));
	memset(&g_pccCfg.t1, 0, sizeof(BcdClock_t));
	memset(&g_pccCfg.t2, 0, sizeof(BcdClock_t));
	memset(&g_pccCfg.t3, 0, sizeof(BcdClock_t));
}
