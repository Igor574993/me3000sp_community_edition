#include <stdint.h>
#include "me3k_enums.h"
#include "me3k/battery.h"
#include "me3k/clock.h"
#include "me3k/eeprom.h"
#include "me3k/energy.h"
#include "me3k/events.h"
#include "me3k/modbus.h"
#include "me3k/settings.h"
#include "me3k/ui.h"
#include "me3k/util.h"

#define u8  uint8_t
#define u16 uint16_t
#define u32 uint32_t

typedef union {
	u32 w;
	struct {
		u8 b0;
		u8 f1_0 : 1; u8 f1_1 : 7;
		u8 f2_0 : 3; u8 f2_3 : 1; u8 f2_4 : 1; u8 f2_5 : 1; u8 f2_6 : 1; u8 f2_7 : 1;
		u8 b3;
	} b;
} SysFlagsU_t;
extern SysFlagsU_t g_sysFlags;
extern struct {
	u8 b[6];
	struct { u8 f0 : 6; u8 autotest : 1; u8 autotestBegin1 : 1; } b6;
	struct { u8 f0 : 1; u8 f1 : 7; } b7;
	u8 b8[10];
	u8 b12;
	u8 b13[5];
	u8 b18;
	u8 b19[3];
} g_stateFlags;   /* 0x100014B0 */
extern struct { u8 b[0x46]; struct { u8 f0 : 4; u8 eeBlank : 1; u8 f5 : 1; u8 f6 : 2; } b46; } g_invStatus;   /* 0x100014D6 */
extern u8 g_bms[0x44];
extern u8 g_storageMode, g_dspCmdMode, g_armUpdateFlag, g_logicIfState, likely_g_logicIfImportPct, likely_g_logicIfExportPct, g_meterCtrl;   /* 0x2007C06A 0x2007C069 0x2007C1E0 0x2007C0A2 0x2007C067 */
extern u16 g_dspChargePowerW, g_dspDischargePowerW, g_dspModelIdx, g_autoTestTimer;   /* 0x2007C1E2 0x2007C1E4 0x2007C100 0x2007C06E */
extern u32 g_menuTimeout;   /* 0x2007C0FC */
extern u32 g_energyStatsAtStart[6];   /* 0x10000FB4 */
extern u8 g_password3[4], g_password2[4];
extern void WDT_Feed(void);

/* 0x34674 - start-up: clear the state blocks, load every setting from the EEPROM (unless the
 * EEPROM marker check fails), make sure the "ARM image valid" byte (EEPROM 0x2000) is 0x55 and
 * set the RAM defaults (service passwords 0715 / 5170, menu timeout 6000 ticks) */
/* NO BIN MATCH, SAME EFFECT (Settings_LoadAll): 2 bytes shorter; bic-r1 bit-clear shape of g_stateFlags in the original (three clears near the end) */
void Settings_LoadAll(void)
{
	WDT_Feed();
	MemFill(&g_stateFlags, 0, 0x1C);
	MemFill(g_bms, 0, 0x44);
	g_sysFlags.w = 0;
	g_invStatus.b46.f5 = 0;
	if (Eeprom_CheckMarker())
		g_invStatus.b46.eeBlank = 1;
	else
		g_invStatus.b46.eeBlank = 0;
	if (g_invStatus.b46.eeBlank == 0) {
		EeSig_WriteDefaults();
		Language_Load();
		Msg_SysInit();
		EventLog_LoadHeader();
		EeRec107D_Load();
		EeRec10BE_Load();
		ProductSN_Load();
		Ee27_Load();
		Fc38Block_Load();
		Ee_Load16();
		UserPassword_Load();
		Ee57Stamp_Load();
		EventRec_Load();
		RunTime69_Load();
		Ee6D_Load();
		Energy_Load();
		CountryUnlock_Load();
		Rs485Cfg_Load();
		Clock_LoadAtStart();
		likely_Energy_LoadYearly();
		CountryCode_Load();
		EpsChangeoverTime_Load();
		ModbusAddr_Load();
		Ee_Load2A();
		Ee_Load2B();
		Ee_Load2E();
		Bms26_Load();
		BatType_Load();
		Bms34_Load();
		Ee_Load33();
		EpsMode_Load();
		PfTime_Load();
		QvTime_Load();
		LogicIf_Load();
		RtcChip_Read();
		likely_StorageCfg_Load();
		Ee_Load130A();
		CtpvScale_Load();
		PeakShave_Load();
		CtDirection_Load();
		Cmd104Value_Load();
		Ee_Load13A0();
		CtCalib_Load();
		EnergyCalib_Load();
		ForceChargeEn_Load();
		AntiReflux_Load();
		Ee_Load13BC();
		Pcc_ResetRam();
		Pcc_LoadAll();
		if (g_storageMode == WORKMODE_PASSIVE) {
			g_sysFlags.b.f2_5 = 0;
			g_sysFlags.b.f2_6 = 0;
			g_dspCmdMode = DSPCMD_STANDBY;
			g_dspChargePowerW = 0;
			g_dspDischargePowerW = 0;
		}
	}
	Eeprom_Read(&g_armUpdateFlag, 0x2000, 1);
	if (g_armUpdateFlag != 0x55) {
		g_armUpdateFlag = 0x55;
		Eeprom_Write(&g_armUpdateFlag, 0x2000, 1);
		Eeprom_Write(&g_armUpdateFlag, 0x6000, 1);
	}
	g_sysFlags.w = 0;
	g_sysFlags.b.f2_3 = 1;
	if (CountryValid_Load())
		g_sysFlags.b.f2_3 = 0;
	else
		g_sysFlags.b.f2_3 = 1;
	g_menuTimeout = 6000;
	g_energyStatsAtStart[0] = 0;
	g_energyStatsAtStart[1] = 0;
	g_energyStatsAtStart[2] = 0;
	g_energyStatsAtStart[3] = 0;
	g_energyStatsAtStart[4] = 0;
	g_energyStatsAtStart[5] = 0;
	g_sysFlags.b.f1_0 = 0;
	g_stateFlags.b12 = 2;
	WDT_Feed();
	UserPassword_Default();
	g_password2[0] = 0;
	g_password2[1] = 7;
	g_password2[2] = 1;
	g_password2[3] = 5;
	g_password3[0] = 5;
	g_password3[1] = 1;
	g_password3[2] = 7;
	g_password3[3] = 0;
	g_dspModelIdx = 0;
	g_stateFlags.b18 = 0;
	g_stateFlags.b6.autotest = 0;
	g_stateFlags.b6.autotestBegin1 = 0;
	g_stateFlags.b7.f0 = 0;
	g_autoTestTimer = 0;
	g_logicIfState = 0x55;
	likely_g_logicIfImportPct = 100;
	likely_g_logicIfExportPct = 100;
	if (g_meterCtrl == SETTING_ON)
		Meter_SetProtocol();
}