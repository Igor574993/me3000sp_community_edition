/* 0x20428 - energy statistic page (0 today .. 5): the calibrated counters of the period (plus
 * today's for the longer periods), the self-consumption ratios (Ratio_Calc) and ten label rows */
#include <stdint.h>
#include "me3k_enums.h"
#include "me3k/lcd.h"
#include "me3k/ui.h"
#include "me3k/util.h"
#include "me3k/energy.h"
#include "me3k/settings.h"
#include "me3k/as_built.h"
#define g_energyStatsInt ((int (*)[10])g_energyStats)   /* g_energyStats (me3k/energy.h) as signed words: the page computes with int */

typedef struct { int v[10]; } PeriodEnergy_t;   /* a period's counters, calibrated (EnergyRec_t order) */
ME3K_AS_BUILT(void, Ratio_Calc_period, Ratio_Calc, (Ratio_t *r, PeriodEnergy_t q));   /* defined with a RatioArgs_t q (the same 40 bytes' first six words); see me3k/as_built.h */

/* CE_MODIFIED: 64 bit (original: int, which overflows above 21,474 kWh at 100 %) */
#define CAL(p, i) e[p].v[i] = (int)((long long)g_energyStatsInt[p][i] * g_energyCalib[i] / 100)

void Energy_DrawPage(uint8_t page)
{
	char txt[12][15];
	char *s[12];
	Ratio_t r;
	PeriodEnergy_t e[5];
	uint8_t i;

	if (page > 5)
		return;
	CAL(ENERGYREC_TODAY, ENERGYCNT_CHARGE);
	CAL(ENERGYREC_TODAY, ENERGYCNT_DISCHARGE);
	CAL(ENERGYREC_TODAY, 6);
	CAL(ENERGYREC_TODAY, 7);
	CAL(ENERGYREC_TODAY, ENERGYCNT_BOUGHT);
	CAL(ENERGYREC_TODAY, ENERGYCNT_SOLD);
	CAL(ENERGYREC_TODAY, ENERGYCNT_LOAD);
	CAL(ENERGYREC_TODAY, ENERGYCNT_GENERATION);
	if (page != ENERGYREC_TODAY) {
		CAL(page, ENERGYCNT_CHARGE);
		CAL(page, ENERGYCNT_DISCHARGE);
		CAL(page, 6);
		CAL(page, 7);
		CAL(page, ENERGYCNT_BOUGHT);
		CAL(page, ENERGYCNT_SOLD);
		CAL(page, ENERGYCNT_LOAD);
		CAL(page, ENERGYCNT_GENERATION);
		e[page].v[ENERGYCNT_CHARGE] += e[ENERGYREC_TODAY].v[ENERGYCNT_CHARGE];
		e[page].v[ENERGYCNT_DISCHARGE] += e[ENERGYREC_TODAY].v[ENERGYCNT_DISCHARGE];
		e[page].v[6] += e[ENERGYREC_TODAY].v[6];
		e[page].v[7] += e[ENERGYREC_TODAY].v[7];
		e[page].v[ENERGYCNT_BOUGHT] += e[ENERGYREC_TODAY].v[ENERGYCNT_BOUGHT];
		e[page].v[ENERGYCNT_SOLD] += e[ENERGYREC_TODAY].v[ENERGYCNT_SOLD];
		e[page].v[ENERGYCNT_LOAD] += e[ENERGYREC_TODAY].v[ENERGYCNT_LOAD];
		e[page].v[ENERGYCNT_GENERATION] += e[ENERGYREC_TODAY].v[ENERGYCNT_GENERATION];
	}
	for (i = 0; i < 12; i++)
		s[i] = txt[i];
	Ratio_Calc_period(&r, e[page]);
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
	Energy_FormatKwh(g_dspEnergyAtHello[ENERGYCNT_LOAD], s[10]);
	Hex8_ToText(g_energyStatsDate, s[11]);
	LCD_DrawTextAligned(ALIGN_CENTER, 0, 0, g_energyPeriodNames[page].text[g_language], 0);
	for (i = 0; i < 10; i++) {
		LCD_DrawText(g_energyRowLabels[i].col, g_energyRowLabels[i].row, g_energyRowLabels[i].text[g_language], 0);
		LCD_Text(g_energyRowLabels[i].vcol, g_energyRowLabels[i].row, " \t\t   ");
		LCD_Text(g_energyRowLabels[i].vcol, g_energyRowLabels[i].row, s[i]);
	}
}
