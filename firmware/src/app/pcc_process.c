/* 0x22880 - PCC / G100 export limitation supervisor (runs every second). Sends the limit
 * settings to the DSP (command 4) when anything changed, and keeps the trip bookkeeping:
 * f01 / f02 = trip counters (10 min / 24 h windows, time stamps t0..t3), f2c = number of
 * lock-outs in 30 days (t4..t6), f0f / t7 = 4 h recovery wait, f49 = recovered once. */
#include <stdint.h>
#include <string.h>
#include "me3k/dsplink.h"
#include "me3k/energy.h"
#include "me3k/clock.h"
#include "me3k/as_built.h"

ME3K_AS_BUILT(uint32_t, BcdTime_ToTimeT_pcc, BcdTime_ToTimeT, (BcdClock_t t));   /* defined time_t (BcdTime_t); see me3k/as_built.h */

/* NO BIN MATCH, SAME EFFECT (Pcc_Process): 4 bytes larger: the two places that shift the time stamps (t4 = t5, t5 = t6 and t1 = t2, t2 = t3) hold the destination / source pointers in the other registers and reload the base once more; everything else is identical */
void Pcc_Process(void)
{
	uint8_t n = 0;
	uint16_t a = 0;
	uint16_t b = 0;

	g_pccStatus.reset = g_pccCfg.flags.reset;
	g_pccStatus.lockClearReq = g_pccCfg.lockClearReq;
	g_pccStatus.f01 = g_pccCfg.f01;
	g_pccStatus.f02 = g_pccCfg.f02;
	g_pccStatus.state = g_pccCfg.state;
	g_pccStatus.faultBits = g_pccCfg.faultBits;
	g_pccStatus.f0c = g_pccCfg.f0c;
	g_pccStatus.flags = g_pccCfg.flags.byte;
	g_pccStatus.exportLimit = g_pccCfg.exportLimit;
	g_pccStatus.importLimit = g_pccCfg.importLimit;
	g_pccStatus.limitTime = g_pccCfg.limitTime;
	g_pccStatus.protectTime = g_pccCfg.protectTime;
	if (g_pccCfg.flags.reset) {
		g_pccCfg.flags.f3 = 0;
		g_pccCfg.f0c = 0;
		g_pccCfg.f01 = 0;
		g_pccCfg.f02 = 0;
	}
	if (memcmp(&g_pccStatusSent, &g_pccStatus, 12) != 0 || g_pccCfg.changed == 1) {
		g_pccCfg.changed = 0;
		memcpy(&g_pccStatusSent, &g_pccStatus, 12);
		a = g_pccCfg.limitTime * 100;
		b = g_pccCfg.protectTime * 100;
		g_pccTxBuf[n++] = 0;
		g_pccTxBuf[n++] = g_pccCfg.flags.byte;
		if (g_pccCfg.f0e) {
			g_pccCfg.f0e = 0;
			g_pccTxBuf[n - 1] |= PCCFL_RESET;
		}
		g_pccTxBuf[n++] = g_pccCfg.f01;
		g_pccTxBuf[n++] = g_pccCfg.f02;
		g_pccTxBuf[n++] = 0;
		g_pccTxBuf[n++] = g_pccCfg.exportLimit;
		g_pccTxBuf[n++] = 0;
		g_pccTxBuf[n++] = g_pccCfg.importLimit;
		g_pccTxBuf[n++] = a >> 8;
		g_pccTxBuf[n++] = a;
		g_pccTxBuf[n++] = b >> 8;
		g_pccTxBuf[n++] = b;
		ILink_SendFrameLocked(DSPVARS_PCC, g_pccTxBuf, n);
		if (g_pccCfg.f0c == 1 && g_pccCfg.flags.lockEn)
			g_pccCfg.flags.byte |= 8;
		if (g_pccCfg.state < PCCSTATE_LOW_POWER && g_pccCfg.deviceType == 1) {
			g_pccCfg.f49 = 0;
			Pcc_Save49();
		}
		Pcc_SaveFlags();
		Pcc_SaveState();
	}
	if (g_pccCfg.state == PCCSTATE_LOW_POWER && g_pccCfg.deviceType == 1 && g_pccCfg.f0f == 0 && g_pccCfg.f49 == 0) {
		{
			if (g_pccCfg.flags.lockEn) {
				g_pccCfg.f0f = 1;
				g_pccCfg.flags.byte |= PCCFL_LOCKED;
			}
			g_pccCfg.t7.b[6] = g_clockBcd.year;
			g_pccCfg.t7.b[5] = g_clockBcd.month;
			g_pccCfg.t7.b[4] = g_clockBcd.day;
			g_pccCfg.t7.b[2] = g_clockBcd.hour;
			g_pccCfg.t7.b[1] = g_clockBcd.min;
			g_pccCfg.t7.b[0] = g_clockBcd.sec;
			Pcc_SaveTime7();
			Pcc_Save0F();
		}
	} else {
		if (!g_pccCfg.flags.lockEn)
			g_pccCfg.f0f = 0;
	}
	if (g_pccCfg.f0f == 1) {
		uint32_t t = BcdTime_ToTimeT_pcc(g_clockBcd);
		if (t - BcdTime_ToTimeT_pcc(g_pccCfg.t7) >= 14400) {
			g_pccCfg.f0f = 0;
			g_pccCfg.f49 = 1;
			memset(&g_pccCfg.t7, 0, sizeof(BcdClock_t));
			Pcc_Save49();
			Pcc_Save0F();
			Pcc_SaveTime7();
		}
	} else {
		g_pccCfg.f0f = 0;
	}
	if (g_pccCfg.lockClearReq != 0) {
		g_pccCfg.f0e = 1;
		g_pccCfg.lockClearReq = 0;
		g_pccCfg.f0f = 0;
		g_pccCfg.flags.f3 = 0;
		g_pccCfg.flags.locked = 0;
		g_pccCfg.flags.reset = 0;
		g_pccCfg.state = PCCSTATE_NORMAL;
		g_pccCfg.resetCount = 0;
		memset(&g_pccCfg.t4, 0, sizeof(BcdClock_t));
		memset(&g_pccCfg.t5, 0, sizeof(BcdClock_t));
		memset(&g_pccCfg.t6, 0, sizeof(BcdClock_t));
		memset(&g_pccCfg.t7, 0, sizeof(BcdClock_t));
		memset(&g_pccCfg.t0, 0, sizeof(BcdClock_t));
		memset(&g_pccCfg.t1, 0, sizeof(BcdClock_t));
		memset(&g_pccCfg.t2, 0, sizeof(BcdClock_t));
		memset(&g_pccCfg.t3, 0, sizeof(BcdClock_t));
		g_pccCfg.f01 = 0;
		g_pccCfg.f02 = 0;
		Pcc_Save0F();
		Pcc_SaveState();
		Pcc_SaveFlags();
		Pcc_SaveResetCount();
		Pcc_SaveTime4();
		Pcc_SaveTime5();
		Pcc_SaveTime6();
		Pcc_SaveTime7();
		Pcc_Save01();
		Pcc_Save02();
		Pcc_SaveTime0();
		Pcc_SaveTime1();
		Pcc_SaveTime2();
		Pcc_Save49();
	}
	if (g_pccCfg.state == PCCSTATE_LOW_POWER && (g_pccCfg.f01 >= 2 || g_pccCfg.f02 >= 4) && !g_pccCfg.flags.lockEn) {
		g_pccCfg.resetReq = 1;
		g_pccCfg.flags.byte |= PCCFL_RESET;
	}
	if (g_pccCfg.resetReq != 0 && g_pccCfg.resetCount < 4) {
		if (g_pccCfg.flags.lockEn) {
			g_pccCfg.resetCount++;
			if (g_pccCfg.resetCount == 1) {
			g_pccCfg.t4.b[6] = g_clockBcd.year;
			g_pccCfg.t4.b[5] = g_clockBcd.month;
			g_pccCfg.t4.b[4] = g_clockBcd.day;
			g_pccCfg.t4.b[2] = g_clockBcd.hour;
			g_pccCfg.t4.b[1] = g_clockBcd.min;
			g_pccCfg.t4.b[0] = g_clockBcd.sec;
				Pcc_SaveTime4();
			} else if (g_pccCfg.resetCount == 2) {
			g_pccCfg.t5.b[6] = g_clockBcd.year;
			g_pccCfg.t5.b[5] = g_clockBcd.month;
			g_pccCfg.t5.b[4] = g_clockBcd.day;
			g_pccCfg.t5.b[2] = g_clockBcd.hour;
			g_pccCfg.t5.b[1] = g_clockBcd.min;
			g_pccCfg.t5.b[0] = g_clockBcd.sec;
				Pcc_SaveTime5();
			} else if (g_pccCfg.resetCount == 3) {
			g_pccCfg.t6.b[6] = g_clockBcd.year;
			g_pccCfg.t6.b[5] = g_clockBcd.month;
			g_pccCfg.t6.b[4] = g_clockBcd.day;
			g_pccCfg.t6.b[2] = g_clockBcd.hour;
			g_pccCfg.t6.b[1] = g_clockBcd.min;
			g_pccCfg.t6.b[0] = g_clockBcd.sec;
				Pcc_SaveTime6();
			} else {
				return;
			}
		}
		g_pccCfg.flags.reset = 0;
		g_pccCfg.resetReq = 0;
		g_pccCfg.flags.f3 = 0;
		g_pccCfg.f0c = 0;
		g_pccCfg.f01 = 0;
		g_pccCfg.f02 = 0;
		memset(&g_pccCfg.t0, 0, sizeof(BcdClock_t));
		memset(&g_pccCfg.t1, 0, sizeof(BcdClock_t));
		memset(&g_pccCfg.t2, 0, sizeof(BcdClock_t));
		memset(&g_pccCfg.t3, 0, sizeof(BcdClock_t));
		Pcc_SaveResetCount();
		Pcc_Save01();
		Pcc_Save02();
		Pcc_SaveFlags();
	}
	if (g_pccCfg.resetCount != 0 && g_pccCfg.deviceType == 0 && !g_pccCfg.flags.locked) {
		uint32_t t = BcdTime_ToTimeT_pcc(g_clockBcd);
		if (t - BcdTime_ToTimeT_pcc(g_pccCfg.t4) >= 2592000) {
			g_pccCfg.t4 = g_pccCfg.t5;
			memset(&g_pccCfg.t5, 0, sizeof(BcdClock_t));
			g_pccCfg.t5 = g_pccCfg.t6;
			memset(&g_pccCfg.t6, 0, sizeof(BcdClock_t));
			g_pccCfg.resetCount--;
			Pcc_SaveResetCount();
			Pcc_SaveTime4();
			Pcc_SaveTime5();
			Pcc_SaveTime6();
		}
	}
	if (g_pccCfg.f01 != 0 && g_pccCfg.state < PCCSTATE_LOW_POWER) {
		uint32_t t = BcdTime_ToTimeT_pcc(g_clockBcd);
		if (t - BcdTime_ToTimeT_pcc(g_pccCfg.t0) >= 600) {
			g_pccCfg.f01 = 0;
			Pcc_Save01();
		}
	}
	if (g_pccCfg.f02 != 0 && g_pccCfg.state < PCCSTATE_LOW_POWER) {
		uint32_t t = BcdTime_ToTimeT_pcc(g_clockBcd);
		if (t - BcdTime_ToTimeT_pcc(g_pccCfg.t1) >= 86400) {
			g_pccCfg.t1 = g_pccCfg.t2;
			memset(&g_pccCfg.t2, 0, sizeof(BcdClock_t));
			g_pccCfg.t2 = g_pccCfg.t3;
			memset(&g_pccCfg.t3, 0, sizeof(BcdClock_t));
			g_pccCfg.f02--;
			Pcc_SaveTime1();
			Pcc_SaveTime2();
			Pcc_SaveTime3();
			Pcc_Save02();
		}
	}
	if (g_pccCfg.state == PCCSTATE_CRITICAL && g_pccCfg.f01 < 2 && g_pccCfg.f02 < 4) {
		g_pccLimitTimer++;
		if (g_pccCfg.limitTime == g_pccLimitTimer) {
			g_pccCfg.f01++;
			g_pccCfg.f02++;
			Pcc_Save01();
			Pcc_Save02();
			if (g_pccCfg.f01 == 1) {
			g_pccCfg.t0.b[6] = g_clockBcd.year;
			g_pccCfg.t0.b[5] = g_clockBcd.month;
			g_pccCfg.t0.b[4] = g_clockBcd.day;
			g_pccCfg.t0.b[2] = g_clockBcd.hour;
			g_pccCfg.t0.b[1] = g_clockBcd.min;
			g_pccCfg.t0.b[0] = g_clockBcd.sec;
				Pcc_SaveTime0();
			} else {
				return;
			}
			if (g_pccCfg.f02 == 1) {
			g_pccCfg.t1.b[6] = g_clockBcd.year;
			g_pccCfg.t1.b[5] = g_clockBcd.month;
			g_pccCfg.t1.b[4] = g_clockBcd.day;
			g_pccCfg.t1.b[2] = g_clockBcd.hour;
			g_pccCfg.t1.b[1] = g_clockBcd.min;
			g_pccCfg.t1.b[0] = g_clockBcd.sec;
				Pcc_SaveTime1();
			} else if (g_pccCfg.f02 == 2) {
			g_pccCfg.t2.b[6] = g_clockBcd.year;
			g_pccCfg.t2.b[5] = g_clockBcd.month;
			g_pccCfg.t2.b[4] = g_clockBcd.day;
			g_pccCfg.t2.b[2] = g_clockBcd.hour;
			g_pccCfg.t2.b[1] = g_clockBcd.min;
			g_pccCfg.t2.b[0] = g_clockBcd.sec;
				Pcc_SaveTime2();
			} else if (g_pccCfg.f02 == 3) {
			g_pccCfg.t3.b[6] = g_clockBcd.year;
			g_pccCfg.t3.b[5] = g_clockBcd.month;
			g_pccCfg.t3.b[4] = g_clockBcd.day;
			g_pccCfg.t3.b[2] = g_clockBcd.hour;
			g_pccCfg.t3.b[1] = g_clockBcd.min;
			g_pccCfg.t3.b[0] = g_clockBcd.sec;
				Pcc_SaveTime3();
			} else {
				return;
			}
		} else if (g_pccLimitTimer > 60) {
			g_pccCfg.f01++;
			g_pccLimitTimer = 0;
		}
	} else {
		g_pccLimitTimer = 0;
	}
}
