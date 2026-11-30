/* Setting load functions (0x3D000..0x41BFF, partly): read slot A; if the value is out of range read
 * the mirror A + 0x4000; if that is bad too, store the default and save it. */
#include <stdint.h>
#include <string.h>
#include "me3k_enums.h"

#define u8  uint8_t
#define u16 uint16_t

extern int Eeprom_Read(void *dst, u16 addr, u16 len);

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

typedef struct {
	u16 type;                /* +0x00 battery type, EEPROM 0x31 (0..6) */
	u8 b[0x24];
	u8 f26;                  /* +0x26, EEPROM 0x30 (0..31) */
	u8 _27;
	u8 c[0xC];
	u16 f34;                 /* +0x34, EEPROM 0x49 (0..2) */
} BmsView_t;

extern u8 g_countryCode, g_modbusAddr, g_sofarFc46Value, g_language;   /* 0x2007C0EC */
extern BmsView_t g_bms;
extern void CountryCode_Save(void);
extern void ModbusAddr_Save(void);
extern void Ee_Save2B(void);
extern void Language_Save(void);

EE_LOAD_MAX(CountryCode_Load, g_countryCode, 0x28, 129, 0, CountryCode_Save)
EE_LOAD_MAX(ModbusAddr_Load, g_modbusAddr, 0x29, 99, 1, ModbusAddr_Save)
EE_LOAD_MAX(Ee_Load2B, g_sofarFc46Value, 0x2B, 7, 0, Ee_Save2B)
EE_LOAD_GE(Language_Load, g_language, 0x1A, 10, 1, Language_Save)
/* the original saves the default with ModbusAddr_Save (copy-paste slip) */
EE_LOAD_MAX(Bms26_Load, g_bms.f26, 0x30, 31, 1, ModbusAddr_Save)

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

extern u8 g_ctDirection, g_logicIf, g_epsMode, g_sofarFc44Value, g_forceChargeEn, g_qvTime;   /* 0x2007C0EB */
extern u8 g_wizardDone, maybe_g_nightlyJumpDone, g_forceChargeDue, g_versionEe16[4];   /* 0x2007C152 0x2007C17E 0x2007C0F8 0x2007C102 */
extern u16 g_cmd104Value;
extern void CtDirection_Save(void);
extern void LogicIf_Save(void);
extern void Ee_Save2A(void);
extern void Ee_Save33(void);
extern void Ee_Save130A(void);
extern void EpsMode_Default(void);   /* 0x221C4 */
extern void ForceChargeEn_Default(void);
extern void QvTime_Default(void);
extern void Ee_Default13A0(void);
extern void Ee16_Default(void);   /* 0x256A4 */
extern void Cmd104Value_Default(void);

EE_LOAD(CtDirection_Load, g_ctDirection, 0x1311, g_ctDirection > 1, (g_ctDirection = 0, CtDirection_Save()))
EE_LOAD(LogicIf_Load, g_logicIf, 0x3A, g_logicIf != SETTING_ON && g_logicIf != SETTING_OFF, (g_logicIf = SETTING_OFF, LogicIf_Save()))
EE_LOAD(EpsMode_Load, g_epsMode, 0x35, g_epsMode != SETTING_ON && g_epsMode != SETTING_OFF, EpsMode_Default())
EE_LOAD(Ee_Load2A, g_sofarFc44Value, 0x2A, g_sofarFc44Value > 15 || g_sofarFc44Value < 10, (g_sofarFc44Value = 10, Ee_Save2A()))
EE_LOAD(ForceChargeEn_Load, g_forceChargeEn, 0x13BB, g_forceChargeEn != SETTING_ON && g_forceChargeEn != SETTING_OFF, ForceChargeEn_Default())
EE_LOAD(QvTime_Load, g_qvTime, 0x3D, g_qvTime > 30, QvTime_Default())
EE_LOAD(Ee_Load33, g_wizardDone, 0x33, g_wizardDone != 0 && g_wizardDone != 0x55, (g_wizardDone = 0, Ee_Save33()))
EE_LOAD(Ee_Load130A, maybe_g_nightlyJumpDone, 0x130A, maybe_g_nightlyJumpDone > 1, (maybe_g_nightlyJumpDone = 1, Ee_Save130A()))
EE_LOAD(Ee_Load13BC, g_forceChargeDue, 0x13BC, g_forceChargeDue != 0 && g_forceChargeDue != 1, Ee_Default13A0())
EE_LOAD_RC(Ee_Load16, g_versionEe16, 0x16, Ee16_Default())
EE_LOAD_RC(Cmd104Value_Load, g_cmd104Value, 0x1398, Cmd104Value_Default())

/* u16 from a little-endian buffer; default on read error or when > max */
#define EE_LOAD16(name, var, addr, max, fail) \
void name(void) \
{ \
	u8 b[2]; \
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

extern u16 g_epsChangeoverTime, g_pfTime;
extern void EpsChangeoverTime_Save(void);
extern void PfTime_Default(void);

EE_LOAD16(EpsChangeoverTime_Load, g_epsChangeoverTime, 0x38, 600, (g_epsChangeoverTime = 5, EpsChangeoverTime_Save()))
EE_LOAD16(PfTime_Load, g_pfTime, 0x3B, 1000, PfTime_Default())

#define EE_LOAD16_2(name, var, addr, max, failRead, failRange) \
void name(void) \
{ \
	u8 b[2]; \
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

extern void BatType_Default6(void);
extern void Bms34_Default(void);
extern void BatType_Save(void);
extern void Bms34_Save(void);

EE_LOAD16_2(BatType_Load, g_bms.type, 0x31, 6, BatType_Default6(), (g_bms.type = BATTYPE_DEFAULT, BatType_Save()))
EE_LOAD16_2(Bms34_Load, g_bms.f34, 0x49, 2, Bms34_Default(), (g_bms.f34 = 0, Bms34_Save()))
/* ---- Pcc_LoadAll (0x3E520): load g_pccCfg from EEPROM 0x13BD..0x13FE ---- */
typedef struct { u8 b[7]; } PccTime_t;
typedef struct {
	union {
		u8 byte;
		struct { u8 limitOn : 1; u8 lockEn : 1; u8 b2 : 6; } bit;
	} flags;                 /* +0x00 */
	u8 f01, f02;             /* +0x01, +0x02 */
	u8 exportLimit, importLimit, limitTime, protectTime;   /* +0x03..+0x06 */
	u8 deviceType;           /* +0x07 */
	u8 resetReq, lockClearReq, state;   /* +0x08..+0x0A */
	u8 _0b, _0c, changed, _0e;
	u8 f0f;                  /* +0x0F */
	PccTime_t t0, t1, t2, t3;   /* +0x10: time stamps 0..3 */
	u8 f2c;                  /* +0x2C */
	PccTime_t t4, t5, t6, t7;   /* +0x2D: time stamps 4..7 */
	u8 f49;                  /* +0x49 */
	u8 _4a, _4b;
	uint32_t writes;         /* +0x4C */
	u8 valid;                /* +0x50 0xAA */
} PccLoad_t;
extern PccLoad_t g_pccCfg;
extern void Pcc_SaveAll(void), Pcc_SaveFlags(void), Pcc_SaveDeviceType(void);
extern void Pcc_SaveExportLimit(void), Pcc_SaveImportLimit(void), Pcc_SaveLimitTime(void);
extern void Pcc_SaveProtectTime(void), Pcc_Save49(void), Pcc_SaveState(void), Pcc_Save2C(void);
extern void Pcc_Save0F(void), Pcc_Save01(void), Pcc_Save02(void);

#define PCC_LOAD(field, addr, bad, def, save) \
	Eeprom_Read(&g_pccCfg.field, (addr), 1); \
	if (bad) { \
		Eeprom_Read(&g_pccCfg.field, (addr) + 0x4000, 1); \
		if (bad) { \
			g_pccCfg.field = (def); \
			save(); \
		} \
	}

#define PCC_RD(off, addr) \
	Eeprom_Read((u8 *)&g_pccCfg + (off), (addr), 1); \
	Eeprom_Read((u8 *)&g_pccCfg + (off), (addr) + 0x4000, 1)

#define PCC_RD_TIME(rec, addr, last) \
	PCC_RD((rec) + 6, (addr)); \
	PCC_RD((rec) + 5, (addr) + 1); \
	PCC_RD((rec) + 4, (addr) + 2); \
	PCC_RD((rec) + 2, (addr) + 3); \
	PCC_RD((rec) + 1, (addr) + 4); \
	PCC_RD((rec) + 0, (last))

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
	PCC_LOAD(f2c, 0x13CA, g_pccCfg.f2c > 4, 0, Pcc_Save2C)
	PCC_LOAD(f0f, 0x13CB, g_pccCfg.f0f > 1, 0, Pcc_Save0F)
	PCC_LOAD(f01, 0x13CC, g_pccCfg.f01 > 2, 0, Pcc_Save01)
	PCC_LOAD(f02, 0x13CD, g_pccCfg.f02 > 4, 0, Pcc_Save02)
	if (g_pccCfg.f01) {
		PCC_RD_TIME(0x10, 0x13CE, 0x13D3);
	}
	if (g_pccCfg.f02) {
		PCC_RD_TIME(0x17, 0x13D4, 0x13D9);
		PCC_RD_TIME(0x1E, 0x13DA, 0x13DF);
		PCC_RD_TIME(0x25, 0x13E0, 0x13E5);
	}
	if (g_pccCfg.f2c) {
		PCC_RD_TIME(0x2D, 0x13E6, 0x13EB);
		PCC_RD_TIME(0x34, 0x13EC, 0x13E1);      /* same slip as Pcc_SaveTime5 */
		PCC_RD_TIME(0x3B, 0x13F2, 0x13F7);
	}
	if (g_pccCfg.f0f) {
		PCC_RD_TIME(0x42, 0x13F8, 0x13FD);
	}
	if (g_pccCfg.state == 2 && g_pccCfg.flags.bit.lockEn) {
		g_pccCfg.flags.byte |= 0x08;
		g_pccCfg.changed = 1;
	}
}

extern void Pcc_SaveTime0(void), Pcc_SaveTime1(void), Pcc_SaveTime2(void), Pcc_SaveTime3(void);
extern void Pcc_SaveTime4(void), Pcc_SaveTime5(void), Pcc_SaveTime6(void), Pcc_SaveTime7(void);
extern void Pcc_Save13FE(void);   /* 0x24B60 */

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
	g_pccCfg._0b = 0;
	g_pccCfg.f2c = 0;
	g_pccCfg.f0f = 0;
	g_pccCfg.f49 = 0;
	g_pccCfg.valid = 0xAA;
	memset(&g_pccCfg.t4, 0, sizeof(PccTime_t));
	memset(&g_pccCfg.t5, 0, sizeof(PccTime_t));
	memset(&g_pccCfg.t6, 0, sizeof(PccTime_t));
	memset(&g_pccCfg.t7, 0, sizeof(PccTime_t));
	memset(&g_pccCfg.t0, 0, sizeof(PccTime_t));
	memset(&g_pccCfg.t1, 0, sizeof(PccTime_t));
	memset(&g_pccCfg.t2, 0, sizeof(PccTime_t));
	memset(&g_pccCfg.t3, 0, sizeof(PccTime_t));
	Pcc_SaveFlags();
	Pcc_SaveDeviceType();
	Pcc_SaveExportLimit();
	Pcc_SaveImportLimit();
	Pcc_SaveLimitTime();
	Pcc_SaveProtectTime();
	Pcc_Save01();
	Pcc_Save02();
	Pcc_SaveState();
	Pcc_Save2C();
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
	Pcc_Save13FE();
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
	g_pccCfg._0b = 0;
	g_pccCfg.f49 = 0;
	g_pccCfg.exportLimit = 100;
	g_pccCfg.importLimit = 100;
	g_pccCfg.limitTime = 15;
	g_pccCfg.protectTime = 60;
	g_pccCfg.f2c = 0;
	g_pccCfg.f0f = 0;
	memset(&g_pccCfg.t4, 0, sizeof(PccTime_t));
	memset(&g_pccCfg.t5, 0, sizeof(PccTime_t));
	memset(&g_pccCfg.t6, 0, sizeof(PccTime_t));
	memset(&g_pccCfg.t7, 0, sizeof(PccTime_t));
	memset(&g_pccCfg.t0, 0, sizeof(PccTime_t));
	memset(&g_pccCfg.t1, 0, sizeof(PccTime_t));
	memset(&g_pccCfg.t2, 0, sizeof(PccTime_t));
	memset(&g_pccCfg.t3, 0, sizeof(PccTime_t));
}
