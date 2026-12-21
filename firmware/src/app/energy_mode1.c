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

ME3K_AS_BUILT(int, Tou_ActivePower_bcd8, Tou_ActivePower, (uint8_t a, BcdTime_t t, uint16_t x));   /* defined (uint8_t, BcdClock_t, int); the caller passes 8 clock bytes and a uint16_t; see me3k/as_built.h */

/* 0x4F978 */
void EnergyMode_1(void)
{
	int p;
	p = Tou_ActivePower_bcd8(0, *(BcdTime_t *)&g_clockBcd, g_invStatus.soc);
	if (p < 0) {
		if (g_touNoRule == 1) {
			EnergyMode_0();
		} else {
			g_touNoRule = 1;
			SysFlags_B2Write(SYSF_B2_ENERGY_BITS, 0);   /* CE_MODIFIED: locked */
			g_dspPowerOffsetW = 0;
		}
	} else if (p == 0) {
		g_touNoRule = 0;
		SysFlags_B2Write(SYSF_B2_ENERGY_BITS, SYSF_B2_DISCHARGE_BLOCKED);   /* CE_MODIFIED: locked */
		g_dspPowerOffsetW = 0;
	} else {
		g_touNoRule = 0;
		SysFlags_B2Write(SYSF_B2_ENERGY_BITS, SYSF_B2_ENERGY_BITS);   /* CE_MODIFIED: locked */
		g_dspDischargePowerW = 0;
		g_dspChargePowerW = p;
	}
	g_dspCmdMode = DSPCMD_AUTO;
}


/* 0x56710 - two ratios (per 10000) of part / total, with the rests */
void Ratio_Calc(Ratio_t *r, RatioArgs_t q)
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


/* 0x58F10 - Timing mode: charge with the set power inside the charge window, discharge inside
 * the discharge window (windows may wrap past midnight; times are BCD hour << 8 | minute) */
void EnergyMode_2(void)
{
	uint16_t pw = 0;
	int k;

	if (EnergyMode_0() == 0) {
		g_tmChgStart = g_timingCfg[TIMINGCFG_CHG_START].val;
		g_tmChgEnd = g_timingCfg[TIMINGCFG_CHG_END].val;
		g_tmChgPower = g_timingCfg[TIMINGCFG_CHG_POWER].val;
		g_tmDisStart = g_timingCfg[TIMINGCFG_DIS_START].val;
		g_tmDisEnd = g_timingCfg[TIMINGCFG_DIS_END].val;
		g_tmDisPower = g_timingCfg[TIMINGCFG_DIS_POWER].val;
		g_tmNow = g_clockBcd.min + (g_clockBcd.hour << 8);
		/* CE_MODIFIED: three windows, each Charge, Discharge or Auto, and a window switched OFF counts as
		 * no window (gcc/port/ce_menu.c, Timing Mode). The original: the charge window, else the
		 * discharge window (windows may wrap past midnight; the end minute belongs to the window). */
		k = CE_Timing_Command(&pw);
		if (k == TMCMD_CHARGE) {
			g_dspCmdMode = DSPCMD_CHARGE;
			g_dspDischargePowerW = 0;
			g_dspChargePowerW = pw;
		} else if (k == TMCMD_DISCHARGE) {
			g_dspCmdMode = DSPCMD_DISCHARGE;
			g_dspDischargePowerW = pw;
			g_dspChargePowerW = 0;
		} else if (k == TMCMD_AUTO) {
			/* an Auto window: what EnergyMode_0 decided, as in work mode Auto; no power left over
			 * from a charge or discharge window (with forcedCharge 0 and AUTO, Auto sends 0 too) */
			if (g_dspCmdMode == DSPCMD_AUTO)
				g_dspChargePowerW = g_dspDischargePowerW = 0;
		} else {
			g_dspCmdMode = DSPCMD_STANDBY;
			g_dspChargePowerW = g_dspDischargePowerW = 0;
		}
	}
}
