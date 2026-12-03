/* 0x41B9C - auto test step (callback g_uiPeriodicFn while the test runs). State g_autoTestStep:
 * odd = a protection stage is being tested (1 59.S1, 3 59.S2, 5 27.S1, 7 27.S2, 9 81>S1,
 * 11 / 13 81>S2, 15 81<S1, 17 / 19 81<S2): the limit in the copy of the DSP block is ramped
 * towards the measured value until the DSP reports the trip (g_dspTripFlags bits), even = the
 * stage is done (report line, 30 s pause, limits restored). */
#include <stdint.h>
#include "me3k_enums.h"

#define u8  uint8_t
#define u16 uint16_t
#define u32 uint32_t

void __svc(0) OS_Svc(int op);
typedef void (*Fn_t)(void);
extern struct { u8 b0, b1; u8 f2_0 : 1; u8 inMenu : 1; u8 f2_2 : 6; u8 b3; } g_sysFlags;
extern struct {
	u8 b[5];
	struct { u8 f0 : 6; u8 f6 : 1; u8 f7 : 1; } b5;
	struct { u8 f0 : 6; u8 autotest : 1; u8 autotestBegin1 : 1; } b6;
	struct { u8 f0 : 2; u8 f2 : 1; u8 f3 : 5; } b7;
} g_stateFlags;   /* 0x100014B0 */
extern struct { u16 w0; u8 b[0x1A]; u16 w1c; u16 w1e; } g_invStatus;   /* 0x100014D6 */
extern struct { u8 f0 : 1; u8 f1 : 1; u8 f2 : 1; u8 f3 : 1; u8 f4 : 4; } g_dspTripFlags;   /* 0x100014CC trip flags from the DSP */
extern u8 likely_g_autoTestVoltLimits[32], likely_g_autoTestFreqLimits[32], g_autoTestDspParamsSaved[32];   /* 0x10000DC8 0x10000DE8 0x10005DF0 */
extern u16 g_autoTestTicks, g_autoTestVoltStep, g_autoTestFreqStep, g_autoTestTimer;   /* 0x1000043A 0x10000432 0x10000430 0x2007C06E */
extern u8 g_autoTestDir, g_autoTestStep;   /* 0x10000438 0x2007C06C */
extern u32 g_autoTestTicksCopy;   /* 0x2007C1CC */
extern u16 likely_g_at59S1Value, likely_g_at59S2Value, likely_g_at27S1Value, likely_g_at27S2Value;   /* 0x2007C070 0x2007C074 0x2007C078 0x2007C07C */
extern u16 likely_g_at81oS1Value, likely_g_at81oS2Value, likely_g_at81oS2bValue, likely_g_at81uS1Value, likely_g_at81uS2Value, likely_g_at81uS2bValue;   /* 0x2007C080 0x2007C084 0x2007C096 0x2007C088 0x2007C08C 0x2007C094 */
extern Fn_t g_uiPeriodicFn, maybe_g_uiPeriodicFnPrev;   /* 0x2007C050 0x2007C054 */
extern u32 g_canIrqCount, g_canErrCount;
extern const char k_txtTesting59S1[];          /* 0x636FB "Testing 59.S1...      " */
extern const char k_txtTest59S2[], k_txtTest27S1[], k_txtTest27S2[], k_txtTest81oS1[], k_txtTest81oS2[];
extern const char k_txtTest81uS1[], k_txtTest81uS2[];
extern u8 Inv_NotRunning(void);   /* 0x1C23C */
extern void AutoTest_RunKeys(void);   /* 0x25BF0 */
extern u8 LCD_DrawText(u8 col, u8 row, const char *s, u8 inv);
extern void MemCopy16(void *dst, const void *src, u16 n);
extern void AutoTest_Detail27S1(u8 n), AutoTest_Detail27S2(u8 n), AutoTest_Detail81oS1(u8 n), AutoTest_Detail81uS1(u8 n);   /* 0x1F3B0 0x1F560 0x1EFB8 0x1F1B4 */
extern void likely_AutoTest_StepDone(void);
extern u8 DspParam_Write(u8 id, u8 *buf);
extern void ILink_Exchange(void);   /* 0x3EDFC */

/* NO BIN MATCH, SAME EFFECT (AutoTest_Step): same size; bic-r1 bit-clear shape of g_stateFlags in the original (five clears); everything else identical */
void AutoTest_Step(void)
{
	u8 r = 0;
	u8 param = 0;

	if (g_stateFlags.b7.f2) {
		r = Inv_NotRunning();
		if (r == 1) {
			g_autoTestTicks++;
			g_autoTestTicksCopy = g_autoTestTicks;
			if (g_autoTestTicks > 800) {
				g_autoTestTicks = 0;
				AutoTest_RunKeys();
				g_stateFlags.b7.f2 = 0;
			}
			return;
		}
		g_stateFlags.b7.f2 = 0;
		g_stateFlags.b6.autotest = 1;
		g_autoTestTicks = 0;
	}
	g_sysFlags.inMenu = 1;
	OS_Svc(2);
	maybe_g_uiPeriodicFnPrev = g_uiPeriodicFn;
	OS_Svc(3);
	if (g_autoTestStep == 0) {
		g_autoTestStep = 1;
		LCD_DrawText(0, 0, k_txtTesting59S1, 0);
		g_stateFlags.b5.f6 = 0;
		param = 0;
		g_autoTestDir = 1;
	} else if (g_autoTestStep == 1) {
		if (likely_g_at59S1Value - g_invStatus.w1e > g_autoTestVoltStep) {
			likely_g_at59S1Value = likely_g_at59S1Value - g_autoTestVoltStep;
		} else if (likely_g_at59S1Value - g_invStatus.w1e > 10) {
			likely_g_at59S1Value -= 8;
		} else {
			likely_g_at59S1Value = g_invStatus.w1e - 5;
			g_stateFlags.b5.f6 = 1;
		}
		MemCopy16(g_autoTestDspParamsSaved, likely_g_autoTestVoltLimits, 32);
		g_autoTestDspParamsSaved[1] = 1;
		g_autoTestDspParamsSaved[2] = likely_g_at59S1Value >> 8;
		g_autoTestDspParamsSaved[2 + 1] = likely_g_at59S1Value;
		param = 49;
		if (g_autoTestDir == 1) {
			g_autoTestDir = 0;
			AutoTest_Detail27S1(1);
		} else {
			g_autoTestDir = 1;
			LCD_DrawText(0, 0, k_txtTesting59S1, 0);
		}
	} else if (g_autoTestStep == 3) {
		if (likely_g_at59S2Value - g_invStatus.w1e > g_autoTestVoltStep) {
			likely_g_at59S2Value = likely_g_at59S2Value - g_autoTestVoltStep;
		} else if (likely_g_at59S2Value - g_invStatus.w1e > 10) {
			likely_g_at59S2Value -= 8;
		} else {
			likely_g_at59S2Value = g_invStatus.w1e - 5;
			g_stateFlags.b5.f6 = 1;
		}
		MemCopy16(g_autoTestDspParamsSaved, likely_g_autoTestVoltLimits, 32);
		g_autoTestDspParamsSaved[1] = 2;
		g_autoTestDspParamsSaved[6] = likely_g_at59S2Value >> 8;
		g_autoTestDspParamsSaved[6 + 1] = likely_g_at59S2Value;
		param = 49;
		if (g_autoTestDir == 1) {
			g_autoTestDir = 0;
			AutoTest_Detail27S1(2);
		} else {
			g_autoTestDir = 1;
			LCD_DrawText(0, 0, k_txtTest59S2, 0);
		}
	} else if (g_autoTestStep == 5) {
		if (g_invStatus.w1e - likely_g_at27S1Value > g_autoTestVoltStep) {
			likely_g_at27S1Value = likely_g_at27S1Value + g_autoTestVoltStep;
		} else if (g_invStatus.w1e - likely_g_at27S1Value > 10) {
			likely_g_at27S1Value += 8;
		} else {
			likely_g_at27S1Value = g_invStatus.w1e + 5;
			g_stateFlags.b5.f6 = 1;
		}
		MemCopy16(g_autoTestDspParamsSaved, likely_g_autoTestVoltLimits, 32);
		g_autoTestDspParamsSaved[1] = 4;
		g_autoTestDspParamsSaved[10] = likely_g_at27S1Value >> 8;
		g_autoTestDspParamsSaved[10 + 1] = likely_g_at27S1Value;
		param = 49;
		if (g_autoTestDir == 1) {
			g_autoTestDir = 0;
			AutoTest_Detail27S2(1);
		} else {
			g_autoTestDir = 1;
			LCD_DrawText(0, 0, k_txtTest27S1, 0);
		}
	} else if (g_autoTestStep == 7) {
		if (g_invStatus.w1e - likely_g_at27S2Value > g_autoTestVoltStep) {
			likely_g_at27S2Value = likely_g_at27S2Value + g_autoTestVoltStep;
		} else if (g_invStatus.w1e - likely_g_at27S2Value > 10) {
			likely_g_at27S2Value += 8;
		} else {
			likely_g_at27S2Value = g_invStatus.w1e + 5;
			g_stateFlags.b5.f6 = 1;
		}
		MemCopy16(g_autoTestDspParamsSaved, likely_g_autoTestVoltLimits, 32);
		g_autoTestDspParamsSaved[1] = 8;
		g_autoTestDspParamsSaved[14] = likely_g_at27S2Value >> 8;
		g_autoTestDspParamsSaved[14 + 1] = likely_g_at27S2Value;
		param = 49;
		if (g_autoTestDir == 1) {
			g_autoTestDir = 0;
			AutoTest_Detail27S2(2);
		} else {
			g_autoTestDir = 1;
			LCD_DrawText(0, 0, k_txtTest27S2, 0);
		}
	} else if (g_autoTestStep == 9) {
		if (likely_g_at81oS1Value - g_invStatus.w1c > g_autoTestFreqStep) {
			likely_g_at81oS1Value = likely_g_at81oS1Value - g_autoTestFreqStep;
		} else if (likely_g_at81oS1Value - g_invStatus.w1c > 3) {
			likely_g_at81oS1Value -= 2;
		} else {
			likely_g_at81oS1Value = g_invStatus.w1c - 5;
			g_stateFlags.b5.f6 = 1;
		}
		MemCopy16(g_autoTestDspParamsSaved, likely_g_autoTestFreqLimits, 32);
		g_autoTestDspParamsSaved[1] = 1;
		g_autoTestDspParamsSaved[2] = likely_g_at81oS1Value >> 8;
		g_autoTestDspParamsSaved[2 + 1] = likely_g_at81oS1Value;
		param = 50;
		if (g_autoTestDir == 1) {
			g_autoTestDir = 0;
			AutoTest_Detail81oS1(1);
		} else {
			g_autoTestDir = 1;
			LCD_DrawText(0, 0, k_txtTest81oS1, 0);
		}
	} else if (g_autoTestStep == 11) {
		if (likely_g_at81oS2Value - g_invStatus.w1c > g_autoTestFreqStep) {
			likely_g_at81oS2Value = likely_g_at81oS2Value - g_autoTestFreqStep;
		} else if (likely_g_at81oS2Value - g_invStatus.w1c > 3) {
			likely_g_at81oS2Value -= 2;
		} else {
			likely_g_at81oS2Value = g_invStatus.w1c - 5;
			g_stateFlags.b5.f6 = 1;
		}
		MemCopy16(g_autoTestDspParamsSaved, likely_g_autoTestFreqLimits, 32);
		g_autoTestDspParamsSaved[1] = 2;
		g_autoTestDspParamsSaved[6] = likely_g_at81oS2Value >> 8;
		g_autoTestDspParamsSaved[6 + 1] = likely_g_at81oS2Value;
		param = 50;
		if (g_autoTestDir == 1) {
			g_autoTestDir = 0;
			AutoTest_Detail81oS1(2);
		} else {
			g_autoTestDir = 1;
			LCD_DrawText(0, 0, k_txtTest81oS2, 0);
		}
	} else if (g_autoTestStep == 13) {
		if (likely_g_at81oS2bValue - g_invStatus.w1c > g_autoTestFreqStep) {
			likely_g_at81oS2bValue = likely_g_at81oS2bValue - g_autoTestFreqStep;
		} else if (likely_g_at81oS2bValue - g_invStatus.w1c > 3) {
			likely_g_at81oS2bValue -= 2;
		} else {
			likely_g_at81oS2bValue = g_invStatus.w1c - 5;
			g_stateFlags.b5.f6 = 1;
		}
		MemCopy16(g_autoTestDspParamsSaved, likely_g_autoTestFreqLimits, 32);
		g_autoTestDspParamsSaved[1] = 2;
		g_autoTestDspParamsSaved[6] = likely_g_at81oS2bValue >> 8;
		g_autoTestDspParamsSaved[6 + 1] = likely_g_at81oS2bValue;
		param = 50;
		if (g_autoTestDir == 1) {
			g_autoTestDir = 0;
			AutoTest_Detail81oS1(3);
		} else {
			g_autoTestDir = 1;
			LCD_DrawText(0, 0, k_txtTest81oS2, 0);
		}
	} else if (g_autoTestStep == 15) {
		if (g_invStatus.w1c - likely_g_at81uS1Value > g_autoTestFreqStep) {
			likely_g_at81uS1Value = likely_g_at81uS1Value + g_autoTestFreqStep;
		} else if (g_invStatus.w1c - likely_g_at81uS1Value > 3) {
			likely_g_at81uS1Value += 2;
		} else {
			likely_g_at81uS1Value = g_invStatus.w1c + 5;
			g_stateFlags.b5.f6 = 1;
		}
		MemCopy16(g_autoTestDspParamsSaved, likely_g_autoTestFreqLimits, 32);
		g_autoTestDspParamsSaved[1] = 4;
		g_autoTestDspParamsSaved[10] = likely_g_at81uS1Value >> 8;
		g_autoTestDspParamsSaved[10 + 1] = likely_g_at81uS1Value;
		param = 50;
		if (g_autoTestDir == 1) {
			g_autoTestDir = 0;
			AutoTest_Detail81uS1(1);
		} else {
			g_autoTestDir = 1;
			LCD_DrawText(0, 0, k_txtTest81uS1, 0);
		}
	} else if (g_autoTestStep == 17) {
		if (g_invStatus.w1c - likely_g_at81uS2Value > g_autoTestFreqStep) {
			likely_g_at81uS2Value = likely_g_at81uS2Value + g_autoTestFreqStep;
		} else if (g_invStatus.w1c - likely_g_at81uS2Value > 3) {
			likely_g_at81uS2Value += 2;
		} else {
			likely_g_at81uS2Value = g_invStatus.w1c + 5;
			g_stateFlags.b5.f6 = 1;
		}
		MemCopy16(g_autoTestDspParamsSaved, likely_g_autoTestFreqLimits, 32);
		g_autoTestDspParamsSaved[1] = 8;
		g_autoTestDspParamsSaved[14] = likely_g_at81uS2Value >> 8;
		g_autoTestDspParamsSaved[14 + 1] = likely_g_at81uS2Value;
		param = 50;
		if (g_autoTestDir == 1) {
			g_autoTestDir = 0;
			AutoTest_Detail81uS1(2);
		} else {
			g_autoTestDir = 1;
			LCD_DrawText(0, 0, k_txtTest81uS2, 0);
		}
	} else if (g_autoTestStep == 19) {
		if (g_invStatus.w1c - likely_g_at81uS2bValue > g_autoTestFreqStep) {
			likely_g_at81uS2bValue = likely_g_at81uS2bValue + g_autoTestFreqStep;
		} else if (g_invStatus.w1c - likely_g_at81uS2bValue > 3) {
			likely_g_at81uS2bValue += 2;
		} else {
			likely_g_at81uS2bValue = g_invStatus.w1c + 5;
			g_stateFlags.b5.f6 = 1;
		}
		MemCopy16(g_autoTestDspParamsSaved, likely_g_autoTestFreqLimits, 32);
		g_autoTestDspParamsSaved[1] = 8;
		g_autoTestDspParamsSaved[14] = likely_g_at81uS2bValue >> 8;
		g_autoTestDspParamsSaved[14 + 1] = likely_g_at81uS2bValue;
		param = 50;
		if (g_autoTestDir == 1) {
			g_autoTestDir = 0;
			AutoTest_Detail81uS1(3);
		} else {
			g_autoTestDir = 1;
			LCD_DrawText(0, 0, k_txtTest81uS2, 0);
		}
	} else if (g_autoTestStep == 2 || g_autoTestStep == 4 || g_autoTestStep == 6 || g_autoTestStep == 8
		|| g_autoTestStep == 10 || g_autoTestStep == 12 || g_autoTestStep == 16 || g_autoTestStep == 18
		|| g_autoTestStep == 14 || g_autoTestStep == 20) {
		g_autoTestTimer = 30;
		likely_AutoTest_StepDone();
		g_stateFlags.b7.f2 = 1;
		g_stateFlags.b6.autotest = 0;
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
		g_stateFlags.b5.f6 = 0;
		ILink_Exchange();
		if (g_invStatus.w0 == INVSTATE_FAULT) {
			if (g_autoTestStep == 1) {
				if (g_dspTripFlags.f0) {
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
				if (g_dspTripFlags.f0) {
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
				if (g_dspTripFlags.f1) {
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
				if (g_dspTripFlags.f1) {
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
				if (g_dspTripFlags.f2) {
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
				if (g_dspTripFlags.f2) {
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
				if (g_dspTripFlags.f2) {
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
				if (g_dspTripFlags.f3) {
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
				if (g_dspTripFlags.f3) {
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
				if (g_dspTripFlags.f3) {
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
