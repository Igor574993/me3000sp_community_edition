/* The shared number / option editor (g_numEdit): one step of key handling + redraw.
 * mode 0 = up, 1 = down, 2 / 3 = OK / Back (returns 0 = done), 4 / 6 = clamp and draw,
 * 5 = draw only. The edited field is drawn inverted except when done. */
#include <stdint.h>
#include "menu.h"

#define u8  uint8_t
#define u32 uint32_t

extern int LCD_Printf(u8 col, u8 row, u32 inv, const char *fmt, ...);
extern unsigned int strlen(const char *s);
extern u8 LCD_DrawText(u8 col, u8 row, const char *s, u8 inv);

/* 0x269FC - option list editor: options[value] is shown */
int NumEdit_StepOption(u8 col, u8 row, u8 mode, const char *options)
{
	u32 inv = 0;
	int ret = 1;
	u8 i;

	if (mode == 0) {
		g_numEdit.value++;
		if (g_numEdit.value > g_numEdit.max)
			g_numEdit.value = g_numEdit.max;
	} else if (mode == 1) {
		if (g_numEdit.value > g_numEdit.min)
			g_numEdit.value--;
	} else if (mode == 2) {
		ret = 0;
		mode = 6;
	} else if (mode == 3) {
		ret = 0;
		mode = 6;
	} else if (mode == 4 || mode == 6) {
		g_numEdit._0d = 0;
		if (g_numEdit.value < g_numEdit.min)
			g_numEdit.value = g_numEdit.min;
		else if (g_numEdit.value > g_numEdit.max)
			g_numEdit.value = g_numEdit.max;
	}
	if (mode == 6 || mode == 5) {
		LCD_Printf(col, row, inv, "%s", ((const char **)options)[g_numEdit.value]);
	} else {
		for (i = 0; i < strlen(((const char **)options)[g_numEdit.value]); i++)
			inv |= 1 << (col + i);
		LCD_Printf(col, row, inv, "%s", ((const char **)options)[g_numEdit.value]);
	}
	return ret;
}

extern u32 PowU32(u32 base, u8 exp);      /* base ** exp */

/* 0x26338 - number editor: digit-wise editing (g_numEdit._0d = cursor digit from the left),
 * value shown with g_numEdit.dec decimals, sign column at col - 1 when min < 0 */
int NumEdit_Step(u8 col, u8 row, u8 mode, const char *unit)
{
	u32 val;
	u32 inv = 0;
	
	u8 digits = 0;
	int ret = 1;
	u32 p = 10;
	int absmax; u8 i;
	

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
	if (mode == 0) {
		g_numEdit.value += PowU32(10, digits - g_numEdit._0d - 1);
		if (g_numEdit.value > g_numEdit.max)
			g_numEdit.value = g_numEdit.max;
	} else if (mode == 1) {
		p = PowU32(10, digits - g_numEdit._0d - 1);
		if (g_numEdit.value >= g_numEdit.min + (int)p)
			g_numEdit.value -= p;
		else
			g_numEdit.value = g_numEdit.min;
	} else if (mode == 2) {
		g_numEdit._0d++;
		if (g_numEdit._0d >= digits) {
			ret = 0;
			mode = 6;
		}
	} else if (mode == 3) {
		if (g_numEdit._0d) {
			g_numEdit._0d--;
		} else {
			ret = 0;
			mode = 6;
		}
	} else if (mode == 4 || mode == 6) {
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
		if (mode != 5) {
			if (mode != 6)
				inv = 1 << (g_numEdit._0d + col);
			LCD_Printf(col, row, inv, "%0*d%s", digits, val, unit);
		} else {
			LCD_Printf(col, row, inv, "%*d%s", digits, val, unit);
		}
	} else {
		p = PowU32(10, g_numEdit.dec);
		if (mode != 5) {
			if (mode != 6)
				inv = 1 << (g_numEdit._0d + col + (digits - g_numEdit._0d > g_numEdit.dec ? 0 : 1));
			LCD_Printf(col, row, inv, "%0*d.%0*d%s", digits - g_numEdit.dec, val / p, g_numEdit.dec, val % p, unit);
		} else {
			LCD_Printf(col, row, inv, "%*d.%0*d%s", digits - g_numEdit.dec, val / p, g_numEdit.dec, val % p, unit);
		}
	}
	return ret;
}

/* 0x265E8 - NumEdit_Step for a code with gaps: Up / Down jump over 50..104, 110..115 and
 * 118..127 (only 0..49, 105..109, 116, 117 and 128.. can be entered) */
int maybe_NumEdit_StepCodes(u8 col, u8 row, u8 mode, const char *unit)
{
	u32 val;
	u32 inv = 0;
	
	u8 digits = 0;
	int ret = 1;
	u32 p = 10;
	int absmax; u8 i;
	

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
	if (mode == 0) {
		g_numEdit.value += PowU32(10, digits - g_numEdit._0d - 1);
		if (g_numEdit.value > 49 && g_numEdit.value < 100)
			g_numEdit.value = 100;
		if (g_numEdit.value > 109 && g_numEdit.value < 116)
			g_numEdit.value = 116;
		if (g_numEdit.value > 117 && g_numEdit.value < 128)
			g_numEdit.value = 128;
		if (g_numEdit.value >= 100 && g_numEdit.value <= 104)
			g_numEdit.value = 105;
		if (g_numEdit.value > g_numEdit.max)
			g_numEdit.value = g_numEdit.max;
	} else if (mode == 1) {
		p = PowU32(10, digits - g_numEdit._0d - 1);
		if (g_numEdit.value >= g_numEdit.min + (int)p) {
			g_numEdit.value -= p;
			if (g_numEdit.value >= 100 && g_numEdit.value <= 104)
				g_numEdit.value = 99;
			if (g_numEdit.value > 49 && g_numEdit.value < 100)
				g_numEdit.value = 49;
			if (g_numEdit.value > 109 && g_numEdit.value < 116)
				g_numEdit.value = 109;
			if (g_numEdit.value > 117 && g_numEdit.value < 128)
				g_numEdit.value = 117;
		} else
			g_numEdit.value = g_numEdit.min;
	} else if (mode == 2) {
		g_numEdit._0d++;
		if (g_numEdit._0d >= digits) {
			ret = 0;
			mode = 6;
		}
	} else if (mode == 3) {
		if (g_numEdit._0d) {
			g_numEdit._0d--;
		} else {
			ret = 0;
			mode = 6;
		}
	} else if (mode == 4 || mode == 6) {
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
		if (mode != 5) {
			if (mode != 6)
				inv = 1 << (g_numEdit._0d + col);
			LCD_Printf(col, row, inv, "%0*d%s", digits, val, unit);
		} else {
			LCD_Printf(col, row, inv, "%*d%s", digits, val, unit);
		}
	} else {
		p = PowU32(10, g_numEdit.dec);
		if (mode != 5) {
			if (mode != 6)
				inv = 1 << (g_numEdit._0d + col + (digits - g_numEdit._0d > g_numEdit.dec ? 0 : 1));
			LCD_Printf(col, row, inv, "%0*d.%0*d%s", digits - g_numEdit.dec, val / p, g_numEdit.dec, val % p, unit);
		} else {
			LCD_Printf(col, row, inv, "%*d.%0*d%s", digits - g_numEdit.dec, val / p, g_numEdit.dec, val % p, unit);
		}
	}
	return ret;
}
