/* Energy management mode 1 (self consumption) and the charge/discharge ratio helper. */
#include <stdint.h>
#include "me3k_enums.h"
#include "me3k/ce.h"
#include "me3k/energy.h"
#include "me3k/dsplink.h"
#include "me3k/sys_flags.h"
#include "me3k/inv_status.h"
#include "me3k/clock.h"
#include "me3k/as_built.h"

typedef struct { uint8_t sec, min, hour, wday, day, month, year, pad; } BcdTime8_t;
ME3K_AS_BUILT(int, Tou_ActivePower_bcd8, Tou_ActivePower, (uint8_t a, BcdTime8_t t, uint16_t x));   /* defined (uint8_t, Clock7_t, int); the caller passes 8 clock bytes and a uint16_t; see me3k/as_built.h */

/* 0x4F978 */
void EnergyMode_1(void)
{
	int p;
	p = Tou_ActivePower_bcd8(0, *(BcdTime8_t *)g_clockBcd, g_invStatus.soc);
	if (p < 0) {
		if (g_unk_2007c1b2 == 1) {
			EnergyMode_0();
		} else {
			g_unk_2007c1b2 = 1;
			g_sysFlags.b2.forcedCharge = 0;
			g_sysFlags.b2.dischargeBlocked = 0;
			g_dspPowerOffsetW = 0;
		}
	} else if (p == 0) {
		g_unk_2007c1b2 = 0;
		g_sysFlags.b2.forcedCharge = 0;
		g_sysFlags.b2.dischargeBlocked = 1;
		g_dspPowerOffsetW = 0;
	} else {
		g_unk_2007c1b2 = 0;
		g_sysFlags.b2.forcedCharge = 1;
		g_sysFlags.b2.dischargeBlocked = 1;
		g_dspDischargePowerW = 0;
		g_dspChargePowerW = p;
	}
	g_dspCmdMode = DSPCMD_AUTO;
}

typedef struct
{
	uint32_t tot1;   /* +0x00 */
	uint32_t rest1;  /* +0x04 */
	uint16_t inv1;   /* +0x08 */
	uint32_t part1;  /* +0x0C */
	uint16_t pct1;   /* +0x10 per 10000 */
	uint32_t tot2;   /* +0x14 */
	uint32_t rest2;  /* +0x18 */
	uint16_t inv2;   /* +0x1C */
	uint32_t part2;  /* +0x20 */
	uint16_t pct2;   /* +0x24 */
} Ratio_t;
typedef struct { uint32_t w0, w1, part2, part1, tot1, tot2; } RatioIn_t;

/* 0x56710 - two ratios (per 10000) of part / total, with the rests */
void Ratio_Calc(Ratio_t *r, RatioIn_t q)
{
	unsigned long long num;
	uint32_t den;
	r->tot1 = q.tot1;
	r->part1 = q.part1;
	if (r->tot1 > r->part1) {
		r->rest1 = r->tot1 - r->part1;
		num = 10000ULL * r->part1;
		den = r->tot1;
		r->pct1 = num / den;
		r->inv1 = 10000 - r->pct1;
	} else {
		r->rest1 = 0;
		r->pct1 = 10000;
		r->inv1 = 0;
	}
	r->tot2 = q.tot2;
	r->part2 = q.part2;
	if (r->tot2 > r->part2) {
		r->rest2 = r->tot2 - r->part2;
		num = 10000ULL * r->part2;
		den = r->tot2;
		r->pct2 = num / den;
		r->inv2 = 10000 - r->pct2;
	} else {
		r->rest2 = 0;
		r->pct2 = 10000;
		r->inv2 = 0;
	}
}

#ifndef __CC_ARM
/* Community Edition: a window switched OFF in the Timing Mode menu counts as no window */
#define CE_CHG_ON CE_Timing_ChgOn()
#define CE_DIS_ON CE_Timing_DisOn()
#else
#define CE_CHG_ON 1
#define CE_DIS_ON 1
#endif

/* 0x58F10 - Timing mode: charge with the set power inside the charge window, discharge inside
 * the discharge window (windows may wrap past midnight; times are BCD hour << 8 | minute) */
void EnergyMode_2(void)
{
	if (EnergyMode_0() == 0) {
		g_tmChgStart = g_timingCfg[0].val;
		g_tmChgEnd = g_timingCfg[1].val;
		g_tmChgPower = g_timingCfg[2].val;
		g_tmDisStart = g_timingCfg[3].val;
		g_tmDisEnd = g_timingCfg[4].val;
		g_tmDisPower = g_timingCfg[5].val;
		g_tmNow = g_clockBcd[1] + (g_clockBcd[2] << 8);
		if (CE_CHG_ON && ((g_tmNow >= g_tmChgStart && g_tmNow <= g_tmChgEnd)
			|| (g_tmChgStart > g_tmChgEnd && (g_tmNow >= g_tmChgStart || g_tmNow <= g_tmChgEnd)))) {
			g_dspCmdMode = DSPCMD_CHARGE;
			g_dspDischargePowerW = 0;
			g_dspChargePowerW = g_tmChgPower;
		} else if (CE_DIS_ON && ((g_tmNow >= g_tmDisStart && g_tmNow <= g_tmDisEnd)
			|| (g_tmDisStart > g_tmDisEnd && (g_tmNow >= g_tmDisStart || g_tmNow <= g_tmDisEnd)))) {
			g_dspCmdMode = DSPCMD_DISCHARGE;
			g_dspDischargePowerW = g_tmDisPower;
			g_dspChargePowerW = 0;
		} else {
			g_dspCmdMode = DSPCMD_STANDBY;
			g_dspChargePowerW = g_dspDischargePowerW = 0;
		}
	}
}
