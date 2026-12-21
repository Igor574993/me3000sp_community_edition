/* The auto test run (AutoTest_Run): the report header, the DSP protection limits, the steps. */
#include <stdint.h>
#include "menu.h"
#include "me3k/autotest.h"
#include "me3k/dsplink.h"
#include "me3k/util.h"
#include "me3k/ui.h"
#include "me3k/state_flags.h"
#include "me3k/inv_status.h"
#include "me3k/os.h"

/* 0x2595C - auto test run: write the report header, read the DSP protection limits (blocks
 * 0x30..0x32), write the test limits, take the trip thresholds for the report and install the
 * step callback AutoTest_Step */
/* NO BIN MATCH, SAME EFFECT (AutoTest_Run): same size; bic-r1 bit-clear shape of g_stateFlags (three clears at the end) */
void AutoTest_Run(void)
{
	uint8_t r = 0;
	g_menuTimeout = 0;
	SF_SET(b6, autotest, 1);   /* CE_MODIFIED: SF_SET */
	g_menuLast = 0;
	g_menuSel = 0;
	g_menu[0].back = Menu_Nop;
	g_menu[0].ok = Menu_Nop;
	g_menu[0].up = Menu_Nop;
	g_menu[0].down = Menu_Nop;
	LCD_DrawText(0, 0, k_txtOk59S1, 0);
	AutotestCsv_EndLine();
	AutotestCsv_EndLine();
	AutotestCsv_EndLine();
	AutotestCsv_EndLine();
	AutotestCsv_EndLine();
	AutotestCsv_EndLine();
	AutotestCsv_EndLine();
	AutotestCsv_Model();
	AutotestCsv_Version();
	AutotestCsv_DateTime();
	AutotestCsv_Serial();
	r = DspParam_Read(DSPPARAM_START, g_autoTestDspParams);
	if (r) {
		r = DspParam_Read(DSPPARAM_START, g_autoTestDspParams);
		if (r) {
			AutoTest_RunKeys();
			return;
		}
	}
	MemCopy16(g_autoTestDspParamsSaved, g_autoTestDspParams, 32);
	if (g_stateFlags.b6.autotestBegin1 == 1) {
		g_autoTestDspParamsSaved[4] = 0;
		g_autoTestDspParamsSaved[5] = 30;
		g_autoTestDspParamsSaved[6] = 0;
		g_autoTestDspParamsSaved[7] = 100;
	} else {
		g_autoTestDspParamsSaved[4] = 1;
		g_autoTestDspParamsSaved[5] = 44;
		g_autoTestDspParamsSaved[6] = 0;
		g_autoTestDspParamsSaved[7] = 9;
	}
	r = DspParam_Write(DSPPARAM_START, g_autoTestDspParamsSaved);
	if (r) {
		r = DspParam_Write(DSPPARAM_START, g_autoTestDspParamsSaved);
		if (r) {
			AutoTest_RunKeys();
			return;
		}
	}
	ILink_Exchange();
	g_autoTestGridV = g_invStatus.gridV;
	g_autoTestGridF = g_invStatus.gridFreq;
	r = DspParam_Read(DSPPARAM_VOLT, g_autoTestVoltLimits);
	if (r) {
		AutoTest_RunKeys();
		return;
	}
	r = DspParam_Read(DSPPARAM_FREQ, g_autoTestFreqLimits);
	if (r) {
		AutoTest_RunKeys();
		return;
	}
	g_at59S1Value = g_autoTestVoltLimits[ATLIM_OVER_10MIN] << 8 | g_autoTestVoltLimits[ATLIM_OVER_10MIN + 1];
	g_at59S2Value = g_autoTestVoltLimits[ATLIM_OVER_S2] << 8 | g_autoTestVoltLimits[ATLIM_OVER_S2 + 1];
	g_at27S1Value = g_autoTestVoltLimits[ATLIM_UNDER_S1] << 8 | g_autoTestVoltLimits[ATLIM_UNDER_S1 + 1];
	g_at27S2Value = g_autoTestVoltLimits[ATLIM_UNDER_S2] << 8 | g_autoTestVoltLimits[ATLIM_UNDER_S2 + 1];
	g_at81oS1Value = g_autoTestFreqLimits[ATLIM_OVER_S1] << 8 | g_autoTestFreqLimits[ATLIM_OVER_S1 + 1];
	g_at81oS2Value = g_autoTestFreqLimits[ATLIM_OVER_S2] << 8 | g_autoTestFreqLimits[ATLIM_OVER_S2 + 1];
	g_at81oS2bValue = g_autoTestFreqLimits[ATLIM_OVER_S2] << 8 | g_autoTestFreqLimits[ATLIM_OVER_S2 + 1];
	g_at81uS1Value = g_autoTestFreqLimits[ATLIM_UNDER_S1] << 8 | g_autoTestFreqLimits[ATLIM_UNDER_S1 + 1];
	g_at81uS2Value = g_autoTestFreqLimits[ATLIM_UNDER_S2] << 8 | g_autoTestFreqLimits[ATLIM_UNDER_S2 + 1];
	g_at81uS2bValue = g_autoTestFreqLimits[ATLIM_UNDER_S2] << 8 | g_autoTestFreqLimits[ATLIM_UNDER_S2 + 1];
	g_autoTestVoltStep = g_invStatus.gridV / 20;
	g_autoTestFreqStep = 10;
	g_autoTestTimer = 0;
	SF_SET(b7, f2, 0);   /* CE_MODIFIED: SF_SET */
	SYSF_B2_SET(SYSF_B2_LIVE_SCREEN, 1);   /* CE_MODIFIED: locked */
	SF_SET(b5, f6, 0);   /* CE_MODIFIED: SF_SET */
	SF_SET(b7, f1, 0);   /* CE_MODIFIED: SF_SET */
	OS_ENTER_CRITICAL();
	g_uiPeriodicFnShadow = g_uiPeriodicFn = AutoTest_Step;
	OS_EXIT_CRITICAL();
}
