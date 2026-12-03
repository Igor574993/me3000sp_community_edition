/* 0x58C04 - factory / demo values: clear the energy statistics, load the Modbus info registers
 * from k_mbTestRegs and derive the status values from them, reset the Pylontech module table,
 * CAN state, Modbus address (1) and the time-of-use schedule (4 default slots) */
#include <stdint.h>
#include "me3k/settings.h"
#include "me3k/util.h"
#include "me3k/battery.h"
#include "me3k/dsplink.h"
#include "me3k/modbus.h"
#include "me3k/system.h"
#include "me3k/sys_flags.h"
#include "me3k/inv_status.h"
#include "me3k/energy.h"
#include "me3k/as_built.h"
ME3K_AS_BUILT_DATA(uint16_t, g_energyStatsU16[5][20], g_energyStats);   /* g_energyStats as halfwords, the clearing below counts in them; see me3k/as_built.h */

/* NO BIN MATCH, SAME EFFECT (maybe_TestValues_Load): same size; r0/r1 swapped in the four g_mbInfoRegs[62..65] = 0 stores */
void maybe_TestValues_Load(void)
{
	uint16_t i;
	uint16_t k;

#ifdef __CC_ARM
	for (k = 0; k < 5; k++)
		for (i = 0; i < sizeof(g_energyStatsU16) / 2; i++)
			g_energyStatsU16[k][i] = 0;
#else
	{
		/* the original clears 360 bytes from g_energyStats on: each row k gets sizeof(whole array)
		 * / 2 halfwords, past the end of the array into the next globals (maybe_g_energyPending ...).
		 * Same stores, through a pointer the compiler cannot bound (indexing past an array is UB) */
		uint16_t *p = &g_energyStatsU16[0][0];
		__asm__ ("" : "+r" (p));
		for (k = 0; k < 5; k++)
			for (i = 0; i < sizeof(g_energyStatsU16) / 2; i++)
				p[k * 20 + i] = 0;
	}
#endif
	for (i = 0; i < 20; i++)
		((uint16_t *)maybe_g_energyPending)[i] = 0;
	for (i = 0; i < 88; i++)
		g_mbInfoRegs[i] = k_mbTestRegs[i];
	g_invStatus.gridV = g_mbInfoRegs[0x206 - 0x200];
	g_invStatus.gridI = g_mbInfoRegs[0x207 - 0x200];
	g_invStatus.gridBV = g_mbInfoRegs[0x208 - 0x200];
	g_invStatus.gridBI = g_mbInfoRegs[0x209 - 0x200];
	g_invStatus.gridCV = g_mbInfoRegs[0x20A - 0x200];
	g_invStatus.gridCI = g_mbInfoRegs[0x20B - 0x200];
	g_invStatus.gridFreq = g_mbInfoRegs[0x20C - 0x200];
	g_invStatus.battV = 0x237;
	INV_SET_WORD(battI, g_mbInfoRegs[0x20F - 0x200]);
	INV_SET_WORD(gridPower, g_mbInfoRegs[0x212 - 0x200]);
	((int16_t *)g_mbInfoRegs)[0x212 - 0x200] = ((int16_t *)g_mbInfoRegs)[0x212 - 0x200] / 10;
	g_invStatus.loadPower = (int16_t)g_mbInfoRegs[0x213 - 0x200];
	g_mbInfoRegs[0x213 - 0x200] = g_mbInfoRegs[0x213 - 0x200] / 10;
	INV_SET_WORD(invPower, g_mbInfoRegs[0x214 - 0x200]);
	((int16_t *)g_mbInfoRegs)[0x214 - 0x200] = ((int16_t *)g_mbInfoRegs)[0x214 - 0x200] / 10;
	INV_SET_WORD(pvPower, g_mbInfoRegs[0x215 - 0x200]);
	((int16_t *)g_mbInfoRegs)[0x215 - 0x200] = ((int16_t *)g_mbInfoRegs)[0x215 - 0x200] / 10;
	g_invStatus.wait = g_mbInfoRegs[0x22A - 0x200];
	g_invStatus.innerTempC = g_mbInfoRegs[0x238 - 0x200];
	MemCopy16(&g_invStatus, g_mbInfoRegs, 12);
	MemCopy16(&g_invStatus.alerts.w, &g_mbInfoRegs[0x22B - 0x200], 2);
	g_invStatus.soc = g_mbInfoRegs[0x210 - 0x200];
	g_invStatus.battTempC = (int16_t)g_mbInfoRegs[0x211 - 0x200];
	g_invStatus.battCycles = g_mbInfoRegs[0x22C - 0x200];
	for (i = 0; i < 8; i++) {
		g_pylonBatt[i].soc = 80;
		g_pylonBatt[i].failCount = 6;
	}
	g_mbInfoRegs[0x23E - 0x200] = 0;
	g_mbInfoRegs[0x23F - 0x200] = 0;
	g_mbInfoRegs[0x240 - 0x200] = 0;
	g_mbInfoRegs[0x241 - 0x200] = 0;
	g_canStarted = 0;
	g_bmsCanFrameCnt = 0;
	g_unk_2007c164 = 0;
	g_lastReadings.idx = 0;
	g_modbusAddr = 1;
	g_dspChargePowerW = 0;
	g_sysFlags.b2.forcedCharge = 0;
	g_sysFlags.b2.dischargeBlocked = 0;
	g_sysFlags.b1.bmsCommOk = 0;
	MemFill(g_touSchedule, 0, 0x90);
	for (i = 0; i < 4; i++) {
		g_touSchedule[i].h[1] = 1;
		g_touSchedule[i].h[3] = 5;
		g_touSchedule[i].h[5] = 100;
		g_touSchedule[i].h[6] = 2500;
		g_touSchedule[i].h[7] = 0;
		g_touSchedule[i].h[8] = 1;
		g_touSchedule[i].h[9] = 11;
		g_touSchedule[i].h[10] = 31;
		g_touSchedule[i].h[11] = 1;
		g_touSchedule[i].h[12] = 1;
		g_touSchedule[i].h[13] = 1;
		g_touSchedule[i].h[14] = 1;
		g_touSchedule[i].h[15] = 1;
		g_touSchedule[i].h[16] = 1;
		g_touSchedule[i].h[17] = 1;
	}
}

