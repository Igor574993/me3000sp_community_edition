/* Energy manager entry and Task07 (RS485 Modbus master / meter / DRM inputs). */
#include <stdint.h>
#include "me3k_enums.h"
#include "me3k/energy.h"
#include "me3k/modbus.h"
#include "me3k/system.h"
#include "me3k/ce.h"
#include "me3k/dsplink.h"
#include "me3k/events.h"
#include "me3k/ui.h"
#include "me3k/state_flags.h"
#include "me3k/sys_flags.h"
#include "me3k/os.h"

/* 0x4FDF4 - run the energy management of the selected storage mode; entering mode 0 clears
 * the passive set-points */
void EnergyMode_Run(void)
{
	g_ceEnergyRan = 1;   /* CE_MODIFIED: tells the Community Edition that this pass ran (ce.h) */
	if (!g_stateFlags.b6.autotest) {
		if (g_storageMode != g_storageModePrev && g_storageMode == WORKMODE_AUTO) {
			SysFlags_B2Write(SYSF_B2_ENERGY_BITS, 0);   /* CE_MODIFIED: locked */
			g_dspPowerOffsetW = g_dspChargePowerW = g_dspDischargePowerW = g_dspCmdMode = 0;
		}
		g_storageModePrev = g_storageMode;
		if (g_storageMode == WORKMODE_TIME_OF_USE)
			EnergyMode_1();
		else if (g_storageMode == WORKMODE_TIMING)
			EnergyMode_2();
		else if (g_storageMode == WORKMODE_PASSIVE)
			EnergyMode_Passive();
		else if (g_storageMode == WORKMODE_PEAK_SHAVING)
			EnergyMode_4();
		else if (g_storageMode == WORKMODE_RUN_ONCE)
			CE_RunOnce_Energy();      /* CE_MODIFIED: Run Once (gcc/port/ce_menu.c) */
		else
			EnergyMode_0();
	}
}

/* 0x38724 */
void Task07_Rs485(void *pdata)
{
	uint8_t err;
	uint16_t tmo;
	Uart3_SetupFromSettings();
	g_semTask07 = OSSemCreate(1);
	tmo = 0;
	Timer1_Setup();
	if (g_keyPinsAlt == 1)
		Adc_Setup();
	g_rs485RxTimeout = 0;
	g_rs485RxState = MBRX_ADDR;
	while (1) {
		OSSemPend(g_semTask07, tmo, &err);
		/* CE_MODIFIED: Sofar's OSSemSet(g_semTask07, 0, &err) is in CE_Rs485_Wake, which also tells a fast
		 * wake (a request whose line went quiet: frame work only) from the 160 ms one
		 * (gcc/port/ce_rs485.c); original: every pass the full one */
		if (CE_Rs485_Wake()) {
			g_taskAlive[TASKALIVE_RS485]++;
			if (g_meterCtrl == SETTING_OFF)
				CE_Rs485_Parse(1);
			continue;
		}
		g_taskAlive[TASKALIVE_RS485]++;
		CE_Rs485_Pass();   /* CE_MODIFIED (added): RS485 statistics, gcc/port/ce_rs485.c */
		if (g_meterCtrl == SETTING_OFF)   /* no external meter: the port is the Modbus slave (AntiReflux_Load) */
			CE_Rs485_Parse(0);   /* CE_MODIFIED: Rs485_RxFrame with the fast wake's bookkeeping (original: Rs485_RxFrame()) */
		if (g_keyPinsAlt == 1)
			Adc_Read();
		if (g_logicIf == SETTING_ON) {
			Pin29State_Update();
			if (g_keyPinsAlt == 1)
				LogicIf_Update();
		} else {
			g_logicIfState = LOGICIF_RUN;
			g_logicIfExportPct = 100;
			g_logicIfImportPct = 100;
		}
	}
}
