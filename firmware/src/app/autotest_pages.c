/* Auto test result pages (Italy CEI 0-21 "Test 59.S2 / 27.S1 / 27.S2 / 81>.S1 / 81>.S2 / 81<.S1 /
 * 81<.S2"), 0x1D8B4..0x1E083 and 0x1E584..0x1EAE3. g_menuSel 0 = title line, 1 = limit /
 * measured value / trip time, else "(OK) Test ...". */
#include <stdint.h>
#include "me3k/autotest.h"
#include "me3k/lcd.h"
#include "me3k/ui.h"
#include "me3k/state_flags.h"
#include "me3k/sys_flags.h"

#define G(c, i) LCD_PutGlyph((c), 2, (i));
#define BE16(p, o) (((p)[(o)] << 8) | (p)[(o) + 1])

/* title row: 16 glyphs ("...81>.S1" pages) or 17 ("...27.S1" / "59.S2" pages) */
#define TITLE16(d1, d2, d3, d4) \
	G(0, GLYPH_T) G(1, GLYPH_LOWER_E) G(2, GLYPH_LOWER_S) G(3, GLYPH_LOWER_T) G(4, GLYPH_BLANK) G(5, d1) G(6, d2) G(7, d3) \
	G(8, GLYPH_S) G(9, d4) G(10, GLYPH_BLANK) G(11, GLYPH_O) G(12, GLYPH_K) G(13, GLYPH_EXCLAM) G(14, GLYPH_BLANK) \
	G(15, GLYPH_BLANK)
#define TITLE17(d1, d2, d3, d4) TITLE16(d1, d2, d3, d4) G(16, GLYPH_BLANK)
#define SUB(d1, d2, d3, d4) G(0, d1) G(1, d2) G(2, d3) G(3, GLYPH_S) G(4, d4) G(5, GLYPH_COLON)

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

PAGE(AutoTest_ResultPage1, TITLE17(5, 9, GLYPH_DOT, 1), SUB(5, 9, GLYPH_DOT, 1),
	AutoTest_DrawDfltRslt(3, 0x9E2, 900, g_at59S1Value, g_at59S1Time), OK_TEXT(k_txtOk59S2))
PAGE(AutoTest_ResultPage2, TITLE17(5, 9, GLYPH_DOT, 2), SUB(5, 9, GLYPH_DOT, 2),
	AutoTest_DrawDfltRslt(3, BE16(g_autoTestVoltLimits, ATLIM_OVER_S2), BE16(g_autoTestVoltLimits, ATLIM_OVER_S2_TIME) * 10, g_at59S2Value, g_at59S2Time),
	OK_TEXT(k_txtOk27S1))
PAGE(AutoTest_ResultPage3, TITLE17(2, 7, GLYPH_DOT, 1), SUB(2, 7, GLYPH_DOT, 1),
	AutoTest_DrawDfltRslt(3, BE16(g_autoTestVoltLimits, ATLIM_UNDER_S1), BE16(g_autoTestVoltLimits, ATLIM_UNDER_S1_TIME) * 10, g_at27S1Value, g_at27S1Time),
	OK_TEXT(k_txtOk27S2))
PAGE(AutoTest_ResultPage4, TITLE17(2, 7, GLYPH_DOT, 2), SUB(2, 7, GLYPH_DOT, 2),
	AutoTest_DrawDfltRslt(3, BE16(g_autoTestVoltLimits, ATLIM_UNDER_S2), BE16(g_autoTestVoltLimits, ATLIM_UNDER_S2_TIME) * 10, g_at27S2Value, g_at27S2Time),
	OK_TEXT(k_txtOk81oS1))

PAGE(AutoTest_ResultPage5, TITLE16(8, 1, GLYPH_GREATER, 1), SUB(8, 1, GLYPH_GREATER, 1),
	AutoTest_DrawFreqResult(3, BE16(g_autoTestFreqLimits, ATLIM_OVER_S1), BE16(g_autoTestFreqLimits, ATLIM_OVER_S1_TIME) * 10, g_at81oS1Value, g_at81oS1Time),
	OK_TEXT(k_txtOk81oS2))
PAGE(AutoTest_ResultPage6, TITLE16(8, 1, GLYPH_GREATER, 2), SUB(8, 1, GLYPH_GREATER, 2),
	AutoTest_DrawFreqResult(3, BE16(g_autoTestFreqLimits, ATLIM_OVER_S2), 100, g_at81oS2Value, g_at81oS2Time), OK_TEXT(k_txtOk81uS1))
PAGE(AutoTest_ResultPage7, TITLE16(8, 1, GLYPH_GREATER, 2), SUB(8, 1, GLYPH_GREATER, 2),
	AutoTest_DrawFreqResult(3, BE16(g_autoTestFreqLimits, ATLIM_OVER_S2), 1000, g_at81oS2bValue, g_at81oS2bTime), OK_TEXT(k_txtOk81uS1))
PAGE(AutoTest_ResultPage8, TITLE16(8, 1, GLYPH_LESS, 1), SUB(8, 1, GLYPH_LESS, 1),
	AutoTest_DrawFreqResult(3, BE16(g_autoTestFreqLimits, ATLIM_UNDER_S1), BE16(g_autoTestFreqLimits, ATLIM_UNDER_S1_TIME) * 10, g_at81uS1Value, g_at81uS1Time),
	OK_TEXT(k_txtOk81uS2))
PAGE(AutoTest_ResultPage9, TITLE16(8, 1, GLYPH_LESS, 2), SUB(8, 1, GLYPH_LESS, 2),
	AutoTest_DrawFreqResult(3, BE16(g_autoTestFreqLimits, ATLIM_UNDER_S2), 100, g_at81uS2Value, g_at81uS2Time), OK_TEXT(k_txtOk81uS2))
/* the last page: OK ends the test and returns to the auto test screen (CE_MODIFIED: SF_SET, SYSF_B2_SET) */
PAGE(AutoTest_ResultPage10, TITLE16(8, 1, GLYPH_LESS, 2), SUB(8, 1, GLYPH_LESS, 2),
	AutoTest_DrawFreqResult(3, BE16(g_autoTestFreqLimits, ATLIM_UNDER_S2), 4000, g_at81uS2bValue, g_at81uS2bTime),
	SF_SET(b7, f1, 1); SYSF_B2_SET(SYSF_B2_LIVE_SCREEN, 0); g_autoTestTimer = 1200; g_menuSel = 0;
	AutoTest_DrawRunning();)