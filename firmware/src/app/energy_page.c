/* 0x20428 - energy statistic page (0 today .. 5): the calibrated counters of the period (plus
 * today's for the longer periods), the self-consumption ratios (Ratio_Calc) and ten label rows */
#include <stdint.h>
#include "me3k_enums.h"

#define u8  uint8_t
#define u16 uint16_t
#define u32 uint32_t

typedef struct {
	u32 tot1;   /* +0x00 */
	u32 rest1;  /* +0x04 */
	u16 inv1;   /* +0x08 */
	u32 part1;  /* +0x0C */
	u16 pct1;   /* +0x10 per 10000 */
	u32 tot2;   /* +0x14 */
	u32 rest2;  /* +0x18 */
	u16 inv2;   /* +0x1C */
	u32 part2;  /* +0x20 */
	u16 pct2;   /* +0x24 */
} Ratio_t;
typedef struct { int v[10]; } EPeriod_t;
extern void Ratio_Calc(Ratio_t *r, EPeriod_t q);

extern int g_energyStats[5][10];
extern u8 g_energyCalib[8];
extern u32 maybe_g_energyPending[8];   /* 0x100052CC */
extern u32 g_energyStatsDate;   /* 0x2007C14C */
extern struct { u32 idx; const char *text[10]; } g_energyPeriodNames[6];
extern struct { const char *text[10]; u8 row; u8 col; u8 w; u8 vcol; u8 pad[4]; } g_energyRowLabels[10];
extern u8 g_language;
extern void Energy_FormatKwh(u32 v, char *out);
extern void Pct_Format(u32 v, char *out);
extern void Hex8_ToText(u32 v, char *s);
extern void LCD_DrawTextAligned(u8 mode, u8 col, u8 row, const char *s, u8 inv);
extern u8 LCD_DrawText(u8 col, u8 row, const char *s, u8 inv);
extern void LCD_Text(u8 col, u8 row, const char *s);

#define CAL(p, i) e[p].v[i] = g_energyStats[p][i] * g_energyCalib[i] / 100

void Energy_DrawPage(u8 page)
{
	char txt[12][15];
	char *s[12];
	Ratio_t r;
	EPeriod_t e[5];
	u8 i;

	if (page > 5)
		return;
	CAL(0, 1);
	CAL(0, 0);
	CAL(0, 6);
	CAL(0, 7);
	CAL(0, 2);
	CAL(0, 3);
	CAL(0, 5);
	CAL(0, 4);
	if (page != 0) {
		CAL(page, 1);
		CAL(page, 0);
		CAL(page, 6);
		CAL(page, 7);
		CAL(page, 2);
		CAL(page, 3);
		CAL(page, 5);
		CAL(page, 4);
		e[page].v[1] += e[0].v[1];
		e[page].v[0] += e[0].v[0];
		e[page].v[6] += e[0].v[6];
		e[page].v[7] += e[0].v[7];
		e[page].v[2] += e[0].v[2];
		e[page].v[3] += e[0].v[3];
		e[page].v[5] += e[0].v[5];
		e[page].v[4] += e[0].v[4];
	}
	for (i = 0; i < 12; i++)
		s[i] = txt[i];
	Ratio_Calc(&r, e[page]);
	Energy_FormatKwh(r.tot1, s[0]);
	Energy_FormatKwh(r.rest1, s[1]);
	Pct_Format(r.inv1, s[2]);
	Energy_FormatKwh(r.part1, s[3]);
	Pct_Format(r.pct1, s[4]);
	Energy_FormatKwh(r.tot2, s[5]);
	Energy_FormatKwh(r.rest2, s[6]);
	Pct_Format(r.inv2, s[7]);
	Energy_FormatKwh(r.part2, s[8]);
	Pct_Format(r.pct2, s[9]);
	Energy_FormatKwh(maybe_g_energyPending[5], s[10]);
	Hex8_ToText(g_energyStatsDate, s[11]);
	LCD_DrawTextAligned(ALIGN_CENTER, 0, 0, g_energyPeriodNames[page].text[g_language], 0);
	for (i = 0; i < 10; i++) {
		LCD_DrawText(g_energyRowLabels[i].col, g_energyRowLabels[i].row, g_energyRowLabels[i].text[g_language], 0);
		LCD_Text(g_energyRowLabels[i].vcol, g_energyRowLabels[i].row, " \t\t   ");
		LCD_Text(g_energyRowLabels[i].vcol, g_energyRowLabels[i].row, s[i]);
	}
}
