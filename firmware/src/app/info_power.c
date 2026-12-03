/* Phase power information pages: 0x1FE7C (three phase powers EXPORT/IMPORT and their load in %). */
#include <stdint.h>
#include "menu.h"
#include "me3k/lcd.h"
#include "me3k/ui.h"
#include "me3k/dsplink.h"
#include "me3k/modbus.h"

#define u8  uint8_t
#define u16 uint16_t
#define s16 int16_t
#define u32 uint32_t

extern void NumEdit_DrawValue(NumEdit_t e);      /* draws e.value with e.dec decimals and e.unit */

typedef struct {
	u8 b0[0x0C];
	u16 f0c;          /* +0x0C */
	u8 b0e[0x1C];
	s16 s2a;          /* +0x2A CT PV power */
	u8 b2c[0x36];
	u16 f62;          /* +0x62 rated power per phase? */
	u8 b64[2];
	u16 f66;          /* +0x66 */
	u8 b68[2];
	u16 f6a;          /* +0x6A */
	s16 s6c;          /* +0x6C */
} MbInfoPower_t;

#define ABS(x) ((x) >= 0 ? (x) : -(x))

#define PHASE_PCT(p, rated, row) \
	d = rated * g_mbInfoRegs[0x206 - 0x200]; \
	if (d == 0) \
		pct = 100; \
	else \
		pct = ABS(p) * 100000 / d; \
	if (pct < 80 && ABS(p) > 60) \
		LCD_DrawText(0x17, row, "<!>", 0); \
	else \
	{ \
		LCD_DrawText(0x17, row, "   ", 0); \
		if (pct > 100) \
			pct = 100; \
	}

void PowerPage_DrawPhases(void)
{
	NumEdit_t e;
	u16 pct;
	u32 d;
	e.min = 0;
	e.max = 9999;
	e.col = 8;
	e.row = 1;
	e.unit = "kW";
	e.value = ABS(g_phasePowerR / 10);
	e.dec = 2;
	NumEdit_DrawValue(e);
	if (g_phasePowerR >= 0)
		LCD_DrawText(16, e.row, "EXPORT", 0);
	else
		LCD_DrawText(16, e.row, "IMPORT", 0);
	e.row = 3;
	e.value = ABS(g_phasePowerS / 10);
	NumEdit_DrawValue(e);
	if (g_phasePowerS >= 0)
		LCD_DrawText(16, e.row, "EXPORT", 0);
	else
		LCD_DrawText(16, e.row, "IMPORT", 0);
	e.row = 5;
	e.value = ABS(g_phasePowerT / 10);
	NumEdit_DrawValue(e);
	if (g_phasePowerT >= 0)
		LCD_DrawText(16, e.row, "EXPORT", 0);
	else
		LCD_DrawText(16, e.row, "IMPORT", 0);

	PHASE_PCT(g_phasePowerR, g_mbInfoRegs[0x231 - 0x200], 1)
	e.min = 0;
	e.max = 100;
	e.col = 10;
	e.row = 2;
	e.unit = "%";
	e.value = pct;
	e.dec = 0;
	NumEdit_DrawValue(e);
	PHASE_PCT(g_phasePowerS, g_mbInfoRegs[0x233 - 0x200], 3)
	e.value = pct;
	e.row = 4;
	NumEdit_DrawValue(e);
	PHASE_PCT(g_phasePowerT, g_mbInfoRegs[0x235 - 0x200], 5)
	e.value = pct;
	e.row = 6;
	NumEdit_DrawValue(e);
}

#define PHASE_PCT2(p, rated, scale, row) \
	d = rated * g_mbInfoRegs[0x206 - 0x200]; \
	if (d == 0) \
		pct = 100; \
	else \
		pct = ABS(p) * scale / d; \
	if (pct < 80 && ABS(p) > 60) \
		LCD_DrawText(0x17, row, "<!>", 0); \
	else \
	{ \
		LCD_DrawText(0x17, row, "   ", 0); \
		if (pct > 100) \
			pct = 100; \
	}

#define POWER_ROW(v) \
	NumEdit_DrawValue(e); \
	if (v >= 0) \
		LCD_DrawText(16, e.row, "EXPORT", 0); \
	else \
		LCD_DrawText(16, e.row, "IMPORT", 0);

/* 0x1EAE4 - CT A/B/C and CT PV powers with their load factors */
void Info_DrawCtPowers(void)
{
	NumEdit_t e;
	u16 pct;
	u32 d;
	LCD_DrawText(3, 1, "CTA", 0);
	LCD_DrawText(3, 2, " PF", 0);
	LCD_DrawText(3, 3, "CTB", 0);
	LCD_DrawText(3, 4, " PF", 0);
	LCD_DrawText(3, 5, "CTC", 0);
	LCD_DrawText(3, 6, " PF", 0);
	LCD_DrawText(3, 7, "CTPV", 0);
	LCD_DrawText(3, 8, " PF", 0);
	e.min = 0;
	e.max = 9999;
	e.col = 8;
	e.row = 1;
	e.unit = "kW";
	e.value = ABS(g_phasePowerR / 10);
	e.dec = 2;
	POWER_ROW(g_phasePowerR)
	e.row = 3;
	e.value = ABS(g_phasePowerS / 10);
	POWER_ROW(g_phasePowerS)
	e.row = 5;
	e.value = ABS(g_phasePowerT / 10);
	POWER_ROW(g_phasePowerT)
	e.row = 7;
	e.value = ABS((int16_t)g_mbInfoRegs[0x215 - 0x200]);
	POWER_ROW((int16_t)g_mbInfoRegs[0x215 - 0x200])

	PHASE_PCT2(g_phasePowerR, g_mbInfoRegs[0x231 - 0x200], 100000, 1)
	e.min = 0;
	e.max = 100;
	e.col = 10;
	e.row = 2;
	e.unit = "%";
	e.value = pct;
	e.dec = 0;
	NumEdit_DrawValue(e);
	PHASE_PCT2(g_phasePowerS, g_mbInfoRegs[0x233 - 0x200], 100000, 3)
	e.value = pct;
	e.row = 4;
	NumEdit_DrawValue(e);
	PHASE_PCT2(g_phasePowerT, g_mbInfoRegs[0x235 - 0x200], 100000, 5)
	e.value = pct;
	e.row = 6;
	NumEdit_DrawValue(e);
	PHASE_PCT2((int16_t)g_mbInfoRegs[0x215 - 0x200], (int16_t)g_mbInfoRegs[0x236 - 0x200], 1000000, 7)
	e.value = pct;
	e.row = 8;
	NumEdit_DrawValue(e);
}