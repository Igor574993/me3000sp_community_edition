/* 0x37298 - Timing Mode values: records 0, 1, 3, 4 hold a BCD time (hour:minute in the high and
 * low byte) returned as binary hour << 8 | minute; records 2 and 5 are returned raw. (cases 2 and 5 come last in the source) */
#include <stdint.h>
#include "me3k/ce.h"
#include "me3k/energy.h"
#include "me3k/ui.h"

#define BCD2BIN(x) (((x) & 0xF) + ((x) >> 4) * 10)

uint16_t TimingCfg_GetValue(uint8_t n)
{
	uint16_t r = 0;
	int hi, lo;
	switch (n) {
	case 0:
		hi = g_timingCfg[TIMINGCFG_CHG_START].val >> 8; hi = BCD2BIN(hi);
		lo = g_timingCfg[TIMINGCFG_CHG_START].lo; lo = BCD2BIN(lo);
		r = lo | hi << 8;
		break;
	case 1:
		hi = g_timingCfg[TIMINGCFG_CHG_END].val >> 8; hi = BCD2BIN(hi);
		lo = g_timingCfg[TIMINGCFG_CHG_END].lo; lo = BCD2BIN(lo);
		r = lo | hi << 8;
		break;
	case 3:
		hi = g_timingCfg[TIMINGCFG_DIS_START].val >> 8; hi = BCD2BIN(hi);
		lo = g_timingCfg[TIMINGCFG_DIS_START].lo; lo = BCD2BIN(lo);
		r = lo | hi << 8;
		break;
	case 4:
		hi = g_timingCfg[TIMINGCFG_DIS_END].val >> 8; hi = BCD2BIN(hi);
		lo = g_timingCfg[TIMINGCFG_DIS_END].lo; lo = BCD2BIN(lo);
		r = lo | hi << 8;
		break;
	case 2:
		r = g_timingCfg[TIMINGCFG_CHG_POWER].val;
		break;
	case 5:
		r = g_timingCfg[TIMINGCFG_DIS_POWER].val;
		break;
	default:
		break;
	}
	return r;
}

#define D(i) ((uint8_t)g_touEditDigits[i])
#define S(i) (g_touEditDigits[i])

/* 0x56BAC - Timing mode editor: build the charge / discharge windows (BCD hh:mm) and powers from
 * the digits; 1 when all fields are valid and the two windows do not overlap.
 * CE_MODIFIED: no caller left (CE_Timing_Ok, gcc/port/ce_menu.c, checks the values themselves) */
uint8_t Timing_CheckWindows(void)
{
	struct { uint8_t csH, csM, ceH, ceM; uint16_t cp; uint8_t dsH, dsM, deH, deM; uint16_t dp; } t;

	t.csH = D(1) + (D(0) << 4);
	t.csM = D(3) + (D(2) << 4);
	t.ceH = D(5) + (D(4) << 4);
	t.ceM = D(7) + (D(6) << 4);
	t.cp = S(8) * 1000 + S(9) * 100 + S(10) * 10 + S(11);
	t.dsH = D(13) + (D(12) << 4);
	t.dsM = D(15) + (D(14) << 4);
	t.deH = D(17) + (D(16) << 4);
	t.deM = D(19) + (D(18) << 4);
	t.dp = S(20) * 1000 + S(21) * 100 + S(22) * 10 + S(23);	g_tmChgStart = t.csM + (t.csH << 8);
	g_tmChgEnd = t.ceM + (t.ceH << 8);
	g_tmChgPower = t.cp;
	g_tmDisStart = t.dsM + (t.dsH << 8);
	g_tmDisEnd = t.deM + (t.deH << 8);
	g_tmDisPower = t.dp;
	if (t.csH > 0x23 || t.ceH > 0x23 || t.dsH > 0x23 || t.deH > 0x23 || t.csM > 0x59 || t.ceM > 0x59
		|| t.dsM > 0x59 || t.deM > 0x59 || t.cp > 3000 || t.dp > 3000)
		return 0;
	/* CE_MODIFIED: no two windows that are ON overlap, window 3 of the Community Edition included
	 * (gcc/port/ce_menu.c, Timing Mode); the original tested the two windows with this rule, inline */
	return (uint8_t)CE_Timing_WindowsOk(g_tmChgStart, g_tmChgEnd, g_tmDisStart, g_tmDisEnd);
}
