/* 0x41B9C - auto test step (callback g_uiPeriodicFn while the test runs). State g_autoTestStep:
 * odd = a protection stage is being tested (1 59.S1, 3 59.S2, 5 27.S1, 7 27.S2, 9 81>S1,
 * 11 / 13 81>S2, 15 81<S1, 17 / 19 81<S2): the limit in the copy of the DSP block is ramped
 * towards the measured value until the DSP reports the trip (g_dspTripFlags bits), even = the
 * stage is done (report line, 30 s pause, limits restored). */
#include <stdint.h>
#include "me3k_enums.h"
#include "me3k/autotest.h"
#include "me3k/dsplink.h"
#include "me3k/lcd.h"
#include "me3k/util.h"
#include "me3k/battery.h"
#include "me3k/ui.h"
#include "me3k/state_flags.h"
#include "me3k/sys_flags.h"
#include "me3k/inv_status.h"
#include "me3k/events.h"
#include "me3k/os.h"
#include "menu.h"

typedef void (*Fn_t)(void);

/* NO BIN MATCH, SAME EFFECT (AutoTest_Step): same size; bic-r1 bit-clear shape of g_stateFlags in the original (five clears); everything else identical */
void AutoTest_Step(void)
{
	uint8_t r = 0;
	uint8_t param = 0;

	if (g_stateFlags.b7.f2) {
		r = Inv_NotRunning();
		if (r == 1) {
			g_autoTestTicks++;
			g_autoTestTicksCopy = g_autoTestTicks;
			if (g_autoTestTicks > 800) {
				g_autoTestTicks = 0;
				AutoTest_RunKeys();
				SF_SET(b7, f2, 0);   /* CE_MODIFIED: SF_SET */
			}
			return;
		}
		SF_SET(b7, f2, 0);   /* CE_MODIFIED: SF_SET */
		SF_SET(b6, autotest, 1);   /* CE_MODIFIED: SF_SET */
		g_autoTestTicks = 0;
	}
	SYSF_B2_SET(SYSF_B2_LIVE_SCREEN, 1);   /* CE_MODIFIED: locked */
	OS_ENTER_CRITICAL();
	g_uiPeriodicFnShadow = g_uiPeriodicFn;
	OS_EXIT_CRITICAL();
	if (g_autoTestStep == AUTOTEST_BEGIN) {
		g_autoTestStep = AUTOTEST_59_S1;
		LCD_DrawText(0, 0, k_txtTesting59S1, 0);
		SF_SET(b5, f6, 0);   /* CE_MODIFIED: SF_SET */
		param = 0;
		g_autoTestDir = 1;
	} else if (g_autoTestStep == AUTOTEST_59_S1) {
		if (g_at59S1Value - g_invStatus.gridV > g_autoTestVoltStep) {
			g_at59S1Value = g_at59S1Value - g_autoTestVoltStep;
		} else if (g_at59S1Value - g_invStatus.gridV > 10) {
			g_at59S1Value -= 8;
		} else {
			g_at59S1Value = g_invStatus.gridV - 5;
			SF_SET(b5, f6, 1);   /* CE_MODIFIED: SF_SET */
		}
		MemCopy16(g_autoTestDspParamsSaved, g_autoTestVoltLimits, 32);
		g_autoTestDspParamsSaved[ATLIM_STAGE + 1] = ATSTAGE_OVER_S1;
		g_autoTestDspParamsSaved[ATLIM_OVER_S1] = g_at59S1Value >> 8;
		g_autoTestDspParamsSaved[ATLIM_OVER_S1 + 1] = g_at59S1Value;
		param = DSPPARAM_VOLT;
		if (g_autoTestDir == 1) {
			g_autoTestDir = 0;
			AutoTest_Detail59(1);
		} else {
			g_autoTestDir = 1;
			LCD_DrawText(0, 0, k_txtTesting59S1, 0);
		}
	} else if (g_autoTestStep == AUTOTEST_59_S2) {
		if (g_at59S2Value - g_invStatus.gridV > g_autoTestVoltStep) {
			g_at59S2Value = g_at59S2Value - g_autoTestVoltStep;
		} else if (g_at59S2Value - g_invStatus.gridV > 10) {
			g_at59S2Value -= 8;
		} else {
			g_at59S2Value = g_invStatus.gridV - 5;
			SF_SET(b5, f6, 1);   /* CE_MODIFIED: SF_SET */
		}
		MemCopy16(g_autoTestDspParamsSaved, g_autoTestVoltLimits, 32);
		g_autoTestDspParamsSaved[ATLIM_STAGE + 1] = ATSTAGE_OVER_S2;
		g_autoTestDspParamsSaved[ATLIM_OVER_S2] = g_at59S2Value >> 8;
		g_autoTestDspParamsSaved[ATLIM_OVER_S2 + 1] = g_at59S2Value;
		param = DSPPARAM_VOLT;
		if (g_autoTestDir == 1) {
			g_autoTestDir = 0;
			AutoTest_Detail59(2);
		} else {
			g_autoTestDir = 1;
			LCD_DrawText(0, 0, k_txtTest59S2, 0);
		}
	} else if (g_autoTestStep == AUTOTEST_27_S1) {
		if (g_invStatus.gridV - g_at27S1Value > g_autoTestVoltStep) {
			g_at27S1Value = g_at27S1Value + g_autoTestVoltStep;
		} else if (g_invStatus.gridV - g_at27S1Value > 10) {
			g_at27S1Value += 8;
		} else {
			g_at27S1Value = g_invStatus.gridV + 5;
			SF_SET(b5, f6, 1);   /* CE_MODIFIED: SF_SET */
		}
		MemCopy16(g_autoTestDspParamsSaved, g_autoTestVoltLimits, 32);
		g_autoTestDspParamsSaved[ATLIM_STAGE + 1] = ATSTAGE_UNDER_S1;
		g_autoTestDspParamsSaved[ATLIM_UNDER_S1] = g_at27S1Value >> 8;
		g_autoTestDspParamsSaved[ATLIM_UNDER_S1 + 1] = g_at27S1Value;
		param = DSPPARAM_VOLT;
		if (g_autoTestDir == 1) {
			g_autoTestDir = 0;
			AutoTest_Detail27(1);
		} else {
			g_autoTestDir = 1;
			LCD_DrawText(0, 0, k_txtTest27S1, 0);
		}
	} else if (g_autoTestStep == AUTOTEST_27_S2) {
		if (g_invStatus.gridV - g_at27S2Value > g_autoTestVoltStep) {
			g_at27S2Value = g_at27S2Value + g_autoTestVoltStep;
		} else if (g_invStatus.gridV - g_at27S2Value > 10) {
			g_at27S2Value += 8;
		} else {
			g_at27S2Value = g_invStatus.gridV + 5;
			SF_SET(b5, f6, 1);   /* CE_MODIFIED: SF_SET */
		}
		MemCopy16(g_autoTestDspParamsSaved, g_autoTestVoltLimits, 32);
		g_autoTestDspParamsSaved[ATLIM_STAGE + 1] = ATSTAGE_UNDER_S2;
		g_autoTestDspParamsSaved[ATLIM_UNDER_S2] = g_at27S2Value >> 8;
		g_autoTestDspParamsSaved[ATLIM_UNDER_S2 + 1] = g_at27S2Value;
		param = DSPPARAM_VOLT;
		if (g_autoTestDir == 1) {
			g_autoTestDir = 0;
			AutoTest_Detail27(2);
		} else {
			g_autoTestDir = 1;
			LCD_DrawText(0, 0, k_txtTest27S2, 0);
		}
	} else if (g_autoTestStep == AUTOTEST_81OVER_S1) {
		if (g_at81oS1Value - g_invStatus.gridFreq > g_autoTestFreqStep) {
			g_at81oS1Value = g_at81oS1Value - g_autoTestFreqStep;
		} else if (g_at81oS1Value - g_invStatus.gridFreq > 3) {
			g_at81oS1Value -= 2;
		} else {
			g_at81oS1Value = g_invStatus.gridFreq - 5;
			SF_SET(b5, f6, 1);   /* CE_MODIFIED: SF_SET */
		}
		MemCopy16(g_autoTestDspParamsSaved, g_autoTestFreqLimits, 32);
		g_autoTestDspParamsSaved[ATLIM_STAGE + 1] = ATSTAGE_OVER_S1;
		g_autoTestDspParamsSaved[ATLIM_OVER_S1] = g_at81oS1Value >> 8;
		g_autoTestDspParamsSaved[ATLIM_OVER_S1 + 1] = g_at81oS1Value;
		param = DSPPARAM_FREQ;
		if (g_autoTestDir == 1) {
			g_autoTestDir = 0;
			AutoTest_Detail81Over(1);
		} else {
			g_autoTestDir = 1;
			LCD_DrawText(0, 0, k_txtTest81oS1, 0);
		}
	} else if (g_autoTestStep == AUTOTEST_81OVER_S2) {
		if (g_at81oS2Value - g_invStatus.gridFreq > g_autoTestFreqStep) {
			g_at81oS2Value = g_at81oS2Value - g_autoTestFreqStep;
		} else if (g_at81oS2Value - g_invStatus.gridFreq > 3) {
			g_at81oS2Value -= 2;
		} else {
			g_at81oS2Value = g_invStatus.gridFreq - 5;
			SF_SET(b5, f6, 1);   /* CE_MODIFIED: SF_SET */
		}
		MemCopy16(g_autoTestDspParamsSaved, g_autoTestFreqLimits, 32);
		g_autoTestDspParamsSaved[ATLIM_STAGE + 1] = ATSTAGE_OVER_S2;
		g_autoTestDspParamsSaved[ATLIM_OVER_S2] = g_at81oS2Value >> 8;
		g_autoTestDspParamsSaved[ATLIM_OVER_S2 + 1] = g_at81oS2Value;
		param = DSPPARAM_FREQ;
		if (g_autoTestDir == 1) {
			g_autoTestDir = 0;
			AutoTest_Detail81Over(2);
		} else {
			g_autoTestDir = 1;
			LCD_DrawText(0, 0, k_txtTest81oS2, 0);
		}
	} else if (g_autoTestStep == AUTOTEST_81OVER_S2B) {
		if (g_at81oS2bValue - g_invStatus.gridFreq > g_autoTestFreqStep) {
			g_at81oS2bValue = g_at81oS2bValue - g_autoTestFreqStep;
		} else if (g_at81oS2bValue - g_invStatus.gridFreq > 3) {
			g_at81oS2bValue -= 2;
		} else {
			g_at81oS2bValue = g_invStatus.gridFreq - 5;
			SF_SET(b5, f6, 1);   /* CE_MODIFIED: SF_SET */
		}
		MemCopy16(g_autoTestDspParamsSaved, g_autoTestFreqLimits, 32);
		g_autoTestDspParamsSaved[ATLIM_STAGE + 1] = ATSTAGE_OVER_S2;
		g_autoTestDspParamsSaved[ATLIM_OVER_S2] = g_at81oS2bValue >> 8;
		g_autoTestDspParamsSaved[ATLIM_OVER_S2 + 1] = g_at81oS2bValue;
		param = DSPPARAM_FREQ;
		if (g_autoTestDir == 1) {
			g_autoTestDir = 0;
			AutoTest_Detail81Over(3);
		} else {
			g_autoTestDir = 1;
			LCD_DrawText(0, 0, k_txtTest81oS2, 0);
		}
	} else if (g_autoTestStep == AUTOTEST_81UNDER_S1) {
		if (g_invStatus.gridFreq - g_at81uS1Value > g_autoTestFreqStep) {
			g_at81uS1Value = g_at81uS1Value + g_autoTestFreqStep;
		} else if (g_invStatus.gridFreq - g_at81uS1Value > 3) {
			g_at81uS1Value += 2;
		} else {
			g_at81uS1Value = g_invStatus.gridFreq + 5;
			SF_SET(b5, f6, 1);   /* CE_MODIFIED: SF_SET */
		}
		MemCopy16(g_autoTestDspParamsSaved, g_autoTestFreqLimits, 32);
		g_autoTestDspParamsSaved[ATLIM_STAGE + 1] = ATSTAGE_UNDER_S1;
		g_autoTestDspParamsSaved[ATLIM_UNDER_S1] = g_at81uS1Value >> 8;
		g_autoTestDspParamsSaved[ATLIM_UNDER_S1 + 1] = g_at81uS1Value;
		param = DSPPARAM_FREQ;
		if (g_autoTestDir == 1) {
			g_autoTestDir = 0;
			AutoTest_Detail81Under(1);
		} else {
			g_autoTestDir = 1;
			LCD_DrawText(0, 0, k_txtTest81uS1, 0);
		}
	} else if (g_autoTestStep == AUTOTEST_81UNDER_S2) {
		if (g_invStatus.gridFreq - g_at81uS2Value > g_autoTestFreqStep) {
			g_at81uS2Value = g_at81uS2Value + g_autoTestFreqStep;
		} else if (g_invStatus.gridFreq - g_at81uS2Value > 3) {
			g_at81uS2Value += 2;
		} else {
			g_at81uS2Value = g_invStatus.gridFreq + 5;
			SF_SET(b5, f6, 1);   /* CE_MODIFIED: SF_SET */
		}
		MemCopy16(g_autoTestDspParamsSaved, g_autoTestFreqLimits, 32);
		g_autoTestDspParamsSaved[ATLIM_STAGE + 1] = ATSTAGE_UNDER_S2;
		g_autoTestDspParamsSaved[ATLIM_UNDER_S2] = g_at81uS2Value >> 8;
		g_autoTestDspParamsSaved[ATLIM_UNDER_S2 + 1] = g_at81uS2Value;
		param = DSPPARAM_FREQ;
		if (g_autoTestDir == 1) {
			g_autoTestDir = 0;
			AutoTest_Detail81Under(2);
		} else {
			g_autoTestDir = 1;
			LCD_DrawText(0, 0, k_txtTest81uS2, 0);
		}
	} else if (g_autoTestStep == AUTOTEST_81UNDER_S2B) {
		if (g_invStatus.gridFreq - g_at81uS2bValue > g_autoTestFreqStep) {
			g_at81uS2bValue = g_at81uS2bValue + g_autoTestFreqStep;
		} else if (g_invStatus.gridFreq - g_at81uS2bValue > 3) {
			g_at81uS2bValue += 2;
		} else {
			g_at81uS2bValue = g_invStatus.gridFreq + 5;
			SF_SET(b5, f6, 1);   /* CE_MODIFIED: SF_SET */
		}
		MemCopy16(g_autoTestDspParamsSaved, g_autoTestFreqLimits, 32);
		g_autoTestDspParamsSaved[ATLIM_STAGE + 1] = ATSTAGE_UNDER_S2;
		g_autoTestDspParamsSaved[ATLIM_UNDER_S2] = g_at81uS2bValue >> 8;
		g_autoTestDspParamsSaved[ATLIM_UNDER_S2 + 1] = g_at81uS2bValue;
		param = DSPPARAM_FREQ;
		if (g_autoTestDir == 1) {
			g_autoTestDir = 0;
			AutoTest_Detail81Under(3);
		} else {
			g_autoTestDir = 1;
			LCD_DrawText(0, 0, k_txtTest81uS2, 0);
		}
	} else if (g_autoTestStep == AUTOTEST_59_S1_DONE || g_autoTestStep == AUTOTEST_59_S2_DONE
		|| g_autoTestStep == AUTOTEST_27_S1_DONE || g_autoTestStep == AUTOTEST_27_S2_DONE
		|| g_autoTestStep == AUTOTEST_81OVER_S1_DONE || g_autoTestStep == AUTOTEST_81OVER_S2_DONE
		|| g_autoTestStep == AUTOTEST_81UNDER_S1_DONE || g_autoTestStep == AUTOTEST_81UNDER_S2_DONE
		|| g_autoTestStep == AUTOTEST_81OVER_S2B_DONE || g_autoTestStep == AUTOTEST_81UNDER_S2B_DONE) {
		g_autoTestTimer = 30;
		AutoTest_StepDone();
		SF_SET(b7, f2, 1);   /* CE_MODIFIED: SF_SET */
		SF_SET(b6, autotest, 0);   /* CE_MODIFIED: SF_SET */
		param = 0;
		g_autoTestDir = 1;
	}
	if (param) {
		r = DspParam_Write(param, g_autoTestDspParamsSaved);
		g_canIrqCount++;
		if (r) {
			g_canErrCount++;
			r = DspParam_Write(param, g_autoTestDspParamsSaved);
			g_canIrqCount++;
			if (r)
				g_canErrCount++;
		}
	}
	if (g_stateFlags.b5.f6) {
		SF_SET(b5, f6, 0);   /* CE_MODIFIED: SF_SET */
		ILink_Exchange();
		if (g_invStatus.state == INVSTATE_FAULT) {
			if (g_autoTestStep == AUTOTEST_59_S1) {
				if (((const uint8_t *)g_dspTripFlags)[0] & ATTRIP_GRID_OVP) {
					g_autoTestStep = AUTOTEST_59_S1_DONE;
					param = 0;
					r = DspParam_Write(DSPPARAM_VOLT, g_autoTestVoltLimits);
					g_canIrqCount++;
					if (r) {
						g_canErrCount++;
						r = DspParam_Write(DSPPARAM_VOLT, g_autoTestVoltLimits);
						g_canIrqCount++;
					}
				}
			} else if (g_autoTestStep == AUTOTEST_59_S2) {
				if (((const uint8_t *)g_dspTripFlags)[0] & ATTRIP_GRID_OVP) {
					g_autoTestStep = AUTOTEST_59_S2_DONE;
					param = 0;
					r = DspParam_Write(DSPPARAM_VOLT, g_autoTestVoltLimits);
					g_canIrqCount++;
					if (r) {
						g_canErrCount++;
						r = DspParam_Write(DSPPARAM_VOLT, g_autoTestVoltLimits);
						g_canIrqCount++;
					}
				}
			} else if (g_autoTestStep == AUTOTEST_27_S1) {
				if (((const uint8_t *)g_dspTripFlags)[0] & ATTRIP_GRID_UVP) {
					g_autoTestStep = AUTOTEST_27_S1_DONE;
					param = 0;
					r = DspParam_Write(DSPPARAM_VOLT, g_autoTestVoltLimits);
					g_canIrqCount++;
					if (r) {
						g_canErrCount++;
						r = DspParam_Write(DSPPARAM_VOLT, g_autoTestVoltLimits);
						g_canIrqCount++;
					}
				}
			} else if (g_autoTestStep == AUTOTEST_27_S2) {
				if (((const uint8_t *)g_dspTripFlags)[0] & ATTRIP_GRID_UVP) {
					g_autoTestStep = AUTOTEST_27_S2_DONE;
					param = 0;
					r = DspParam_Write(DSPPARAM_VOLT, g_autoTestVoltLimits);
					g_canIrqCount++;
					if (r) {
						g_canErrCount++;
						r = DspParam_Write(DSPPARAM_VOLT, g_autoTestVoltLimits);
						g_canIrqCount++;
					}
				}
			} else if (g_autoTestStep == AUTOTEST_81OVER_S1) {
				if (((const uint8_t *)g_dspTripFlags)[0] & ATTRIP_GRID_OFP) {
					g_autoTestStep = AUTOTEST_81OVER_S1_DONE;
					param = 0;
					r = DspParam_Write(DSPPARAM_FREQ, g_autoTestFreqLimits);
					g_canIrqCount++;
					if (r) {
						g_canErrCount++;
						r = DspParam_Write(DSPPARAM_FREQ, g_autoTestFreqLimits);
						g_canIrqCount++;
					}
				}
			} else if (g_autoTestStep == AUTOTEST_81OVER_S2) {
				if (((const uint8_t *)g_dspTripFlags)[0] & ATTRIP_GRID_OFP) {
					g_autoTestStep = AUTOTEST_81OVER_S2_DONE;
					param = 0;
					r = DspParam_Write(DSPPARAM_FREQ, g_autoTestFreqLimits);
					g_canIrqCount++;
					if (r) {
						g_canErrCount++;
						r = DspParam_Write(DSPPARAM_FREQ, g_autoTestFreqLimits);
						g_canIrqCount++;
					}
				}
			} else if (g_autoTestStep == AUTOTEST_81OVER_S2B) {
				if (((const uint8_t *)g_dspTripFlags)[0] & ATTRIP_GRID_OFP) {
					g_autoTestStep = AUTOTEST_81OVER_S2B_DONE;
					param = 0;
					r = DspParam_Write(DSPPARAM_FREQ, g_autoTestFreqLimits);
					g_canIrqCount++;
					if (r) {
						g_canErrCount++;
						r = DspParam_Write(DSPPARAM_FREQ, g_autoTestFreqLimits);
						g_canIrqCount++;
					}
				}
			} else if (g_autoTestStep == AUTOTEST_81UNDER_S1) {
				if (((const uint8_t *)g_dspTripFlags)[0] & ATTRIP_GRID_UFP) {
					g_autoTestStep = AUTOTEST_81UNDER_S1_DONE;
					param = 0;
					r = DspParam_Write(DSPPARAM_FREQ, g_autoTestFreqLimits);
					g_canIrqCount++;
					if (r) {
						g_canErrCount++;
						r = DspParam_Write(DSPPARAM_FREQ, g_autoTestFreqLimits);
						g_canIrqCount++;
					}
				}
			} else if (g_autoTestStep == AUTOTEST_81UNDER_S2) {
				if (((const uint8_t *)g_dspTripFlags)[0] & ATTRIP_GRID_UFP) {
					g_autoTestStep = AUTOTEST_81UNDER_S2_DONE;
					param = 0;
					r = DspParam_Write(DSPPARAM_FREQ, g_autoTestFreqLimits);
					g_canIrqCount++;
					if (r) {
						g_canErrCount++;
						r = DspParam_Write(DSPPARAM_FREQ, g_autoTestFreqLimits);
						g_canIrqCount++;
					}
				}
			} else if (g_autoTestStep == AUTOTEST_81UNDER_S2B) {
				if (((const uint8_t *)g_dspTripFlags)[0] & ATTRIP_GRID_UFP) {
					g_autoTestStep = AUTOTEST_81UNDER_S2B_DONE;
					param = 0;
					r = DspParam_Write(DSPPARAM_FREQ, g_autoTestFreqLimits);
					g_canIrqCount++;
					if (r) {
						g_canErrCount++;
						r = DspParam_Write(DSPPARAM_FREQ, g_autoTestFreqLimits);
						g_canIrqCount++;
					}
				}
			}
			if (r)
				g_canErrCount += 101;
		}
	}
}
