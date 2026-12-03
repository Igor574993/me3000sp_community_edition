/* Energy management mode 1 (self consumption) and the charge/discharge ratio helper. */
#include <stdint.h>
#include "me3k_enums.h"

#define u8  uint8_t
#define u16 uint16_t
#define u32 uint32_t

typedef struct { u8 sec, min, hour, wday, day, month, year, pad; } BcdTime8_t;
extern u8 g_clockBcd[8];   /* 0x2007C0A6 */
extern struct { u8 b[0x58]; u16 x58; } g_invStatus;   /* 0x100014D6 */
extern int Tou_ActivePower(u8 a, BcdTime8_t t, u16 x);
extern u8 g_unk_2007c1b2;
extern struct { u8 b0, b1; struct { u8 f0 : 5; u8 hold : 1; u8 f6 : 1; u8 f7 : 1; } b2; } g_sysFlags;
extern u8 g_dspCmdMode;   /* 0x2007C1E0 */
extern u16 g_dspChargePowerW, g_dspDischargePowerW;   /* 0x2007C1E2 0x2007C1E4 */
extern int16_t g_dspPowerOffsetW;   /* 0x2007C1E6 */
extern u8 EnergyMode_0(void);

/* 0x4F978 */
void EnergyMode_1(void)
{
	int p;
	p = Tou_ActivePower(0, *(BcdTime8_t *)g_clockBcd, g_invStatus.x58);
	if (p < 0) {
		if (g_unk_2007c1b2 == 1) {
			EnergyMode_0();
		} else {
			g_unk_2007c1b2 = 1;
			g_sysFlags.b2.hold = 0;
			g_sysFlags.b2.f6 = 0;
			g_dspPowerOffsetW = 0;
		}
	} else if (p == 0) {
		g_unk_2007c1b2 = 0;
		g_sysFlags.b2.hold = 0;
		g_sysFlags.b2.f6 = 1;
		g_dspPowerOffsetW = 0;
	} else {
		g_unk_2007c1b2 = 0;
		g_sysFlags.b2.hold = 1;
		g_sysFlags.b2.f6 = 1;
		g_dspDischargePowerW = 0;
		g_dspChargePowerW = p;
	}
	g_dspCmdMode = DSPCMD_AUTO;
}

typedef struct
{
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
typedef struct { u32 w0, w1, part2, part1, tot1, tot2; } RatioIn_t;

/* 0x56710 - two ratios (per 10000) of part / total, with the rests */
void Ratio_Calc(Ratio_t *r, RatioIn_t q)
{
	unsigned long long num;
	u32 den;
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

typedef struct { u16 val; u8 kind; u8 row; u8 col; u8 _5; } TimingCfg_t;
extern TimingCfg_t g_timingCfg[6];
extern u16 g_tmChgStart, g_tmChgEnd, g_tmDisStart, g_tmDisEnd, g_tmChgPower, g_tmDisPower;
extern u16 g_tmNow;
#ifndef __CC_ARM
/* Community Edition: a window switched OFF in the Timing Mode menu counts as no window */
extern int CE_Timing_ChgOn(void), CE_Timing_DisOn(void);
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
