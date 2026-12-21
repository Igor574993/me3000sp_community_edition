/* The shared number / option editor (g_numEdit): one step of key handling + redraw.
 * mode: NUMEDIT_* (menu.h); OK and Back return 0 = done. The edited field is drawn inverted except when done. */
#include <stdint.h>
#include <string.h>
#include "menu.h"
#include "me3k/lcd.h"
#include "me3k/ui.h"
#include "me3k/util.h"
#include "me3k/as_built.h"
#include "me3k/settings.h"
ME3K_AS_BUILT(int, LCD_Printf_inv32, LCD_Printf, (uint8_t col, uint8_t row, uint32_t inv, const char *fmt, ...));   /* defined with a uint8_t inv; see me3k/as_built.h */

/* 0x269FC - option list editor: options[value] is shown */
int NumEdit_StepOption(uint8_t col, uint8_t row, uint8_t mode, const char *options)
{
	uint32_t inv = 0;
	int ret = 1;
	uint8_t i;

	if (mode == NUMEDIT_UP) {
		g_numEdit.value++;
		if (g_numEdit.value > g_numEdit.max)
			g_numEdit.value = g_numEdit.max;
	} else if (mode == NUMEDIT_DOWN) {
		if (g_numEdit.value > g_numEdit.min)
			g_numEdit.value--;
	} else if (mode == NUMEDIT_OK) {
		ret = 0;
		mode = NUMEDIT_SHOW;
	} else if (mode == NUMEDIT_BACK) {
		ret = 0;
		mode = NUMEDIT_SHOW;
	} else if (mode == NUMEDIT_OPEN || mode == NUMEDIT_SHOW) {
		g_numEdit._0d = 0;
		if (g_numEdit.value < g_numEdit.min)
			g_numEdit.value = g_numEdit.min;
		else if (g_numEdit.value > g_numEdit.max)
			g_numEdit.value = g_numEdit.max;
	}
	if (mode == NUMEDIT_SHOW || mode == NUMEDIT_PLAIN) {
		LCD_Printf_inv32(col, row, inv, "%s", ((const char **)options)[g_numEdit.value]);
	} else {
		for (i = 0; i < strlen(((const char **)options)[g_numEdit.value]); i++)
			inv |= 1 << (col + i);
		LCD_Printf_inv32(col, row, inv, "%s", ((const char **)options)[g_numEdit.value]);
	}
	return ret;
}

/* 0x26338 - number editor: digit-wise editing (g_numEdit._0d = cursor digit from the left),
 * value shown with g_numEdit.dec decimals, sign column at col - 1 when min < 0 */
int NumEdit_Step(uint8_t col, uint8_t row, uint8_t mode, const char *unit)
{
	uint32_t val;
	uint32_t inv = 0;

	uint8_t digits = 0;
	int ret = 1;
	uint32_t p = 10;
	int absmax; uint8_t i;

	digits = 1;
	absmax = g_numEdit.max > 0 ? g_numEdit.max : -g_numEdit.max;
	if (g_numEdit.min < 0 && -g_numEdit.min > absmax)
		absmax = -g_numEdit.min;
	for (i = 0; i < 10; i++) {
		if (absmax < p)
			break;
		digits++;
		p *= 10;
	}
	if (mode == NUMEDIT_UP) {
		g_numEdit.value += PowU32(10, digits - g_numEdit._0d - 1);
		if (g_numEdit.value > g_numEdit.max)
			g_numEdit.value = g_numEdit.max;
	} else if (mode == NUMEDIT_DOWN) {
		p = PowU32(10, digits - g_numEdit._0d - 1);
		if (g_numEdit.value >= g_numEdit.min + (int)p)
			g_numEdit.value -= p;
		else
			g_numEdit.value = g_numEdit.min;
	} else if (mode == NUMEDIT_OK) {
		g_numEdit._0d++;
		if (g_numEdit._0d >= digits) {
			ret = 0;
			mode = NUMEDIT_SHOW;
		}
	} else if (mode == NUMEDIT_BACK) {
		if (g_numEdit._0d) {
			g_numEdit._0d--;
		} else {
			ret = 0;
			mode = NUMEDIT_SHOW;
		}
	} else if (mode == NUMEDIT_OPEN || mode == NUMEDIT_SHOW) {
		g_numEdit._0d = 0;
		if (g_numEdit.value < g_numEdit.min)
			g_numEdit.value = g_numEdit.min;
		else if (g_numEdit.value > g_numEdit.max)
			g_numEdit.value = g_numEdit.max;
	}
	if (g_numEdit.min < 0) {
		if (g_numEdit.value < 0) {
			val = -g_numEdit.value;
			LCD_DrawText(col - 1, row, "-", 0);
		} else {
			val = g_numEdit.value;
			LCD_DrawText(col - 1, row, " ", 0);
		}
	} else {
		val = g_numEdit.value;
	}
	if (g_numEdit.dec == 0) {
		if (mode != NUMEDIT_PLAIN) {
			if (mode != NUMEDIT_SHOW)
				inv = 1 << (g_numEdit._0d + col);
			LCD_Printf_inv32(col, row, inv, "%0*d%s", digits, val, unit);
		} else {
			LCD_Printf_inv32(col, row, inv, "%*d%s", digits, val, unit);
		}
	} else {
		p = PowU32(10, g_numEdit.dec);
		if (mode != NUMEDIT_PLAIN) {
			if (mode != NUMEDIT_SHOW)
				inv = 1 << (g_numEdit._0d + col + (digits - g_numEdit._0d > g_numEdit.dec ? 0 : 1));
			LCD_Printf_inv32(col, row, inv, "%0*d.%0*d%s", digits - g_numEdit.dec, val / p, g_numEdit.dec, val % p, unit);
		} else {
			LCD_Printf_inv32(col, row, inv, "%*d.%0*d%s", digits - g_numEdit.dec, val / p, g_numEdit.dec, val % p, unit);
		}
	}
	return ret;
}

/* 0x265E8 - NumEdit_Step for a code with gaps: Up / Down jump over 50..104, 110..115 and
 * 118..127 (only 0..49, 105..109, 116, 117 and 128.. can be entered) */
int NumEdit_StepCodes(uint8_t col, uint8_t row, uint8_t mode, const char *unit)
{
	uint32_t val;
	uint32_t inv = 0;

	uint8_t digits = 0;
	int ret = 1;
	uint32_t p = 10;
	int absmax; uint8_t i;

	digits = 1;
	absmax = g_numEdit.max > 0 ? g_numEdit.max : -g_numEdit.max;
	if (g_numEdit.min < 0 && -g_numEdit.min > absmax)
		absmax = -g_numEdit.min;
	for (i = 0; i < 10; i++) {
		if (absmax < p)
			break;
		digits++;
		p *= 10;
	}
	if (mode == NUMEDIT_UP) {
		g_numEdit.value += PowU32(10, digits - g_numEdit._0d - 1);
		if (g_numEdit.value > COUNTRY_AU_VIC && g_numEdit.value < COUNTRY_AU_SA)
			g_numEdit.value = COUNTRY_AU_SA;
		if (g_numEdit.value > COUNTRY_ESTONIA && g_numEdit.value < COUNTRY_AUSTRALIA_B)
			g_numEdit.value = COUNTRY_AUSTRALIA_B;
		if (g_numEdit.value > COUNTRY_AUSTRALIA_C && g_numEdit.value < COUNTRY_SPAIN_ISLAND)
			g_numEdit.value = COUNTRY_SPAIN_ISLAND;
		if (g_numEdit.value >= COUNTRY_AU_SA && g_numEdit.value <= COUNTRY_AU_HORIZON)
			g_numEdit.value = COUNTRY_BRAZIL_230;
		if (g_numEdit.value > g_numEdit.max)
			g_numEdit.value = g_numEdit.max;
	} else if (mode == NUMEDIT_DOWN) {
		p = PowU32(10, digits - g_numEdit._0d - 1);
		if (g_numEdit.value >= g_numEdit.min + (int)p) {
			g_numEdit.value -= p;
			if (g_numEdit.value >= COUNTRY_AU_SA && g_numEdit.value <= COUNTRY_AU_HORIZON)
				g_numEdit.value = COUNTRY_REPEAT_LAST;
			if (g_numEdit.value > COUNTRY_AU_VIC && g_numEdit.value < COUNTRY_AU_SA)
				g_numEdit.value = COUNTRY_AU_VIC;
			if (g_numEdit.value > COUNTRY_ESTONIA && g_numEdit.value < COUNTRY_AUSTRALIA_B)
				g_numEdit.value = COUNTRY_ESTONIA;
			if (g_numEdit.value > COUNTRY_AUSTRALIA_C && g_numEdit.value < COUNTRY_SPAIN_ISLAND)
				g_numEdit.value = COUNTRY_AUSTRALIA_C;
		} else
			g_numEdit.value = g_numEdit.min;
	} else if (mode == NUMEDIT_OK) {
		g_numEdit._0d++;
		if (g_numEdit._0d >= digits) {
			ret = 0;
			mode = NUMEDIT_SHOW;
		}
	} else if (mode == NUMEDIT_BACK) {
		if (g_numEdit._0d) {
			g_numEdit._0d--;
		} else {
			ret = 0;
			mode = NUMEDIT_SHOW;
		}
	} else if (mode == NUMEDIT_OPEN || mode == NUMEDIT_SHOW) {
		g_numEdit._0d = 0;
		if (g_numEdit.value < g_numEdit.min)
			g_numEdit.value = g_numEdit.min;
		else if (g_numEdit.value > g_numEdit.max)
			g_numEdit.value = g_numEdit.max;
	}
	if (g_numEdit.min < 0) {
		if (g_numEdit.value < 0) {
			val = -g_numEdit.value;
			LCD_DrawText(col - 1, row, "-", 0);
		} else {
			val = g_numEdit.value;
			LCD_DrawText(col - 1, row, " ", 0);
		}
	} else {
		val = g_numEdit.value;
	}
	if (g_numEdit.dec == 0) {
		if (mode != NUMEDIT_PLAIN) {
			if (mode != NUMEDIT_SHOW)
				inv = 1 << (g_numEdit._0d + col);
			LCD_Printf_inv32(col, row, inv, "%0*d%s", digits, val, unit);
		} else {
			LCD_Printf_inv32(col, row, inv, "%*d%s", digits, val, unit);
		}
	} else {
		p = PowU32(10, g_numEdit.dec);
		if (mode != NUMEDIT_PLAIN) {
			if (mode != NUMEDIT_SHOW)
				inv = 1 << (g_numEdit._0d + col + (digits - g_numEdit._0d > g_numEdit.dec ? 0 : 1));
			LCD_Printf_inv32(col, row, inv, "%0*d.%0*d%s", digits - g_numEdit.dec, val / p, g_numEdit.dec, val % p, unit);
		} else {
			LCD_Printf_inv32(col, row, inv, "%*d.%0*d%s", digits - g_numEdit.dec, val / p, g_numEdit.dec, val % p, unit);
		}
	}
	return ret;
}
