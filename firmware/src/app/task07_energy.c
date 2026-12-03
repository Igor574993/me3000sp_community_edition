/* Energy manager entry and Task07 (RS485 Modbus master / meter / DRM inputs). */
#include <stdint.h>
#include "me3k_enums.h"

#define u8  uint8_t
#define u16 uint16_t

typedef struct os_event OS_EVENT;
extern OS_EVENT *OSSemCreate(u16 cnt);
extern void OSSemPend(OS_EVENT *pevent, u16 timeout, u8 *err);
extern void OSSemSet(OS_EVENT *pevent, u16 cnt, u8 *err);
extern OS_EVENT *g_semTask07;

extern struct { u8 b[6]; struct { u8 f0 : 6; u8 autotest : 1; u8 autotestBegin1 : 1; } b6; } g_stateFlags;   /* 0x100014B0 */
extern u8 g_storageMode;
extern u8 g_storageModePrev;                 /* 0x2007C1B3 last storage mode */
extern struct { u8 b0, b1; struct { u8 f0 : 5; u8 hold : 1; u8 f6 : 1; u8 f7 : 1; } b2; } g_sysFlags;
extern u8 g_dspCmdMode;   /* 0x2007C1E0 */
extern u16 g_dspChargePowerW, g_dspDischargePowerW;   /* 0x2007C1E2 0x2007C1E4 */
extern int16_t g_dspPowerOffsetW;   /* 0x2007C1E6 */
extern void EnergyMode_0(void), EnergyMode_1(void), EnergyMode_2(void), EnergyMode_Passive(void), EnergyMode_4(void);

/* 0x4FDF4 - run the energy management of the selected storage mode; entering mode 0 clears
 * the passive set-points */
extern u8 g_ceEnergyRan;   /* gcc/port/ce_menu.c: only for the text on the home screen */
void EnergyMode_Run(void)
{
	g_ceEnergyRan = 1;
	if (!g_stateFlags.b6.autotest) {
		if (g_storageMode != g_storageModePrev && g_storageMode == WORKMODE_AUTO) {
			g_sysFlags.b2.hold = 0;
			g_sysFlags.b2.f6 = 0;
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
		else
			EnergyMode_0();
	}
}

extern void Uart3_SetupFromSettings(void), Timer1_Setup(void), Adc_Setup(void);
extern u8 Adc_Read(void);
extern void Rs485_RxFrame(void), Pin29State_Update(void), LogicIf_Update(void);
extern u8 g_keyPinsAlt, g_meterCtrl, g_logicIf;
extern u8 g_rs485RxTimeout, g_rs485RxState;
extern struct { u16 w[8]; } g_taskAlive;
extern u8 g_logicIfState, likely_g_logicIfExportPct, likely_g_logicIfImportPct;   /* 0x2007C069 0x2007C06A 0x2007C067 */

/* 0x38724 */
void Task07_Rs485(void *pdata)
{
	u8 err;
	u16 tmo;
	Uart3_SetupFromSettings();
	g_semTask07 = OSSemCreate(1);
	tmo = 0;
	Timer1_Setup();
	if (g_keyPinsAlt == 1)
		Adc_Setup();
	g_rs485RxTimeout = 0;
	g_rs485RxState = 0;
	while (1) {
		OSSemPend(g_semTask07, tmo, &err);
		OSSemSet(g_semTask07, 0, &err);
		g_taskAlive.w[4]++;
		if (g_meterCtrl == SETTING_OFF)   /* no external meter: the port is the Modbus slave (AntiReflux_Load) */
			Rs485_RxFrame();
		if (g_keyPinsAlt == 1)
			Adc_Read();
		if (g_logicIf == SETTING_ON) {
			Pin29State_Update();
			if (g_keyPinsAlt == 1)
				LogicIf_Update();
		} else {
			g_logicIfState = 0x55;
			likely_g_logicIfExportPct = 100;
			likely_g_logicIfImportPct = 100;
		}
	}
}
