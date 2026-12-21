/* Setting defaults (0x25244..0x256FF, partly): set the factory value and save it. Called by the
 * load functions (ee_load.c) when both EEPROM copies are bad, and by the factory reset.
 * Several save the default with the wrong save function (firmware slips, kept as found). */
#include <stdint.h>
#include "me3k_enums.h"
#include "me3k/battery.h"
#include "me3k/eeprom.h"
#include "me3k/energy.h"
#include "me3k/lcd.h"
#include "me3k/modbus.h"
#include "me3k/settings.h"
#include "me3k/util.h"
#include "me3k/system.h"
#include "me3k/ui.h"
#include "me3k/bms.h"

#define EE_DEFAULT(name, var, val, save) \
void name(void) \
{ \
	(var) = (val); \
	save(); \
}

EE_DEFAULT(SofarFc44Value_Default, g_sofarFc44Value, 10, SofarFc44Value_Save)

void EnergyCalib_Default(void)
{
	uint8_t i;

	for (i = 0; i < 8; i++)
		g_energyCalib[i] = 100;
	EnergyCalib_Save();
}

EE_DEFAULT(ForceChargeEn_Default, g_forceChargeEn, SETTING_OFF, ForceChargeEn_Save)
EE_DEFAULT(SofarFc47Value_Default, g_sofarFc47Value, 0xAAAA, SofarFc47Value_Save)
EE_DEFAULT(ModbusAddr_Default, g_modbusAddr, 1, ModbusAddr_Save)
EE_DEFAULT(PfTime_Default, g_pfTime, 0, PfTime_Save)
EE_DEFAULT(CtpvScale_Default, g_ctpvScale, 100, CtpvScale_Save)
EE_DEFAULT(AhChoice_Default, g_bms.ahChoice.w, AHCHOICE_50AH, AhChoice_Save)
EE_DEFAULT(Cmd104Value_Default, g_passive.cmd104Value, 60, Rs485Cfg_Save)      /* slip: wrong save */
EE_DEFAULT(QvTime_Default, g_qvTime, 3, PfTime_Save)                     /* slip: wrong save */

void Rs485Cfg_Default(void)
{
	g_rs485Cfg.baud = 9600;
	g_rs485Cfg.dataBits = 3;
	g_rs485Cfg.parity = 0;
	g_rs485Cfg.stopBits = 0;
	g_rs485Cfg.valid = RS485CFG_VALID;
	Rs485Cfg_Save();
}

EE_DEFAULT(WizardDone_Default, g_wizardDone, 0, WizardDone_Save)

void PeakShave_Default(void)
{
	g_peakShave.chargeThresh = 0;
	g_peakShave.dischargeThresh = 0;
	PeakShave_Save();
}

EE_DEFAULT(DailyRestartDone_Default, g_dailyRestartDone, 0, DailyRestartDone_Save)
EE_DEFAULT(ForceChargeDue_Default, g_forceChargeDue, 0, ForceChargeState_Save)               /* slip: wrong save */
EE_DEFAULT(SofarFc46Value_Default, g_sofarFc46Value, 0, SofarFc46Value_Save)
EE_DEFAULT(Language_Default, g_language, LANG_ENGLISH, Language_Save)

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
	Eeprom_Write(g_versionEe16, EE_VERSION, 4);
	Eeprom_Write(g_versionEe16, EE_VERSION + EE_MIRROR, 4);
}

/* 1 if all n bytes at p equal v */
int MemAllEqual(const uint8_t *p, uint16_t n, uint8_t v)
{
	while (n--) {
		if (*p++ != v)
			return 0;
	}
	return 1;
}

/* 0x4B130: clone of Ee16_Save (tools/clonegen.py) */
void ProductSN_Save(void)
{
	Eeprom_Write(g_productSN, EE_SERIAL, 0xe);
	Eeprom_Write(g_productSN, EE_SERIAL + EE_MIRROR, 0xe);
}

/* 0x4FA44: clone of Ee16_Save (tools/clonegen.py) */
void UserPassword_Save(void)
{
	Eeprom_Write(g_userPassword, EE_USER_PASSWORD, 4);
	Eeprom_Write(g_userPassword, EE_USER_PASSWORD + EE_MIRROR, 4);
}
