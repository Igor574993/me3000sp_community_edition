/* Auto test result pages (Italy CEI 0-21 "Test 59.S2 / 27.S1 / 27.S2 / 81>.S1 / 81>.S2 / 81<.S1 /
 * 81<.S2"), 0x1D8B4..0x1E083 and 0x1E584..0x1EAE3. g_menuSel 0 = title line, 1 = limit /
 * measured value / trip time, else "(OK) Test ...". */
#include <stdint.h>
#include "me3k/autotest.h"
#include "me3k/lcd.h"
#include "me3k/ui.h"

#define u8  uint8_t
#define u16 uint16_t


extern u8 likely_g_autoTestFreqLimits[];   /* 0x10000DC8 0x10000DE8 */

#define G(c, i) LCD_PutGlyph((c), 2, (i));
#define BE16(p, o) (((p)[(o)] << 8) | (p)[(o) + 1])

/* title row: 16 glyphs ("...81>.S1" pages) or 17 ("...27.S1" / "59.S2" pages) */
#define TITLE16(d1, d2, d3, d4) \
	G(0, 0x25) G(1, 0x30) G(2, 0x3E) G(3, 0x3F) G(4, 0x0D) G(5, d1) G(6, d2) G(7, d3) \
	G(8, 0x24) G(9, d4) G(10, 0x0D) G(11, 0x20) G(12, 0x1C) G(13, 0x11) G(14, 0x0D) \
	G(15, 0x0D)
#define TITLE17(d1, d2, d3, d4) TITLE16(d1, d2, d3, d4) G(16, 0x0D)
#define SUB(d1, d2, d3, d4) G(0, d1) G(1, d2) G(2, d3) G(3, 0x24) G(4, d4) G(5, 0x0C)

#define PAGE(name, title, sub, call, other) \
void name(void) \
{ \
	if (g_menuSel == 0) \
	{ \
		LCD_FillRow13(2); \
		title \
	} \
	else if (g_menuSel == 1) \
	{ \
		LCD_FillRow13(2); \
		sub \
		call; \
	} \
	else \
	{ \
		other \
	} \
}

#define OK_TEXT(s) LCD_DrawText(0, 0, (s), 0);

PAGE(AutoTest_ResultPage1, TITLE17(5, 9, 0x0A, 1), SUB(5, 9, 0x0A, 1),
	AutoTest_DrawDfltRslt(3, 0x9E2, 900, likely_g_at59S1Value, likely_g_at59S1Time), OK_TEXT(k_txtOk59S2))
PAGE(AutoTest_ResultPage2, TITLE17(5, 9, 0x0A, 2), SUB(5, 9, 0x0A, 2),
	AutoTest_DrawDfltRslt(3, BE16(likely_g_autoTestVoltLimits, 6), BE16(likely_g_autoTestVoltLimits, 8) * 10, likely_g_at59S2Value, likely_g_at59S2Time),
	OK_TEXT(k_txtOk27S1))
PAGE(AutoTest_ResultPage3, TITLE17(2, 7, 0x0A, 1), SUB(2, 7, 0x0A, 1),
	AutoTest_DrawDfltRslt(3, BE16(likely_g_autoTestVoltLimits, 10), BE16(likely_g_autoTestVoltLimits, 12) * 10, likely_g_at27S1Value, likely_g_at27S1Time),
	OK_TEXT(k_txtOk27S2))
PAGE(AutoTest_ResultPage4, TITLE17(2, 7, 0x0A, 2), SUB(2, 7, 0x0A, 2),
	AutoTest_DrawDfltRslt(3, BE16(likely_g_autoTestVoltLimits, 14), BE16(likely_g_autoTestVoltLimits, 16) * 10, likely_g_at27S2Value, likely_g_at27S2Time),
	OK_TEXT(k_txtOk81oS1))

extern struct { u8 b[7]; struct { u8 f0 : 1; u8 f1 : 1; u8 f2 : 6; } b7; } g_stateFlags;   /* 0x100014B0 */
extern struct { u8 b[2]; struct { u8 f0 : 1; u8 f1 : 1; u8 f2 : 6; } b2; } g_sysFlags;

PAGE(AutoTest_ResultPage5, TITLE16(8, 1, 0x47, 1), SUB(8, 1, 0x47, 1),
	likely_AutoTest_DrawFreqResult(3, BE16(likely_g_autoTestFreqLimits, 2), BE16(likely_g_autoTestFreqLimits, 4) * 10, likely_g_at81oS1Value, likely_g_at81oS1Time),
	OK_TEXT(k_txtOk81oS2))
PAGE(AutoTest_ResultPage6, TITLE16(8, 1, 0x47, 2), SUB(8, 1, 0x47, 2),
	likely_AutoTest_DrawFreqResult(3, BE16(likely_g_autoTestFreqLimits, 6), 100, likely_g_at81oS2Value, likely_g_at81oS2Time), OK_TEXT(k_txtOk81uS1))
PAGE(AutoTest_ResultPage7, TITLE16(8, 1, 0x47, 2), SUB(8, 1, 0x47, 2),
	likely_AutoTest_DrawFreqResult(3, BE16(likely_g_autoTestFreqLimits, 6), 1000, likely_g_at81oS2bValue, likely_g_at81oS2bTime), OK_TEXT(k_txtOk81uS1))
PAGE(AutoTest_ResultPage8, TITLE16(8, 1, 0x48, 1), SUB(8, 1, 0x48, 1),
	likely_AutoTest_DrawFreqResult(3, BE16(likely_g_autoTestFreqLimits, 10), BE16(likely_g_autoTestFreqLimits, 12) * 10, likely_g_at81uS1Value, likely_g_at81uS1Time),
	OK_TEXT(k_txtOk81uS2))
PAGE(AutoTest_ResultPage9, TITLE16(8, 1, 0x48, 2), SUB(8, 1, 0x48, 2),
	likely_AutoTest_DrawFreqResult(3, BE16(likely_g_autoTestFreqLimits, 14), 100, likely_g_at81uS2Value, likely_g_at81uS2Time), OK_TEXT(k_txtOk81uS2))
/* the last page: OK ends the test and returns to the auto test screen */
PAGE(AutoTest_ResultPage10, TITLE16(8, 1, 0x48, 2), SUB(8, 1, 0x48, 2),
	likely_AutoTest_DrawFreqResult(3, BE16(likely_g_autoTestFreqLimits, 14), 4000, likely_g_at81uS2bValue, likely_g_at81uS2bTime),
	g_stateFlags.b7.f1 = 1; g_sysFlags.b2.f1 = 0; g_autoTestTimer = 1200; g_menuSel = 0; AutoTest_DrawRunning();)