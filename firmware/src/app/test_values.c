/* 0x58C04 - factory / demo values: clear the energy statistics, load the Modbus info registers
 * from k_mbTestRegs and derive the status values from them, reset the Pylontech module table,
 * CAN state, Modbus address (1) and the time-of-use schedule (4 default slots) */
#include <stdint.h>

#define u8  uint8_t
#define u16 uint16_t

extern u16 g_energyStats[5][20];
extern u16 maybe_g_energyPending[20];   /* 0x100052CC */
extern const u16 k_mbTestRegs[88];
extern u16 g_mbInfoRegs[88];
extern u16 g_invStatus[49];   /* 0x100014D6 */
extern struct { u8 b[0x0A]; u16 soc; u8 c[4]; u8 failCount; u8 d; } g_pylonBatt[8];
extern u8 g_canStarted, g_bmsCanFrameCnt, g_unk_2007c164, g_modbusAddr;   /* 0x2007C162 */
extern struct { u8 b[0x70]; u8 x70; } g_lastReadings;   /* 0x100015F6 */
extern u16 g_dspChargePowerW;   /* 0x2007C1E2 */
extern struct { u8 b0; struct { u8 f0 : 6; u8 b6 : 1; u8 f7 : 1; } b1; struct { u8 f0 : 5; u8 b5 : 1; u8 b6 : 1; u8 f7 : 1; } b2; } g_sysFlags;
extern struct { u16 w[11]; u16 days[7]; } g_touSchedule[4];   /* +0x16: days[7] (all 1 by default) */
extern void MemCopy16(void *dst, const void *src, u16 n);
extern void MemFill(void *p, u8 v, unsigned n);

/* NO BIN MATCH, SAME EFFECT (maybe_TestValues_Load): same size; r0/r1 swapped in the four g_mbInfoRegs[62..65] = 0 stores */
void maybe_TestValues_Load(void)
{
	u16 i;
	u16 k;

#ifdef __CC_ARM
	for (k = 0; k < 5; k++)
		for (i = 0; i < sizeof(g_energyStats) / 2; i++)
			g_energyStats[k][i] = 0;
#else
	{
		/* the original clears 360 bytes from g_energyStats on: each row k gets sizeof(whole array)
		 * / 2 halfwords, past the end of the array into the next globals (maybe_g_energyPending ...).
		 * Same stores, through a pointer the compiler cannot bound (indexing past an array is UB) */
		u16 *p = &g_energyStats[0][0];
		__asm__ ("" : "+r" (p));
		for (k = 0; k < 5; k++)
			for (i = 0; i < sizeof(g_energyStats) / 2; i++)
				p[k * 20 + i] = 0;
	}
#endif
	for (i = 0; i < sizeof(maybe_g_energyPending) / 2; i++)
		maybe_g_energyPending[i] = 0;
	for (i = 0; i < sizeof(g_mbInfoRegs) / 2; i++)
		g_mbInfoRegs[i] = k_mbTestRegs[i];
	g_invStatus[15] = g_mbInfoRegs[6];
	g_invStatus[16] = g_mbInfoRegs[7];
	g_invStatus[17] = g_mbInfoRegs[8];
	g_invStatus[18] = g_mbInfoRegs[9];
	g_invStatus[19] = g_mbInfoRegs[10];
	g_invStatus[20] = g_mbInfoRegs[11];
	g_invStatus[14] = g_mbInfoRegs[12];
	g_invStatus[43] = 0x237;
	g_invStatus[40] = g_mbInfoRegs[15];
	g_invStatus[12] = g_mbInfoRegs[18];
	((int16_t *)g_mbInfoRegs)[18] = ((int16_t *)g_mbInfoRegs)[18] / 10;
	((int16_t *)g_invStatus)[47] = (int16_t)g_mbInfoRegs[19];
	g_mbInfoRegs[19] = g_mbInfoRegs[19] / 10;
	g_invStatus[46] = g_mbInfoRegs[20];
	((int16_t *)g_mbInfoRegs)[20] = ((int16_t *)g_mbInfoRegs)[20] / 10;
	g_invStatus[45] = g_mbInfoRegs[21];
	((int16_t *)g_mbInfoRegs)[21] = ((int16_t *)g_mbInfoRegs)[21] / 10;
	g_invStatus[32] = g_mbInfoRegs[42];
	g_invStatus[28] = g_mbInfoRegs[56];
	MemCopy16(g_invStatus, g_mbInfoRegs, 12);
	MemCopy16(&g_invStatus[33], &g_mbInfoRegs[43], 2);
	g_invStatus[44] = g_mbInfoRegs[16];
	((int16_t *)g_invStatus)[27] = (int16_t)g_mbInfoRegs[17];
	g_invStatus[48] = g_mbInfoRegs[44];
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
	g_sysFlags.b2.b5 = 0;
	g_sysFlags.b2.b6 = 0;
	g_sysFlags.b1.b6 = 0;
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

