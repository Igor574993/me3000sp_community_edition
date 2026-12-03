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

#define u8  uint8_t
#define u16 uint16_t

extern struct { u8 b[0x0A]; u16 soc; u8 c[4]; u8 failCount; u8 d; } g_pylonBatt[8];
extern struct { u8 b[0x70]; u8 x70; } g_lastReadings;   /* 0x100015F6 */
extern struct { u16 w[11]; u16 days[7]; } g_touSchedule[4];   /* +0x16: days[7] (all 1 by default) */

/* NO BIN MATCH, SAME EFFECT (maybe_TestValues_Load): same size; r0/r1 swapped in the four g_mbInfoRegs[62..65] = 0 stores */
void maybe_TestValues_Load(void)
{
	u16 i;
	u16 k;

#ifdef __CC_ARM
	for (k = 0; k < 5; k++)
		for (i = 0; i < sizeof(g_energyStatsU16) / 2; i++)
			g_energyStatsU16[k][i] = 0;
#else
	{
		/* the original clears 360 bytes from g_energyStats on: each row k gets sizeof(whole array)
		 * / 2 halfwords, past the end of the array into the next globals (maybe_g_energyPending ...).
		 * Same stores, through a pointer the compiler cannot bound (indexing past an array is UB) */
		u16 *p = &g_energyStatsU16[0][0];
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
	g_invStatus.gridV = g_mbInfoRegs[6];
	g_invStatus.gridI = g_mbInfoRegs[7];
	g_invStatus.gridBV = g_mbInfoRegs[8];
	g_invStatus.gridBI = g_mbInfoRegs[9];
	g_invStatus.gridCV = g_mbInfoRegs[10];
	g_invStatus.gridCI = g_mbInfoRegs[11];
	g_invStatus.gridFreq = g_mbInfoRegs[12];
	g_invStatus.battV = 0x237;
	INV_SET_WORD(battI, g_mbInfoRegs[15]);
	INV_SET_WORD(gridPower, g_mbInfoRegs[18]);
	((int16_t *)g_mbInfoRegs)[18] = ((int16_t *)g_mbInfoRegs)[18] / 10;
	g_invStatus.loadPower = (int16_t)g_mbInfoRegs[19];
	g_mbInfoRegs[19] = g_mbInfoRegs[19] / 10;
	INV_SET_WORD(invPower, g_mbInfoRegs[20]);
	((int16_t *)g_mbInfoRegs)[20] = ((int16_t *)g_mbInfoRegs)[20] / 10;
	INV_SET_WORD(pvPower, g_mbInfoRegs[21]);
	((int16_t *)g_mbInfoRegs)[21] = ((int16_t *)g_mbInfoRegs)[21] / 10;
	g_invStatus.wait = g_mbInfoRegs[42];
	g_invStatus.innerTempC = g_mbInfoRegs[56];
	MemCopy16(&g_invStatus, g_mbInfoRegs, 12);
	MemCopy16(&g_invStatus.alerts.w, &g_mbInfoRegs[43], 2);
	g_invStatus.soc = g_mbInfoRegs[16];
	g_invStatus.battTempC = (int16_t)g_mbInfoRegs[17];
	g_invStatus.battCycles = g_mbInfoRegs[44];
	for (i = 0; i < 8; i++) {
		g_pylonBatt[i].soc = 80;
		g_pylonBatt[i].failCount = 6;
	}
	g_mbInfoRegs[62] = 0;
	g_mbInfoRegs[63] = 0;
	g_mbInfoRegs[64] = 0;
	g_mbInfoRegs[65] = 0;
	g_canStarted = 0;
	g_bmsCanFrameCnt = 0;
	g_unk_2007c164 = 0;
	g_lastReadings.x70 = 0;
	g_modbusAddr = 1;
	g_dspChargePowerW = 0;
	g_sysFlags.b2.forcedCharge = 0;
	g_sysFlags.b2.dischargeBlocked = 0;
	g_sysFlags.b1.bmsCommOk = 0;
	MemFill(g_touSchedule, 0, 0x90);
	for (i = 0; i < 4; i++) {
		g_touSchedule[i].w[1] = 1;
		g_touSchedule[i].w[3] = 5;
		g_touSchedule[i].w[5] = 100;
		g_touSchedule[i].w[6] = 2500;
		g_touSchedule[i].w[7] = 0;
		g_touSchedule[i].w[8] = 1;
		g_touSchedule[i].w[9] = 11;
		g_touSchedule[i].w[10] = 31;
		g_touSchedule[i].days[0] = 1;
		g_touSchedule[i].days[1] = 1;
		g_touSchedule[i].days[2] = 1;
		g_touSchedule[i].days[3] = 1;
		g_touSchedule[i].days[4] = 1;
		g_touSchedule[i].days[5] = 1;
		g_touSchedule[i].days[6] = 1;
	}
}

