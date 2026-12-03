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
#include "me3k/as_built.h"
#include "me3k/sys_flags.h"
#include "me3k/inv_status.h"
#include "me3k/events.h"
ME3K_AS_BUILT_DATA(StateFlagsAlign1_t, g_stateFlagsAlign1, g_stateFlags);   /* byte-aligned view; see me3k/state_flags.h */

#define u8  uint8_t
#define u16 uint16_t
#define u32 uint32_t

void __svc(0) OS_Svc(int op);
typedef void (*Fn_t)(void);
extern Fn_t g_uiPeriodicFn, maybe_g_uiPeriodicFnPrev;   /* 0x2007C050 0x2007C054 */

/* NO BIN MATCH, SAME EFFECT (AutoTest_Step): same size; bic-r1 bit-clear shape of g_stateFlags in the original (five clears); everything else identical */
void AutoTest_Step(void)
{
	u8 r = 0;
	u8 param = 0;

	if (g_stateFlagsAlign1.b7.f2) {
		r = Inv_NotRunning();
		if (r == 1) {
			g_autoTestTicks++;
			g_autoTestTicksCopy = g_autoTestTicks;
			if (g_autoTestTicks > 800) {
				g_autoTestTicks = 0;
				AutoTest_RunKeys();
				g_stateFlagsAlign1.b7.f2 = 0;
			}
			return;
		}
		g_stateFlagsAlign1.b7.f2 = 0;
		g_stateFlagsAlign1.b6.autotest = 1;
		g_autoTestTicks = 0;
	}
	g_sysFlags.b2.liveScreen = 1;
	OS_Svc(2);
	maybe_g_uiPeriodicFnPrev = g_uiPeriodicFn;
	OS_Svc(3);
	if (g_autoTestStep == 0) {
		g_autoTestStep = 1;
		LCD_DrawText(0, 0, k_txtTesting59S1, 0);
		g_stateFlagsAlign1.b5.f6 = 0;
		param = 0;
		g_autoTestDir = 1;
	} else if (g_autoTestStep == 1) {
		if (likely_g_at59S1Value - g_invStatus.gridV > g_autoTestVoltStep) {
			likely_g_at59S1Value = likely_g_at59S1Value - g_autoTestVoltStep;
		} else if (likely_g_at59S1Value - g_invStatus.gridV > 10) {
			likely_g_at59S1Value -= 8;
		} else {
			likely_g_at59S1Value = g_invStatus.gridV - 5;
			g_stateFlagsAlign1.b5.f6 = 1;
		}
		MemCopy16(g_autoTestDspParamsSaved, likely_g_autoTestVoltLimits, 32);
		g_autoTestDspParamsSaved[1] = 1;
		g_autoTestDspParamsSaved[2] = likely_g_at59S1Value >> 8;
		g_autoTestDspParamsSaved[2 + 1] = likely_g_at59S1Value;
		param = 49;
		if (g_autoTestDir == 1) {
			g_autoTestDir = 0;
			AutoTest_Detail59(1);
		} else {
			g_autoTestDir = 1;
			LCD_DrawText(0, 0, k_txtTesting59S1, 0);
		}
	} else if (g_autoTestStep == 3) {
		if (likely_g_at59S2Value - g_invStatus.gridV > g_autoTestVoltStep) {
			likely_g_at59S2Value = likely_g_at59S2Value - g_autoTestVoltStep;
		} else if (likely_g_at59S2Value - g_invStatus.gridV > 10) {
			likely_g_at59S2Value -= 8;
		} else {
			likely_g_at59S2Value = g_invStatus.gridV - 5;
			g_stateFlagsAlign1.b5.f6 = 1;
		}
		MemCopy16(g_autoTestDspParamsSaved, likely_g_autoTestVoltLimits, 32);
		g_autoTestDspParamsSaved[1] = 2;
		g_autoTestDspParamsSaved[6] = likely_g_at59S2Value >> 8;
		g_autoTestDspParamsSaved[6 + 1] = likely_g_at59S2Value;
		param = 49;
		if (g_autoTestDir == 1) {
			g_autoTestDir = 0;
			AutoTest_Detail59(2);
		} else {
			g_autoTestDir = 1;
			LCD_DrawText(0, 0, k_txtTest59S2, 0);
		}
	} else if (g_autoTestStep == 5) {
		if (g_invStatus.gridV - likely_g_at27S1Value > g_autoTestVoltStep) {
			likely_g_at27S1Value = likely_g_at27S1Value + g_autoTestVoltStep;
		} else if (g_invStatus.gridV - likely_g_at27S1Value > 10) {
			likely_g_at27S1Value += 8;
		} else {
			likely_g_at27S1Value = g_invStatus.gridV + 5;
			g_stateFlagsAlign1.b5.f6 = 1;
		}
		MemCopy16(g_autoTestDspParamsSaved, likely_g_autoTestVoltLimits, 32);
		g_autoTestDspParamsSaved[1] = 4;
		g_autoTestDspParamsSaved[10] = likely_g_at27S1Value >> 8;
		g_autoTestDspParamsSaved[10 + 1] = likely_g_at27S1Value;
		param = 49;
		if (g_autoTestDir == 1) {
			g_autoTestDir = 0;
			AutoTest_Detail27(1);
		} else {
			g_autoTestDir = 1;
			LCD_DrawText(0, 0, k_txtTest27S1, 0);
		}
	} else if (g_autoTestStep == 7) {
		if (g_invStatus.gridV - likely_g_at27S2Value > g_autoTestVoltStep) {
			likely_g_at27S2Value = likely_g_at27S2Value + g_autoTestVoltStep;
		} else if (g_invStatus.gridV - likely_g_at27S2Value > 10) {
			likely_g_at27S2Value += 8;
		} else {
			likely_g_at27S2Value = g_invStatus.gridV + 5;
			g_stateFlagsAlign1.b5.f6 = 1;
		}
		MemCopy16(g_autoTestDspParamsSaved, likely_g_autoTestVoltLimits, 32);
		g_autoTestDspParamsSaved[1] = 8;
		g_autoTestDspParamsSaved[14] = likely_g_at27S2Value >> 8;
		g_autoTestDspParamsSaved[14 + 1] = likely_g_at27S2Value;
		param = 49;
		if (g_autoTestDir == 1) {
			g_autoTestDir = 0;
			AutoTest_Detail27(2);
		} else {
			g_autoTestDir = 1;
			LCD_DrawText(0, 0, k_txtTest27S2, 0);
		}
	} else if (g_autoTestStep == 9) {
		if (likely_g_at81oS1Value - g_invStatus.gridFreq > g_autoTestFreqStep) {
			likely_g_at81oS1Value = likely_g_at81oS1Value - g_autoTestFreqStep;
		} else if (likely_g_at81oS1Value - g_invStatus.gridFreq > 3) {
			likely_g_at81oS1Value -= 2;
		} else {
			likely_g_at81oS1Value = g_invStatus.gridFreq - 5;
			g_stateFlagsAlign1.b5.f6 = 1;
		}
		MemCopy16(g_autoTestDspParamsSaved, likely_g_autoTestFreqLimits, 32);
		g_autoTestDspParamsSaved[1] = 1;
		g_autoTestDspParamsSaved[2] = likely_g_at81oS1Value >> 8;
		g_autoTestDspParamsSaved[2 + 1] = likely_g_at81oS1Value;
		param = 50;
		if (g_autoTestDir == 1) {
			g_autoTestDir = 0;
			AutoTest_Detail81Over(1);
		} else {
			g_autoTestDir = 1;
			LCD_DrawText(0, 0, k_txtTest81oS1, 0);
		}
	} else if (g_autoTestStep == 11) {
		if (likely_g_at81oS2Value - g_invStatus.gridFreq > g_autoTestFreqStep) {
			likely_g_at81oS2Value = likely_g_at81oS2Value - g_autoTestFreqStep;
		} else if (likely_g_at81oS2Value - g_invStatus.gridFreq > 3) {
			likely_g_at81oS2Value -= 2;
		} else {
			likely_g_at81oS2Value = g_invStatus.gridFreq - 5;
			g_stateFlagsAlign1.b5.f6 = 1;
		}
		MemCopy16(g_autoTestDspParamsSaved, likely_g_autoTestFreqLimits, 32);
		g_autoTestDspParamsSaved[1] = 2;
		g_autoTestDspParamsSaved[6] = likely_g_at81oS2Value >> 8;
		g_autoTestDspParamsSaved[6 + 1] = likely_g_at81oS2Value;
		param = 50;
		if (g_autoTestDir == 1) {
			g_autoTestDir = 0;
			AutoTest_Detail81Over(2);
		} else {
			g_autoTestDir = 1;
			LCD_DrawText(0, 0, k_txtTest81oS2, 0);
		}
	} else if (g_autoTestStep == 13) {
		if (likely_g_at81oS2bValue - g_invStatus.gridFreq > g_autoTestFreqStep) {
			likely_g_at81oS2bValue = likely_g_at81oS2bValue - g_autoTestFreqStep;
		} else if (likely_g_at81oS2bValue - g_invStatus.gridFreq > 3) {
			likely_g_at81oS2bValue -= 2;
		} else {
			likely_g_at81oS2bValue = g_invStatus.gridFreq - 5;
			g_stateFlagsAlign1.b5.f6 = 1;
		}
		MemCopy16(g_autoTestDspParamsSaved, likely_g_autoTestFreqLimits, 32);
		g_autoTestDspParamsSaved[1] = 2;
		g_autoTestDspParamsSaved[6] = likely_g_at81oS2bValue >> 8;
		g_autoTestDspParamsSaved[6 + 1] = likely_g_at81oS2bValue;
		param = 50;
		if (g_autoTestDir == 1) {
			g_autoTestDir = 0;
			AutoTest_Detail81Over(3);
		} else {
			g_autoTestDir = 1;
			LCD_DrawText(0, 0, k_txtTest81oS2, 0);
		}
	} else if (g_autoTestStep == 15) {
		if (g_invStatus.gridFreq - likely_g_at81uS1Value > g_autoTestFreqStep) {
			likely_g_at81uS1Value = likely_g_at81uS1Value + g_autoTestFreqStep;
		} else if (g_invStatus.gridFreq - likely_g_at81uS1Value > 3) {
			likely_g_at81uS1Value += 2;
		} else {
			likely_g_at81uS1Value = g_invStatus.gridFreq + 5;
			g_stateFlagsAlign1.b5.f6 = 1;
		}
		MemCopy16(g_autoTestDspParamsSaved, likely_g_autoTestFreqLimits, 32);
		g_autoTestDspParamsSaved[1] = 4;
		g_autoTestDspParamsSaved[10] = likely_g_at81uS1Value >> 8;
		g_autoTestDspParamsSaved[10 + 1] = likely_g_at81uS1Value;
		param = 50;
		if (g_autoTestDir == 1) {
			g_autoTestDir = 0;
			AutoTest_Detail81Under(1);
		} else {
			g_autoTestDir = 1;
			LCD_DrawText(0, 0, k_txtTest81uS1, 0);
		}
	} else if (g_autoTestStep == 17) {
		if (g_invStatus.gridFreq - likely_g_at81uS2Value > g_autoTestFreqStep) {
			likely_g_at81uS2Value = likely_g_at81uS2Value + g_autoTestFreqStep;
		} else if (g_invStatus.gridFreq - likely_g_at81uS2Value > 3) {
			likely_g_at81uS2Value += 2;
		} else {
			likely_g_at81uS2Value = g_invStatus.gridFreq + 5;
			g_stateFlagsAlign1.b5.f6 = 1;
		}
		MemCopy16(g_autoTestDspParamsSaved, likely_g_autoTestFreqLimits, 32);
		g_autoTestDspParamsSaved[1] = 8;
		g_autoTestDspParamsSaved[14] = likely_g_at81uS2Value >> 8;
		g_autoTestDspParamsSaved[14 + 1] = likely_g_at81uS2Value;
		param = 50;
		if (g_autoTestDir == 1) {
			g_autoTestDir = 0;
			AutoTest_Detail81Under(2);
		} else {
			g_autoTestDir = 1;
			LCD_DrawText(0, 0, k_txtTest81uS2, 0);
		}
	} else if (g_autoTestStep == 19) {
		if (g_invStatus.gridFreq - likely_g_at81uS2bValue > g_autoTestFreqStep) {
			likely_g_at81uS2bValue = likely_g_at81uS2bValue + g_autoTestFreqStep;
		} else if (g_invStatus.gridFreq - likely_g_at81uS2bValue > 3) {
			likely_g_at81uS2bValue += 2;
		} else {
			likely_g_at81uS2bValue = g_invStatus.gridFreq + 5;
			g_stateFlagsAlign1.b5.f6 = 1;
		}
		MemCopy16(g_autoTestDspParamsSaved, likely_g_autoTestFreqLimits, 32);
		g_autoTestDspParamsSaved[1] = 8;
		g_autoTestDspParamsSaved[14] = likely_g_at81uS2bValue >> 8;
		g_autoTestDspParamsSaved[14 + 1] = likely_g_at81uS2bValue;
		param = 50;
		if (g_autoTestDir == 1) {
			g_autoTestDir = 0;
			AutoTest_Detail81Under(3);
		} else {
			g_autoTestDir = 1;
			LCD_DrawText(0, 0, k_txtTest81uS2, 0);
		}
	} else if (g_autoTestStep == 2 || g_autoTestStep == 4 || g_autoTestStep == 6 || g_autoTestStep == 8
		|| g_autoTestStep == 10 || g_autoTestStep == 12 || g_autoTestStep == 16 || g_autoTestStep == 18
		|| g_autoTestStep == 14 || g_autoTestStep == 20) {
		g_autoTestTimer = 30;
		likely_AutoTest_StepDone();
		g_stateFlagsAlign1.b7.f2 = 1;
		g_stateFlagsAlign1.b6.autotest = 0;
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
	if (g_stateFlagsAlign1.b5.f6) {
		g_stateFlagsAlign1.b5.f6 = 0;
		ILink_Exchange();
		if (g_invStatus.state == INVSTATE_FAULT) {
			if (g_autoTestStep == 1) {
				if (((const uint8_t *)g_dspTripFlags)[0] & 1) {
					g_autoTestStep = 2;
					param = 0;
					r = DspParam_Write(49, likely_g_autoTestVoltLimits);
					g_canIrqCount++;
					if (r) {
						g_canErrCount++;
						r = DspParam_Write(49, likely_g_autoTestVoltLimits);
						g_canIrqCount++;
					}
				}
			} else if (g_autoTestStep == 3) {
				if (((const uint8_t *)g_dspTripFlags)[0] & 1) {
					g_autoTestStep = 4;
					param = 0;
					r = DspParam_Write(49, likely_g_autoTestVoltLimits);
					g_canIrqCount++;
					if (r) {
						g_canErrCount++;
						r = DspParam_Write(49, likely_g_autoTestVoltLimits);
						g_canIrqCount++;
					}
				}
			} else if (g_autoTestStep == 5) {
				if (((const uint8_t *)g_dspTripFlags)[0] & 2) {
					g_autoTestStep = 6;
					param = 0;
					r = DspParam_Write(49, likely_g_autoTestVoltLimits);
					g_canIrqCount++;
					if (r) {
						g_canErrCount++;
						r = DspParam_Write(49, likely_g_autoTestVoltLimits);
						g_canIrqCount++;
					}
				}
			} else if (g_autoTestStep == 7) {
				if (((const uint8_t *)g_dspTripFlags)[0] & 2) {
					g_autoTestStep = 8;
					param = 0;
					r = DspParam_Write(49, likely_g_autoTestVoltLimits);
					g_canIrqCount++;
					if (r) {
						g_canErrCount++;
						r = DspParam_Write(49, likely_g_autoTestVoltLimits);
						g_canIrqCount++;
					}
				}
			} else if (g_autoTestStep == 9) {
				if (((const uint8_t *)g_dspTripFlags)[0] & 4) {
					g_autoTestStep = 10;
					param = 0;
					r = DspParam_Write(50, likely_g_autoTestFreqLimits);
					g_canIrqCount++;
					if (r) {
						g_canErrCount++;
						r = DspParam_Write(50, likely_g_autoTestFreqLimits);
						g_canIrqCount++;
					}
				}
			} else if (g_autoTestStep == 11) {
				if (((const uint8_t *)g_dspTripFlags)[0] & 4) {
					g_autoTestStep = 12;
					param = 0;
					r = DspParam_Write(50, likely_g_autoTestFreqLimits);
					g_canIrqCount++;
					if (r) {
						g_canErrCount++;
						r = DspParam_Write(50, likely_g_autoTestFreqLimits);
						g_canIrqCount++;
					}
				}
			} else if (g_autoTestStep == 13) {
				if (((const uint8_t *)g_dspTripFlags)[0] & 4) {
					g_autoTestStep = 14;
					param = 0;
					r = DspParam_Write(50, likely_g_autoTestFreqLimits);
					g_canIrqCount++;
					if (r) {
						g_canErrCount++;
						r = DspParam_Write(50, likely_g_autoTestFreqLimits);
						g_canIrqCount++;
					}
				}
			} else if (g_autoTestStep == 15) {
				if (((const uint8_t *)g_dspTripFlags)[0] & 8) {
					g_autoTestStep = 16;
					param = 0;
					r = DspParam_Write(50, likely_g_autoTestFreqLimits);
					g_canIrqCount++;
					if (r) {
						g_canErrCount++;
						r = DspParam_Write(50, likely_g_autoTestFreqLimits);
						g_canIrqCount++;
					}
				}
			} else if (g_autoTestStep == 17) {
				if (((const uint8_t *)g_dspTripFlags)[0] & 8) {
					g_autoTestStep = 18;
					param = 0;
					r = DspParam_Write(50, likely_g_autoTestFreqLimits);
					g_canIrqCount++;
					if (r) {
						g_canErrCount++;
						r = DspParam_Write(50, likely_g_autoTestFreqLimits);
						g_canIrqCount++;
					}
				}
			} else if (g_autoTestStep == 19) {
				if (((const uint8_t *)g_dspTripFlags)[0] & 8) {
					g_autoTestStep = 20;
					param = 0;
					r = DspParam_Write(50, likely_g_autoTestFreqLimits);
					g_canIrqCount++;
					if (r) {
						g_canErrCount++;
						r = DspParam_Write(50, likely_g_autoTestFreqLimits);
						g_canIrqCount++;
					}
				}
			}
			if (r)
				g_canErrCount += 101;
		}
	}
}
