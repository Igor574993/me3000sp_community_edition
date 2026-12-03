/* Setting save functions (0x49800..0x4ADFF, partly): every setting is written to its EEPROM slot
 * A and to the mirror A + 0x4000. docs\eeprom.md / docs\eeprom_map.md list the slots. */
#include <stdint.h>
#include "me3k/battery.h"
#include "me3k/eeprom.h"
#include "me3k/energy.h"
#include "me3k/modbus.h"
#include "me3k/settings.h"

#define u8  uint8_t
#define u16 uint16_t


/* plain copy */
#define EE_SAVE(name, var, addr, len) \
void name(void) \
{ \
	Eeprom_Write(&(var), (addr), (len)); \
	Eeprom_Write(&(var), (addr) + 0x4000, (len)); \
}

/* u16 through a little-endian byte buffer */
#define EE_SAVE16(name, var, addr) \
void name(void) \
{ \
	u8 b[2]; \
	b[0] = (var); \
	b[1] = (var) >> 8; \
	Eeprom_Write(b, (addr), 2); \
	Eeprom_Write(b, (addr) + 0x4000, 2); \
}

/* u16 whose variable is unsigned int-like: the shift is LSRS */
#define EE_SAVE16U(name, var, addr) \
void name(void) \
{ \
	u8 b[2]; \
	b[0] = (var); \
	b[1] = (unsigned)(var) >> 8; \
	Eeprom_Write(b, (addr), 2); \
	Eeprom_Write(b, (addr) + 0x4000, 2); \
}

/* g_pccCfg field: count the write, then save */
#define EE_SAVE_PCC(name, off, addr) \
void name(void) \
{ \
	g_pccCfg.writes++; \
	Eeprom_Write((u8 *)&g_pccCfg + (off), (addr), 1); \
	Eeprom_Write((u8 *)&g_pccCfg + (off), (addr) + 0x4000, 1); \
}

typedef struct {
	u8 b[0x4C];
	uint32_t writes;         /* +0x4C EEPROM write counter */
} PccSave_t;
extern PccSave_t g_pccCfg;

extern u8  maybe_g_forceChargeState[6], g_ctDirection, g_countryCode, g_logicIf, g_epsMode, g_sofarFc44Value;   /* 0x2007C0EB 0x2007C16C */
extern u8  g_energyCalib[8], g_forceChargeEn, g_qvTime, g_sofarFc36Value, g_rs485Cfg[12];   /* 0x2007C0A3 */
extern u8  g_wizardDone, g_peakShave[4], g_dailyRestartDone, g_forceChargeDue, g_sofarFc46Value;   /* 0x2007C152 0x2007C17E 0x2007C0EC 0x2007C0F8 */
extern u8  g_language, g_modbusAddr, g_countryValid;
extern u16 g_cmd104Value, g_ctCalib, g_epsChangeoverTime, g_sofarFc47Value, g_pfTime, g_ctpvScale;   /* 0x2007C0F6 */

EE_SAVE(Ee_Save13A0, maybe_g_forceChargeState, 0x13A0, 6)
EE_SAVE16U(CtCalib_Save, g_ctCalib, 0x13B1)
EE_SAVE(CtDirection_Save, g_ctDirection, 0x1311, 1)
EE_SAVE(CountryCode_Save, g_countryCode, 0x28, 1)
EE_SAVE(LogicIf_Save, g_logicIf, 0x3A, 1)
EE_SAVE16(EpsChangeoverTime_Save, g_epsChangeoverTime, 0x38)
EE_SAVE(EpsMode_Save, g_epsMode, 0x35, 1)
EE_SAVE(Ee_Save2A, g_sofarFc44Value, 0x2A, 1)
EE_SAVE(EnergyCalib_Save, g_energyCalib, 0x13B3, 8)
EE_SAVE(ForceChargeEn_Save, g_forceChargeEn, 0x13BB, 1)
EE_SAVE_PCC(Pcc_Save49, 0x49, 0x13C8)
EE_SAVE_PCC(Pcc_SaveDeviceType, 0x07, 0x13BF)
EE_SAVE_PCC(Pcc_SaveFlags, 0x00, 0x13BD)
EE_SAVE_PCC(Pcc_Save01, 0x01, 0x13CC)
EE_SAVE_PCC(Pcc_Save02, 0x02, 0x13CD)
EE_SAVE_PCC(Pcc_Save2C, 0x2C, 0x13CA)
EE_SAVE_PCC(Pcc_Save0F, 0x0F, 0x13CB)
EE_SAVE_PCC(Pcc_SaveState, 0x0A, 0x13C9)
EE_SAVE_PCC(Pcc_SaveImportLimit, 0x04, 0x13C2)
EE_SAVE_PCC(Pcc_SaveLimitTime, 0x05, 0x13C4)
EE_SAVE_PCC(Pcc_SaveExportLimit, 0x03, 0x13C0)
EE_SAVE_PCC(Pcc_SaveProtectTime, 0x06, 0x13C6)
EE_SAVE16(Ee_Save2E, g_sofarFc47Value, 0x2E)
EE_SAVE(ModbusAddr_Save, g_modbusAddr, 0x29, 1)
EE_SAVE16(PfTime_Save, g_pfTime, 0x3B)
EE_SAVE16(CtpvScale_Save, g_ctpvScale, 0x130B)
EE_SAVE(PassiveCmd104_Save, g_cmd104Value, 0x1398, 2)
EE_SAVE(QvTime_Save, g_qvTime, 0x3D, 1)
EE_SAVE(Ee_Save27, g_sofarFc36Value, 0x27, 1)
EE_SAVE(Rs485Cfg_Save, g_rs485Cfg, 0x1380, 12)
EE_SAVE(Ee_Save33, g_wizardDone, 0x33, 1)
EE_SAVE(PeakShave_Save, g_peakShave, 0x130D, 4)
EE_SAVE(Ee_Save130A, g_dailyRestartDone, 0x130A, 1)
EE_SAVE(Ee_Save13BC, g_forceChargeDue, 0x13BC, 1)
EE_SAVE(Ee_Save2B, g_sofarFc46Value, 0x2B, 1)
EE_SAVE(Language_Save, g_language, 0x1A, 1)
extern u16 g_autoTestCount;   /* 0x2007C098 */
EE_SAVE16(Ee_Save2C, g_autoTestCount, 0x2C)       /* 0x1AA50 */

/* country code valid marker */
void CountryValid_Save(void)
{
	g_countryValid = 0xA5;
	Eeprom_Write(&g_countryValid, 0x37, 1);
	Eeprom_Write(&g_countryValid, 0x37 + 0x4000, 1);
}

/* write-if-changed u16 save: read the slot; write both copies if unreadable or different */
typedef struct {
	u16 type;
	u8 b[0x32];
	u16 f34;
} BmsSave_t;
extern BmsSave_t g_bms;

#define EE_SAVE16_IFCHANGED(name, var, addr, init) \
void name(void) \
{ \
	u8 b[2] init; \
	if (Eeprom_Read(b, (addr), 2)) { \
		if (Eeprom_Read(b, (addr) + 0x4000, 2)) { \
			b[0] = (var); \
			b[1] = (var) >> 8; \
			Eeprom_Write(b, (addr), 2); \
			Eeprom_Write(b, (addr) + 0x4000, 2); \
			return; \
		} \
	} \
	if ((b[0] | (b[1] << 8)) != (var)) { \
		b[0] = (var); \
		b[1] = (var) >> 8; \
		Eeprom_Write(b, (addr), 2); \
		Eeprom_Write(b, (addr) + 0x4000, 2); \
	} \
}


#define INIT_FFFF = { 0xFF, 0xFF }
EE_SAVE16_IFCHANGED(BatType_Save, g_bms.type, 0x31, INIT_FFFF)
EE_SAVE16_IFCHANGED(Bms34_Save, g_bms.f34, 0x49, )

/* g_pccCfg time stamps: 8 records of 7 bytes (+0x10 + 7n); bytes 6,5,4,2,1,0 are saved
 * (byte 3, the weekday, is not) to EEPROM a..a+5 */
#define PCC_W(off, addr) \
	Eeprom_Write((u8 *)&g_pccCfg + (off), (addr), 1); \
	Eeprom_Write((u8 *)&g_pccCfg + (off), (addr) + 0x4000, 1)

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

EE_SAVE_PCC_TIME(Pcc_SaveTime0, 0x10, 0x13CE, 0x13D3)
EE_SAVE_PCC_TIME(Pcc_SaveTime1, 0x17, 0x13D4, 0x13D9)
EE_SAVE_PCC_TIME(Pcc_SaveTime2, 0x1E, 0x13DA, 0x13DF)
EE_SAVE_PCC_TIME(Pcc_SaveTime3, 0x25, 0x13E0, 0x13E5)
EE_SAVE_PCC_TIME(Pcc_SaveTime4, 0x2C + 1, 0x13E6, 0x13EB)
EE_SAVE_PCC_TIME(Pcc_SaveTime5, 0x34, 0x13EC, 0x13E1)          /* slip: last byte to 0x13E1, not 0x13F1 */
EE_SAVE_PCC_TIME(Pcc_SaveTime6, 0x3B, 0x13F2, 0x13F7)
EE_SAVE_PCC_TIME(Pcc_SaveTime7, 0x42, 0x13F8, 0x13FD)

/* 0x24B60 */
EE_SAVE_PCC(Pcc_Save13FE, 0x50, 0x13FE)
/* 0x537A4: clone of CountryValid_Save (tools/clonegen.py) */
void CountryValid_Save2(void)
{
	g_countryValid = 0x6;
	Eeprom_Write(&g_countryValid, 0x37, 1);
	Eeprom_Write(&g_countryValid, 0x37 + 0x4000, 1);
}
