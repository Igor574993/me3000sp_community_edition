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
		Eeprom_Read(&(var), (addr) + 0x4000, sizeof(var)); \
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
		Eeprom_Read(&(var), (addr) + 0x4000, sizeof(var)); \
		if ((var) >= (lim)) { \
			(var) = (def); \
			save(); \
		} \
	} \
}

EE_LOAD_MAX(CountryCode_Load, g_countryCode, 0x28, 129, 0, CountryCode_Save)
EE_LOAD_MAX(ModbusAddr_Load, g_modbusAddr, 0x29, 99, 1, ModbusAddr_Save)
EE_LOAD_MAX(SofarFc46Value_Load, g_sofarFc46Value, 0x2B, 7, 0, SofarFc46Value_Save)
EE_LOAD_GE(Language_Load, g_language, 0x1A, 10, 1, Language_Save)
/* the original saves the default with ModbusAddr_Save (copy-paste slip) */
EE_LOAD_MAX(Bms26_Load, g_bms.b26, 0x30, 31, 1, ModbusAddr_Save)

/* general form: bad = test on the value just read, fail = what to do when both copies are bad */
#define EE_LOAD(name, var, addr, bad, fail) \
void name(void) \
{ \
	Eeprom_Read(&(var), (addr), sizeof(var)); \
	if (bad) { \
		Eeprom_Read(&(var), (addr) + 0x4000, sizeof(var)); \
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
		if (Eeprom_Read(&(var), (addr) + 0x4000, sizeof(var))) { \
			fail; \
		} \
	} \
}

EE_LOAD(CtDirection_Load, g_ctDirection, 0x1311, g_ctDirection > 1, (g_ctDirection = 0, CtDirection_Save()))
EE_LOAD(LogicIf_Load, g_logicIf, 0x3A, g_logicIf != SETTING_ON && g_logicIf != SETTING_OFF, (g_logicIf = SETTING_OFF, LogicIf_Save()))
EE_LOAD(EpsMode_Load, g_epsMode, 0x35, g_epsMode != SETTING_ON && g_epsMode != SETTING_OFF, EpsMode_Default())
EE_LOAD(SofarFc44Value_Load, g_sofarFc44Value, 0x2A, g_sofarFc44Value > 15 || g_sofarFc44Value < 10, (g_sofarFc44Value = 10, SofarFc44Value_Save()))
EE_LOAD(ForceChargeEn_Load, g_forceChargeEn, 0x13BB, g_forceChargeEn != SETTING_ON && g_forceChargeEn != SETTING_OFF, ForceChargeEn_Default())
EE_LOAD(QvTime_Load, g_qvTime, 0x3D, g_qvTime > 30, QvTime_Default())
EE_LOAD(WizardDone_Load, g_wizardDone, 0x33, g_wizardDone != 0 && g_wizardDone != 0x55, (g_wizardDone = 0, WizardDone_Save()))
EE_LOAD(DailyRestartDone_Load, g_dailyRestartDone, 0x130A, g_dailyRestartDone > 1, (g_dailyRestartDone = 1, DailyRestartDone_Save()))
EE_LOAD(ForceChargeDue_Load, g_forceChargeDue, 0x13BC, g_forceChargeDue != 0 && g_forceChargeDue != 1, ForceChargeDue_Default())
EE_LOAD_RC(Ee_Load16, g_versionEe16, 0x16, Ee16_Default())
EE_LOAD_RC(Cmd104Value_Load, g_cmd104Value, 0x1398, Cmd104Value_Default())

/* uint16_t from a little-endian buffer; default on read error or when > max */
#define EE_LOAD16(name, var, addr, max, fail) \
void name(void) \
{ \
	uint8_t b[2]; \
	if (Eeprom_Read(b, (addr), 2)) { \
		if (Eeprom_Read(b, (addr) + 0x4000, 2)) { \
			fail; \
			return; \
		} \
	} \
	(var) = b[0] | (b[1] << 8); \
	if ((var) > (max)) { \
		fail; \
	} \
}

EE_LOAD16(EpsChangeoverTime_Load, g_epsChangeoverTime, 0x38, 600, (g_epsChangeoverTime = 5, EpsChangeoverTime_Save()))
EE_LOAD16(PfTime_Load, g_pfTime, 0x3B, 1000, PfTime_Default())

#define EE_LOAD16_2(name, var, addr, max, failRead, failRange) \
void name(void) \
{ \
	uint8_t b[2]; \
	if (Eeprom_Read(b, (addr), 2)) { \
		if (Eeprom_Read(b, (addr) + 0x4000, 2)) { \
			failRead; \
			return; \
		} \
	} \
	(var) = b[0] | (b[1] << 8); \
	if ((var) > (max)) { \
		failRange; \
	} \
}

EE_LOAD16_2(BatType_Load, g_bms.type, 0x31, 6, BatType_Default(), (g_bms.type = BATTYPE_DEFAULT, BatType_Save()))
EE_LOAD16_2(AhChoice_Load, g_bms.ahChoice.w, 0x49, 2, AhChoice_Default(), (g_bms.ahChoice.w = 0, AhChoice_Save()))
/* ---- Pcc_LoadAll (0x3E520): load g_pccCfg from EEPROM 0x13BD..0x13FE ---- */

#define PCC_LOAD(field, addr, bad, def, save) \
	Eeprom_Read(&g_pccCfg.field, (addr), 1); \
	if (bad) { \
		Eeprom_Read(&g_pccCfg.field, (addr) + 0x4000, 1); \
		if (bad) { \
			g_pccCfg.field = (def); \
			save(); \
		} \
	}

#define PCC_RD(byte, addr) \
	Eeprom_Read(&(byte), (addr), 1); \
	Eeprom_Read(&(byte), (addr) + 0x4000, 1)

#define PCC_RD_TIME(rec, addr, last) \
	PCC_RD(g_pccCfg.rec.year, (addr)); \
	PCC_RD(g_pccCfg.rec.month, (addr) + 1); \
	PCC_RD(g_pccCfg.rec.day, (addr) + 2); \
	PCC_RD(g_pccCfg.rec.hour, (addr) + 3); \
	PCC_RD(g_pccCfg.rec.min, (addr) + 4); \
	PCC_RD(g_pccCfg.rec.sec, (last))

void Pcc_LoadAll(void)
{
	PCC_LOAD(valid, 0x13FE, g_pccCfg.valid != 0xAA, 0xAA, Pcc_SaveAll)
	PCC_LOAD(flags.byte, 0x13BD, g_pccCfg.flags.byte > 0x3F, 0, Pcc_SaveFlags)
	PCC_LOAD(deviceType, 0x13BF, g_pccCfg.deviceType > 1, 0, Pcc_SaveDeviceType)
	PCC_LOAD(exportLimit, 0x13C0, g_pccCfg.exportLimit > 100, 100, Pcc_SaveExportLimit)
	PCC_LOAD(importLimit, 0x13C2, g_pccCfg.importLimit > 100, 100, Pcc_SaveImportLimit)
	PCC_LOAD(limitTime, 0x13C4, g_pccCfg.limitTime > 10000, 15, Pcc_SaveLimitTime)
	PCC_LOAD(protectTime, 0x13C6, g_pccCfg.protectTime > 10000, 60, Pcc_SaveProtectTime)
	PCC_LOAD(f49, 0x13C8, g_pccCfg.f49 > 1, 0, Pcc_Save49)
	PCC_LOAD(state, 0x13C9, g_pccCfg.state > 3, 0, Pcc_SaveState)
	PCC_LOAD(resetCount, 0x13CA, g_pccCfg.resetCount > 4, 0, Pcc_SaveResetCount)
	PCC_LOAD(f0f, 0x13CB, g_pccCfg.f0f > 1, 0, Pcc_Save0F)
	PCC_LOAD(f01, 0x13CC, g_pccCfg.f01 > 2, 0, Pcc_Save01)
	PCC_LOAD(f02, 0x13CD, g_pccCfg.f02 > 4, 0, Pcc_Save02)
	if (g_pccCfg.f01) {
		PCC_RD_TIME(t0, 0x13CE, 0x13D3);
	}
	if (g_pccCfg.f02) {
		PCC_RD_TIME(t1, 0x13D4, 0x13D9);
		PCC_RD_TIME(t2, 0x13DA, 0x13DF);
		PCC_RD_TIME(t3, 0x13E0, 0x13E5);
	}
	if (g_pccCfg.resetCount) {
		PCC_RD_TIME(t4, 0x13E6, 0x13EB);
		PCC_RD_TIME(t5, 0x13EC, 0x13E1);      /* same slip as Pcc_SaveTime5 */
		PCC_RD_TIME(t6, 0x13F2, 0x13F7);
	}
	if (g_pccCfg.f0f) {
		PCC_RD_TIME(t7, 0x13F8, 0x13FD);
	}
	if (g_pccCfg.state == 2 && g_pccCfg.flags.lockEn) {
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
	g_pccCfg.limitTime = 15;
	g_pccCfg.protectTime = 60;
	g_pccCfg.resetReq = 0;
	g_pccCfg.lockClearReq = 0;
	g_pccCfg.f01 = 0;
	g_pccCfg.f02 = 0;
	g_pccCfg.state = 0;
	g_pccCfg.faultBits = 0;
	g_pccCfg.resetCount = 0;
	g_pccCfg.f0f = 0;
	g_pccCfg.f49 = 0;
	g_pccCfg.valid = 0xAA;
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
	g_pccCfg.state = 0;
	g_pccCfg.faultBits = 0;
	g_pccCfg.f49 = 0;
	g_pccCfg.exportLimit = 100;
	g_pccCfg.importLimit = 100;
	g_pccCfg.limitTime = 15;
	g_pccCfg.protectTime = 60;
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
