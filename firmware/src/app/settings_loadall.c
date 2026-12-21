/* Start-up: Settings_LoadAll clears the state blocks and loads every setting from the EEPROM. */
#include <stdint.h>
#include "me3k_enums.h"
#include "me3k/ce.h"
#include "me3k/battery.h"
#include "me3k/clock.h"
#include "me3k/eeprom.h"
#include "me3k/energy.h"
#include "me3k/events.h"
#include "me3k/modbus.h"
#include "me3k/settings.h"
#include "me3k/ui.h"
#include "me3k/util.h"
#include "me3k/autotest.h"
#include "me3k/dsplink.h"
#include "me3k/system.h"
#include "me3k/state_flags.h"
#include "me3k/sys_flags.h"
#include "me3k/inv_status.h"
#include "me3k/bms.h"
#include "me3k/hw.h"

/* 0x34674 - start-up: clear the state blocks, load every setting from the EEPROM (unless the
 * EEPROM marker check fails), make sure the "ARM image valid" byte (EEPROM 0x2000) is 0x55 and
 * set the RAM defaults (service passwords 0715 / 5170, menu timeout 6000 ticks) */
/* NO BIN MATCH, SAME EFFECT (Settings_LoadAll): 2 bytes shorter; bic-r1 bit-clear shape of g_stateFlags in the original (three clears near the end) */
void Settings_LoadAll(void)
{
	CE_WdtFeed();   /* CE_MODIFIED: interrupts kept out (gcc/port/ce_menu.c, CE_WdtFeed); original: WDT_Feed() */
	MemFill(&g_stateFlags, 0, 0x1C);
	MemFill(&g_bms, 0, sizeof(Bms_t));
	g_sysFlags.w = 0;
	g_invStatus.armFaults.rtcFault = 0;
	if (Eeprom_CheckMarker())
		g_invStatus.armFaults.eepromFault = 1;
	else
		g_invStatus.armFaults.eepromFault = 0;
	if (g_invStatus.armFaults.eepromFault == 0) {
		EeSig_WriteDefaults();
		Language_Load();
		Msg_SysInit();
		EventLog_LoadHeader();
		ClrProdLog_Load();
		ClrEventsLog_Load();
		ProductSN_Load();
		SofarFc36Value_Load();
		Fc38Block_Load();
		Ee_Load16();
		UserPassword_Load();
		LastDateStamp_Load();
		EventRec_Load();
		ChargeTime_Load();
		RunTime_Load();
		Energy_Load();
		CountryUnlock_Load();
		Rs485Cfg_Load();
		Clock_LoadAtStart();
		Energy_LoadYearly();
		CountryCode_Load();
		EpsChangeoverTime_Load();
		ModbusAddr_Load();
		SofarFc44Value_Load();
		SofarFc46Value_Load();
		SofarFc47Value_Load();
		Bms26_Load();
		BatType_Load();
		AhChoice_Load();
		WizardDone_Load();
		EpsMode_Load();
		PfTime_Load();
		QvTime_Load();
		LogicIf_Load();
		RtcChip_Read();
		StorageCfg_Load();
		DailyRestartDone_Load();
		CtpvScale_Load();
		PeakShave_Load();
		CtDirection_Load();
		Cmd104Value_Load();
		ForceChargeState_Load();
		CtCalib_Load();
		EnergyCalib_Load();
		ForceChargeEn_Load();
		AntiReflux_Load();
		ForceChargeDue_Load();
		Pcc_ResetRam();
		Pcc_LoadAll();
		/* CE_MODIFIED: also Run Once: standby from the start, until its saved run is checked
		 * (CE_RunOnce_Step); else Auto for up to a minute after every restart */
		if (g_storageMode == WORKMODE_PASSIVE || g_storageMode == WORKMODE_RUN_ONCE) {
			SysFlags_B2Write(SYSF_B2_ENERGY_BITS, 0);   /* CE_MODIFIED: locked */
			g_dspCmdMode = DSPCMD_STANDBY;
			g_dspChargePowerW = 0;
			g_dspDischargePowerW = 0;
		}
	}
	Eeprom_Read(&g_armUpdateFlag, EE_ARM_UPDATE, 1);
	/* CE_MODIFIED: with boot loader 2.0 an update from the card is not ended here but after 45 s
	 * (CE_UpdMark_Step, gcc/port/ce_menu.c). The original always wrote 0x55 to 0x2000 and 0x6000
	 * at this point; in all other cases CE_UpdMark_Open does the same. */
	if (g_armUpdateFlag != ARMUPD_NONE)
		CE_UpdMark_Open();
	g_sysFlags.w = 0;
	SYSF_B2_SET(SYSF_B2_IN_WIZARD, 1);   /* CE_MODIFIED: locked */
	if (CountryValid_Load())
		SYSF_B2_SET(SYSF_B2_IN_WIZARD, 0);   /* CE_MODIFIED: locked */
	else
		SYSF_B2_SET(SYSF_B2_IN_WIZARD, 1);   /* CE_MODIFIED: locked */
	g_menuTimeout = MENU_TICKS;
	g_energyStatsAtStart[0] = 0;
	g_energyStatsAtStart[1] = 0;
	g_energyStatsAtStart[2] = 0;
	g_energyStatsAtStart[3] = 0;
	g_energyStatsAtStart[4] = 0;
	g_energyStatsAtStart[5] = 0;
	SYSF_B1_SET(SYSF_B1_LOG_PENDING, 0);   /* CE_MODIFIED: locked */
	g_stateFlags.cnt12 = 2;
	CE_WdtFeed();   /* CE_MODIFIED: interrupts kept out (gcc/port/ce_menu.c, CE_WdtFeed); original: WDT_Feed() */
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
	g_stateFlags.cnt18 = 0;
	SF_SET(b6, autotest, 0);   /* CE_MODIFIED: SF_SET */
	SF_SET(b6, autotestBegin1, 0);   /* CE_MODIFIED: SF_SET */
	SF_SET(b7, f0, 0);   /* CE_MODIFIED: SF_SET */
	g_autoTestTimer = 0;
	g_logicIfState = LOGICIF_RUN;
	g_logicIfImportPct = 100;
	g_logicIfExportPct = 100;
	if (g_meterCtrl == SETTING_ON)
		Meter_SetProtocol();
}