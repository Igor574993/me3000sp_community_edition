/* 0x52EC4 - energy statistics rollover. last = BCD date of the previous update
 * (year << 24 | month << 16 | x << 8 | day). When the date changed, the running counters
 * g_dspEnergyAtHello[0..7] are added to the total block and, as far as still in the same period, to
 * the year / month / week blocks of g_energyStats (10 words each: 8 counters, date stamp,
 * checksum); a block whose period ended is cleared instead. Every block is saved to the EEPROM
 * (0x2228.., mirror 0x6228..). Then the running counters are cleared. */
#include <stdint.h>
#include "me3k/clock.h"
#include "me3k/eeprom.h"
#include "me3k/energy.h"
#include "me3k/util.h"
#include "me3k/as_built.h"

typedef struct { uint16_t y, m, d, dow; } Date_t;
ME3K_AS_BUILT(int, Days_Between_date, Days_Between, (Date_t a, Date_t b));   /* defined uint16_t (Ymd_t, Ymd_t); see me3k/as_built.h */

#define STAMP (g_clockBcd.year << 24 | g_clockBcd.month << 16 | g_clockBcd.wday << 8 | g_clockBcd.day)
#define BIN(x) (((x) & 0x0F) + ((x) >> 4) * 10)
#define ADD8(r) \
	g_energyStats[r].w[0] += g_dspEnergyAtHello[0]; \
	g_energyStats[r].w[1] += g_dspEnergyAtHello[1]; \
	g_energyStats[r].w[2] += g_dspEnergyAtHello[2]; \
	g_energyStats[r].w[3] += g_dspEnergyAtHello[3]; \
	g_energyStats[r].w[4] += g_dspEnergyAtHello[4]; \
	g_energyStats[r].w[5] += g_dspEnergyAtHello[5]; \
	g_energyStats[r].w[6] += g_dspEnergyAtHello[6]; \
	g_energyStats[r].w[7] += g_dspEnergyAtHello[7]
#define SAVE(r, ee) \
	g_energyStats[r].w[8] = STAMP; \
	g_energyStats[r].w[9] = SumWords(g_energyStats[r].w, 9); \
	Eeprom_Write(g_energyStats[r].w, ee, EE_ENERGY_REC_SIZE); \
	Eeprom_Write(g_energyStats[r].w, ee + EE_MIRROR, EE_ENERGY_REC_SIZE)
#define CLEAR(r) MemFill(g_energyStats[r].w, 0, 32)

/* NO BIN MATCH, SAME EFFECT (EnergyStats_RollOver): 88 bytes larger: in the s[k] += t[i] runs the original keeps the sum in r1 and reloads the base into r0 (add r1,r0; ldr r0,=E; str r1; the next load reuses r0), 5.06u7 uses add r0,r1 and a mov r0,r1 per statement */
void EnergyStats_RollOver(uint32_t last)
{
	uint8_t t[7];                 /* previous date, laid out like the clock: [3] x, [4] day, [5] month, [6] year */
	Date_t prev, now;
	int days;

	t[6] = last >> 24;
	t[5] = last >> 16;
	t[3] = last >> 8;
	t[4] = last;
	if (t[6] != g_clockBcd.year || t[5] != g_clockBcd.month || t[4] != g_clockBcd.day) {
		if (t[6] != g_clockBcd.year) {
			ADD8(ENERGYREC_TOTAL);
			SAVE(ENERGYREC_TOTAL, EE_ENERGY_REC(ENERGYREC_TOTAL));
			CLEAR(ENERGYREC_YEAR);
			SAVE(ENERGYREC_YEAR, EE_ENERGY_REC(ENERGYREC_YEAR));
			CLEAR(ENERGYREC_MONTH);
			SAVE(ENERGYREC_MONTH, EE_ENERGY_REC(ENERGYREC_MONTH));
		} else if (t[5] != g_clockBcd.month) {
			ADD8(ENERGYREC_TOTAL);
			SAVE(ENERGYREC_TOTAL, EE_ENERGY_REC(ENERGYREC_TOTAL));
			ADD8(ENERGYREC_YEAR);
			SAVE(ENERGYREC_YEAR, EE_ENERGY_REC(ENERGYREC_YEAR));
			CLEAR(ENERGYREC_MONTH);
			SAVE(ENERGYREC_MONTH, EE_ENERGY_REC(ENERGYREC_MONTH));
		} else if (t[4] != g_clockBcd.day) {
			ADD8(ENERGYREC_TOTAL);
			SAVE(ENERGYREC_TOTAL, EE_ENERGY_REC(ENERGYREC_TOTAL));
			ADD8(ENERGYREC_YEAR);
			SAVE(ENERGYREC_YEAR, EE_ENERGY_REC(ENERGYREC_YEAR));
			ADD8(ENERGYREC_MONTH);
			SAVE(ENERGYREC_MONTH, EE_ENERGY_REC(ENERGYREC_MONTH));
		}
		now.y = BIN(g_clockBcd.year);
		now.m = BIN(g_clockBcd.month);
		now.d = BIN(g_clockBcd.day);
		now.dow = Bcd_DayOfWeek(g_clockBcd.year, g_clockBcd.month, g_clockBcd.day);
		prev.y = BIN(t[6]);
		prev.m = BIN(t[5]);
		prev.d = BIN(t[4]);
		prev.dow = Bcd_DayOfWeek(t[6], t[5], t[4]);
		days = Days_Between_date(prev, now);
		if ((days > 0 && prev.dow > now.dow) || days > 6) {
			CLEAR(ENERGYREC_WEEK);
			SAVE(ENERGYREC_WEEK, EE_ENERGY_REC(ENERGYREC_WEEK));
		} else {
			ADD8(ENERGYREC_WEEK);
			SAVE(ENERGYREC_WEEK, EE_ENERGY_REC(ENERGYREC_WEEK));
		}
		MemFill(g_dspEnergyAtHello, 0, 32);
		/* CE_MODIFIED: booked up to today (original: the old date stayed until midnight, and a second hello of
		 * the DSPs on the same day was booked again) */
		g_energyStatsDate = STAMP;
	}
}
