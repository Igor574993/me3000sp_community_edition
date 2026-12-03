#include <stdint.h>
#include "menu.h"

#define u8  uint8_t
#define u16 uint16_t
#define u32 uint32_t

void __svc(0) OS_Svc(int op);
extern const char k_txtOk59S1[];          /* 0x63671 "(OK) Test 59.S1      " */
extern u32 g_menuTimeout;   /* 0x2007C0FC */
extern u16 g_autoTestTimer;   /* 0x2007C06E */
extern struct {
	u8 b[5];
	struct { u8 f0 : 6; u8 f6 : 1; u8 f7 : 1; } b5;
	struct { u8 f0 : 6; u8 autotest : 1; u8 autotestBegin1 : 1; } b6;
	struct { u8 f0 : 1; u8 f1 : 1; u8 f2 : 1; u8 f3 : 5; } b7;
} g_stateFlags;   /* 0x100014B0 */
extern struct { u8 b[0x1C]; u16 w1c; u16 w1e; } g_invStatus;   /* 0x100014D6 */
extern u8 likely_g_autoTestVoltLimits[32], likely_g_autoTestFreqLimits[32], g_autoTestDspParams[32];   /* 0x10000DC8 0x10000DE8 0x10000E08 */
extern u8 g_autoTestDspParamsSaved[32];             /* 0x10005DF0 copy of the DSP parameter block 0x30 with the test limits */
extern u16 g_autoTestGridV, g_autoTestGridF, g_autoTestVoltStep, g_autoTestFreqStep;   /* 0x10000434 0x10000436 0x10000432 0x10000430 */
extern u16 likely_g_at59S1Value, likely_g_at59S2Value, likely_g_at27S1Value, likely_g_at27S2Value;   /* 0x2007C070 0x2007C074 0x2007C078 0x2007C07C */
extern u16 likely_g_at81oS1Value, likely_g_at81oS2Value, likely_g_at81oS2bValue, likely_g_at81uS1Value, likely_g_at81uS2Value, likely_g_at81uS2bValue;   /* 0x2007C080 0x2007C084 0x2007C096 0x2007C088 0x2007C08C 0x2007C094 */
extern Fn_t g_uiPeriodicFn, maybe_g_uiPeriodicFnPrev;   /* 0x2007C050 0x2007C054 */
extern void AutoTest_Step(void);   /* 0x41B9C */
extern u8 DspParam_Read(u8 id, u8 *buf);
extern u8 DspParam_Write(u8 id, u8 *buf);
extern void MemCopy16(u8 *dst, const u8 *src, u16 len);
extern void likely_AutotestCsv_EndLine(void), likely_AutotestCsv_Model(void), likely_AutotestCsv_Version(void);
extern void likely_AutotestCsv_DateTime(void), likely_AutotestCsv_Serial(void);
extern void AutoTest_RunKeys(void);   /* 0x25BF0 */
extern void ILink_Exchange(void);   /* 0x3EDFC */

/* 0x2595C - auto test run: write the report header, read the DSP protection limits (blocks
 * 0x30..0x32), write the test limits, take the trip thresholds for the report and install the
 * step callback AutoTest_Step */
/* NO BIN MATCH, SAME EFFECT (AutoTest_Run): same size; bic-r1 bit-clear shape of g_stateFlags (three clears at the end) */
void AutoTest_Run(void)
{
	u8 r = 0;
	g_menuTimeout = 0;
	g_stateFlags.b6.autotest = 1;
	g_menuLast = 0;
	g_menuSel = 0;
	g_menu[0].back = Menu_Nop;
	g_menu[0].ok = Menu_Nop;
	g_menu[0].up = Menu_Nop;
	g_menu[0].down = Menu_Nop;
	LCD_DrawText(0, 0, k_txtOk59S1, 0);
	likely_AutotestCsv_EndLine();
	likely_AutotestCsv_EndLine();
	likely_AutotestCsv_EndLine();
	likely_AutotestCsv_EndLine();
	likely_AutotestCsv_EndLine();
	likely_AutotestCsv_EndLine();
	likely_AutotestCsv_EndLine();
	likely_AutotestCsv_Model();
	likely_AutotestCsv_Version();
	likely_AutotestCsv_DateTime();
	likely_AutotestCsv_Serial();
	r = DspParam_Read(0x30, g_autoTestDspParams);
	if (r) {
		r = DspParam_Read(0x30, g_autoTestDspParams);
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
	r = DspParam_Write(0x30, g_autoTestDspParamsSaved);
	if (r) {
		r = DspParam_Write(0x30, g_autoTestDspParamsSaved);
		if (r) {
			AutoTest_RunKeys();
			return;
		}
	}
	ILink_Exchange();
	g_autoTestGridV = g_invStatus.w1e;
	g_autoTestGridF = g_invStatus.w1c;
	r = DspParam_Read(0x31, likely_g_autoTestVoltLimits);
	if (r) {
		AutoTest_RunKeys();
		return;
	}
	r = DspParam_Read(0x32, likely_g_autoTestFreqLimits);
	if (r) {
		AutoTest_RunKeys();
		return;
	}
	likely_g_at59S1Value = likely_g_autoTestVoltLimits[18] << 8 | likely_g_autoTestVoltLimits[19];
	likely_g_at59S2Value = likely_g_autoTestVoltLimits[6] << 8 | likely_g_autoTestVoltLimits[7];
	likely_g_at27S1Value = likely_g_autoTestVoltLimits[10] << 8 | likely_g_autoTestVoltLimits[11];
	likely_g_at27S2Value = likely_g_autoTestVoltLimits[14] << 8 | likely_g_autoTestVoltLimits[15];
	likely_g_at81oS1Value = likely_g_autoTestFreqLimits[2] << 8 | likely_g_autoTestFreqLimits[3];
	likely_g_at81oS2Value = likely_g_autoTestFreqLimits[6] << 8 | likely_g_autoTestFreqLimits[7];
	likely_g_at81oS2bValue = likely_g_autoTestFreqLimits[6] << 8 | likely_g_autoTestFreqLimits[7];
	likely_g_at81uS1Value = likely_g_autoTestFreqLimits[10] << 8 | likely_g_autoTestFreqLimits[11];
	likely_g_at81uS2Value = likely_g_autoTestFreqLimits[14] << 8 | likely_g_autoTestFreqLimits[15];
	likely_g_at81uS2bValue = likely_g_autoTestFreqLimits[14] << 8 | likely_g_autoTestFreqLimits[15];
	g_autoTestVoltStep = g_invStatus.w1e / 20;
	g_autoTestFreqStep = 10;
	g_autoTestTimer = 0;
	g_stateFlags.b7.f2 = 0;
	g_sysFlags.inMenu = 1;
	g_stateFlags.b5.f6 = 0;
	g_stateFlags.b7.f1 = 0;
	OS_Svc(2);
	maybe_g_uiPeriodicFnPrev = g_uiPeriodicFn = AutoTest_Step;
	OS_Svc(3);
}
