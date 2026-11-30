/* Setting defaults (0x25244..0x256FF, partly): set the factory value and save it. Called by the
 * load functions (ee_load.c) when both EEPROM copies are bad, and by the factory reset.
 * Several save the default with the wrong save function (firmware slips, kept as found). */
#include <stdint.h>
#include "me3k_enums.h"

#define u8  uint8_t
#define u16 uint16_t

#define EE_DEFAULT(name, var, val, save) \
void name(void) \
{ \
	(var) = (val); \
	save(); \
}

typedef struct {
	uint32_t baud;
	u8 parity, dataBits, stopBits, _7;
	u8 valid;                /* +8 0xA5 */
} Rs485Cfg_t;
typedef struct { u8 b[0x34]; u16 f34; } BmsView34_t;
typedef struct { u16 chargeThresh, dischargeThresh; } PeakShave_t;
typedef struct { u8 b[8]; u16 cmd104Value; } Passive_t;

extern u8  g_sofarFc44Value, g_forceChargeEn, g_qvTime, g_forceChargeDue, g_modbusAddr, g_wizardDone;   /* 0x2007C0EB 0x2007C17E 0x2007C0F8 */
extern u8  maybe_g_nightlyJumpDone, g_sofarFc46Value, g_language, g_energyCalib[8], g_versionEe16[4];   /* 0x2007C152 0x2007C0EC 0x2007C102 */
extern u16 g_sofarFc47Value, g_pfTime, g_ctpvScale;   /* 0x2007C0F6 */
extern Rs485Cfg_t g_rs485Cfg;
extern BmsView34_t g_bms;
extern PeakShave_t g_peakShave;
extern Passive_t g_passive;
extern const char *g_txtSysInit[];       /* 0x2007E088 " System Initializing... " */
extern u8 g_language;

extern void Eeprom_Write(const void *src, u16 addr, u16 len);
extern void LCD_DrawTextAligned(u8 mode, u8 col, u8 row, const char *s, u8 inv);
extern void Ee_Save2A(void), EnergyCalib_Save(void), ForceChargeEn_Save(void), Ee_Save2E(void);
extern void ModbusAddr_Save(void), PfTime_Save(void), CtpvScale_Save(void), Bms34_Save(void);
extern void Rs485Cfg_Save(void), Ee_Save33(void), PeakShave_Save(void), Ee_Save130A(void);
extern void Ee_Save13A0(void), Ee_Save2B(void), Language_Save(void);

void Ee16_Save(void);

EE_DEFAULT(Ee_Default2A, g_sofarFc44Value, 10, Ee_Save2A)

void EnergyCalib_Default(void)
{
	u8 i;

	for (i = 0; i < 8; i++)
		g_energyCalib[i] = 100;
	EnergyCalib_Save();
}

EE_DEFAULT(ForceChargeEn_Default, g_forceChargeEn, SETTING_OFF, ForceChargeEn_Save)
EE_DEFAULT(Ee_Default2E, g_sofarFc47Value, 0xAAAA, Ee_Save2E)
EE_DEFAULT(ModbusAddr_Default, g_modbusAddr, 1, ModbusAddr_Save)
EE_DEFAULT(PfTime_Default, g_pfTime, 0, PfTime_Save)
EE_DEFAULT(CtpvScale_Default, g_ctpvScale, 100, CtpvScale_Save)
EE_DEFAULT(Bms34_Default, g_bms.f34, 0, Bms34_Save)
EE_DEFAULT(Cmd104Value_Default, g_passive.cmd104Value, 60, Rs485Cfg_Save)      /* slip: wrong save */
EE_DEFAULT(QvTime_Default, g_qvTime, 3, PfTime_Save)                     /* slip: wrong save */

void Ee33_DefaultAll(void)
{
	g_rs485Cfg.baud = 9600;
	g_rs485Cfg.dataBits = 3;
	g_rs485Cfg.parity = 0;
	g_rs485Cfg.stopBits = 0;
	g_rs485Cfg.valid = 0xA5;
	Rs485Cfg_Save();
}

EE_DEFAULT(Ee_Default33, g_wizardDone, 0, Ee_Save33)

void PeakShave_Default(void)
{
	g_peakShave.chargeThresh = 0;
	g_peakShave.dischargeThresh = 0;
	PeakShave_Save();
}

EE_DEFAULT(Ee_Default130A, maybe_g_nightlyJumpDone, 0, Ee_Save130A)
EE_DEFAULT(Ee_Default13A0, g_forceChargeDue, 0, Ee_Save13A0)               /* slip: wrong save */
EE_DEFAULT(Ee_Default2B, g_sofarFc46Value, 0, Ee_Save2B)
EE_DEFAULT(Language_Default, g_language, 1, Language_Save)

/* EEPROM 0x16 default "V100" */
void Ee16_Default(void)
{
	g_versionEe16[0] = 'V';
	g_versionEe16[1] = '1';
	g_versionEe16[2] = '0';
	g_versionEe16[3] = '0';
	Ee16_Save();
}

void Ee16_Save(void)
{
	Eeprom_Write(g_versionEe16, 0x16, 4);
	Eeprom_Write(g_versionEe16, 0x16 + 0x4000, 4);
}

/* 1 if all n bytes at p equal v */
int MemAllEqual(const u8 *p, u16 n, u8 v)
{
	while (n--) {
		if (*p++ != v)
			return 0;
	}
	return 1;
}

/* 0x4B130: clone of Ee16_Save (tools/clonegen.py) */
extern u8  maybe_g_nightlyJumpDone, g_sofarFc46Value, g_language, g_energyCalib[8], g_productSN[4];   /* 0x2007C152 0x2007C0EC */
void ProductSN_Save(void)
{
	Eeprom_Write(g_productSN, 0x8, 0xe);
	Eeprom_Write(g_productSN, 0x8 + 0x4000, 0xe);
}

/* 0x4FA44: clone of Ee16_Save (tools/clonegen.py) */
extern u8  maybe_g_nightlyJumpDone, g_sofarFc46Value, g_language, g_energyCalib[8], g_userPassword[4];   /* 0x2007C152 0x2007C0EC */
void UserPassword_Save(void)
{
	Eeprom_Write(g_userPassword, 0x23, 4);
	Eeprom_Write(g_userPassword, 0x23 + 0x4000, 4);
}
