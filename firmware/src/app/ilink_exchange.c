/* 0x3EDFC - one data exchange with the DSP over the internal link (UART1). Builds the 36-byte
 * request (55 AA 01 len, day, 0x20, settings, battery limits in three rotating sets, CT / meter
 * values, checksum), waits for the 0x8A-byte answer and unpacks it into g_mbInfoRegs (the Modbus
 * input registers) and the status block g_invStatus; keeps a 4-entry ring of the last
 * readings; on the first exchange after start-up loads / rolls over the energy counters.
 * Returns 0 = ok, 1 = link off, busy, timeout or bad frame. */
#include <stdint.h>
#include "me3k_enums.h"

#define u8  uint8_t
#define u16 uint16_t
#define u32 uint32_t

typedef struct os_event OS_EVENT;
extern void OSMutexPend(OS_EVENT *pevent, u16 timeout, u8 *err);
extern u8 OSMutexPost(OS_EVENT *pevent);
extern void OSTimeDly(u16 ticks);
extern void OSSemSet(OS_EVENT *pevent, u16 cnt, u8 *err);
extern void OSSemPend(OS_EVENT *pevent, u32 timeout, u8 *err);
extern OS_EVENT *g_mtxInternalLink, *g_semInternalLinkRx;

extern struct {
	u8 busy : 1; u8 f0_1 : 1; u8 linkOk : 1; u8 f0_3 : 2; u8 linkOn : 1; u8 f0_6 : 2;
	u8 f1_0 : 3; u8 dayStep : 1; u8 f1_4 : 2; u8 f1_6 : 1; u8 f1_7 : 1;
	u8 f2_0 : 5; u8 f2_5 : 1; u8 f2_6 : 1; u8 f2_7 : 1;
	u8 b3;
} g_sysFlags;
extern struct {
	u8 b[5];
	struct { u8 logOn : 1; u8 linkStarted : 1; u8 f2 : 1; u8 serviceHold : 1; u8 f4 : 4; } b5;
} g_stateFlags;   /* 0x100014B0 */
extern struct {
	u16 w0;
	struct { u8 f0 : 2; u8 f2 : 1; u8 f3 : 1; u8 f4 : 4; } b2;
	u8 b3;
	u8 p4[0x14];
	u16 w18, w1a, w1c, w1e, w20, w22, w24, w26, w28;
	u8 p2a[8];
	u16 w32, w34;
	int16_t w36;
	u16 w38;
	u8 p3a[6];
	u16 w40, w42, w44;
	union { u16 w; u8 byte; struct { u8 f0 : 6; u8 f6 : 1; u8 f7 : 1; } b; } w46;
	u8 p48[8];
	u16 w50, w52, w54, w56, w58, w5a, w5c;
	int16_t w5e;
	u16 w60;
} g_invStatus;   /* 0x100014D6 */
extern struct {
	u16 w0, w2, w4, w6, w8, wa, wc, we;
	u8 p10[0x12];
	u16 w22;
	u8 p24[8];
	int16_t w2c;
	u16 w2e, w30, w32;
} g_bms;
extern u16 g_bmsChgLimitActive, g_bmsDischgLimitActive;
extern u8 g_ilinkTx[], g_ilinkRx[];
extern u16 g_mbInfoRegs[];
extern u8 g_clockBcd[7];              /* 0x2007C0A6 clock (BCD) */
#ifndef __CC_ARM
extern void CE_Prot_Clamp(void);
extern void CE_NoteDischargeZero(void);
extern int CE_InEps(void);
extern u8 CE_EpsModeForDsp(u8 mode);
#endif
extern u8 g_ilinkSetIdx;                 /* 0x2007C1ED which of the three value sets goes out next */
extern u16 g_dspChargePowerW, g_dspDischargePowerW, g_dspPowerOffsetW, g_ctpvScale, g_epsChangeoverTime;   /* 0x2007C1E2 0x2007C1E4 0x2007C1E6 */
extern u8 likely_g_logicIfImportPct, likely_g_logicIfExportPct, g_epsMode, g_dspCmdMode, g_logicIfState, g_meterCtrl;   /* 0x2007C06A 0x2007C069 0x2007C1E0 0x2007C067 */
extern int16_t g_ctCalib, g_meterPowerW, g_phasePowerR, g_phasePowerS, g_phasePowerT;   /* 0x2007C158 0x2007C15A 0x2007C15C 0x2007C17A */
extern u8 g_productSN[], g_dspFlagsFA;   /* 0x2007C0FA */
extern u32 g_canIrqCount;
extern struct { u8 b[10]; u8 state, f0b, f0c; } g_pccCfg;
extern u32 g_energyStats[];
typedef struct { int16_t w0, w2, w4, w6, w8, wa, wc, we, w10, w12, w14, w16, w18, w1a; } LinkRec_t;
extern struct { LinkRec_t r[4]; u8 idx; } g_lastReadings;      /* 0x100015F6 last four readings */
extern u8 g_runClock[], likely_g_lastDateStamp[];   /* 0x2007C0B4 */
extern u32 likely_g_pvEnergyTotal, likely_g_pvEnergyTotalBase, g_energyTotalB, g_energyTotalBBase, g_energyTotalC, g_energyTotalCBase;   /* 0x2007C114 0x2007C138 0x2007C11C 0x2007C13C 0x2007C124 0x2007C140 */
extern u32 likely_g_pvEnergyTotalPrev, g_energyTotalBPrev, g_energyTotalCPrev, likely_g_pvEnergyMonthBase, likely_g_pvEnergyYearBase;   /* 0x2007C118 0x2007C120 0x2007C128 0x2007C130 0x2007C134 */
extern u16 likely_g_energyDaily[31];
extern u32 likely_g_energyMonthly[12];

typedef struct { volatile u32 FIODIR; u32 r0[3]; volatile u32 FIOMASK, FIOPIN, FIOSET, FIOCLR; } GPIO_T;
#define GPIO2 ((GPIO_T *)0x2009C040)
#define UART1 ((void *)0x40010000)

extern void Uart1_FlushRx(void);   /* 0x42AB4 */
extern u8 Bcd_DaysInMonth(u8 year, u8 month);
extern u8 BcdToBin(u8 b);
extern u16 ByteSum(const u8 *p, u16 n);
extern int Uart1_Send(void *uart, u8 *buf, u16 n);
extern int Uart1_Read(void *uart, u8 *buf, u8 n);   /* 0x4E8E4 */
extern void MemCopy16(void *dst, const void *src, u16 n);
extern void RunClock_Load(void), RtcChip_Read(void), likely_Energy_LoadHourly(void), likely_PvEnergyTotal_Load(void);   /* 0x40234 */
extern void likely_PvEnergyTotalBase_Load(void), Ee19B_Load(void), EnergyTotalBBase_Load(void), EnergyTotalC_Load(void), EnergyTotalCBase_Load(void);   /* 0x4027C 0x3D764 0x3DDA4 0x3DDEC */
extern void likely_PvEnergyTotalBase_Save(void), EnergyDate_SetToday(void), Energy_ClearToday(void), EnergyTotalBBase_Save(void), EnergyTotalCBase_Save(void);   /* 0x5000C 0x1C594 0x1C5BC 0x4FEEC 0x4FF7C */
extern void likely_PvEnergyTotal_Save(void), Ee19B_Save(void), EnergyTotalC_Save(void), Energy_ClearMonth(void), EeRing_StepBack(void);   /* 0x4FFC4 0x4FF34 0x1C444 */
extern void likely_Energy_ShiftYears(void), Energy_ClearYear(void), maybe_PvEnergyTodaySaved_Load(void), likely_Energy_LoadDaily(void);   /* 0x1C52C 0x402C4 */
extern void likely_Energy_LoadMonthly(void);

#define PUT16(k, v) d[k] = (v) >> 8; d[k + 1] = (v)

/* NOT 1:1 (ILink_Exchange): 5 instructions: in the first 'g_ilinkTx[n++] = 0xAA' of the no-meter branch the index / base temporaries r0 and r1 are swapped (same value stored to the same byte) */
u8 ILink_Exchange(void)
{
	volatile u32 tmo;
	u8 err;
	u8 d[10];
	volatile u32 tmp;
	u8 n;
	u8 len;
	u32 e;
	int day;
	int mon;
	u32 sum;
	u8 tries;
	u16 w22;

	if (!g_sysFlags.linkOn)
		return 1;
	if (g_stateFlags.b5.serviceHold)
		return 1;
	OSMutexPend(g_mtxInternalLink, 0, &err);
	tries = 0;
	while (g_sysFlags.busy) {
		OSMutexPost(g_mtxInternalLink);
		OSTimeDly(5);
		tries++;
		if (tries > 3)
			return 1;
		OSMutexPend(g_mtxInternalLink, 0, &err);
	}
	g_sysFlags.busy = 1;
	OSMutexPost(g_mtxInternalLink);
	tmo = 100;
	Uart1_FlushRx();
	GPIO2->FIOSET |= 1 << 10;
	if (g_invStatus.w46.b.f6) {
#ifndef __CC_ARM
		/* Changed in the Community Edition. The original answers a battery communication fault
		 * (no frame from the BMS for 60 s, 10 s for some types) by sending the configured
		 * Max Charge (A) / Max Discharge (A) to the DSPs in place of the battery's own limits:
		 * a battery that had asked for 10 A or 0 A is offered 65 A the moment it falls silent.
		 * A battery with a BMS that does not answer is now given 0 A until it answers again.
		 * Type 6 (no BMS protocol) keeps the original behaviour. */
		if (g_bms.w0 != BATTYPE_DEFAULT && !CE_InEps()) {   /* not in EPS operation, see CE_InEps */
			g_bmsChgLimitActive = 0;
			g_bmsDischgLimitActive = 0;
			CE_NoteDischargeZero();   /* and no EPS in that state, see CE_EpsModeForDsp */
		} else {
			g_bmsChgLimitActive = g_bms.w8;
			g_bmsDischgLimitActive = g_bms.we;
		}
#else
		g_bmsChgLimitActive = g_bms.w8;
		g_bmsDischgLimitActive = g_bms.we;
#endif
	}
#ifndef __CC_ARM
	CE_Prot_Clamp();   /* Community Edition: cell voltage protections (gcc/port/ce_menu.c) */
#endif
	len = 30;
	g_ilinkTx[0] = 0x55;
	g_ilinkTx[1] = 0xAA;
	g_ilinkTx[2] = 1;
	g_ilinkTx[3] = len;
	if (g_sysFlags.dayStep) {
		if (Bcd_DaysInMonth(g_clockBcd[6], g_clockBcd[5]) > g_clockBcd[4])
			g_ilinkTx[4] = BcdToBin(g_clockBcd[4]) + 1;
		else
			g_ilinkTx[4] = 1;
		g_sysFlags.dayStep = 0;
	} else {
		g_ilinkTx[4] = BcdToBin(g_clockBcd[4]);
	}
	if (g_ilinkSetIdx > 2)
		g_ilinkSetIdx = 0;
	switch (g_ilinkSetIdx) {
	case 0:
		PUT16(0, g_bmsChgLimitActive);
		PUT16(2, g_bmsDischgLimitActive);
		PUT16(4, g_dspChargePowerW);
		PUT16(6, g_dspDischargePowerW);
		d[8] = (unsigned)g_dspPowerOffsetW >> 8;
		d[9] = g_dspPowerOffsetW;
		break;
	case 1:
		PUT16(0, g_ctpvScale);
		PUT16(2, g_bmsDischgLimitActive);
		PUT16(4, g_epsChangeoverTime);
		d[6] = (unsigned)g_bms.w32 >> 8;
		d[7] = g_bms.w32;
		PUT16(8, g_bms.w6);
		break;
	case 2:
		PUT16(0, g_invStatus.w58);
		PUT16(2, g_bmsDischgLimitActive);
		PUT16(4, g_dspChargePowerW);
		PUT16(6, g_dspDischargePowerW);
		PUT16(8, g_bms.wc);
		break;
	default:
		break;
	}
	g_ilinkTx[5] = 0x20;
	n = 6;
	g_ilinkTx[n++] = 100;
	g_ilinkTx[n++] = likely_g_logicIfImportPct;
	g_ilinkTx[n++] = likely_g_logicIfExportPct;
	g_ilinkTx[n++] = g_bms.w2e >> 8;
	g_ilinkTx[n++] = g_bms.w2e;
	g_ilinkTx[n++] = g_bms.w2c >> 8;
	g_ilinkTx[n++] = g_bms.w2c;
#ifndef __CC_ARM
	g_ilinkTx[n++] = CE_EpsModeForDsp(g_epsMode);   /* Community Edition: no EPS while it holds the discharge current at 0 A */
#else
	g_ilinkTx[n++] = g_epsMode;
#endif
	g_ilinkTx[n++] = g_sysFlags.f2_5 + (g_sysFlags.f2_6 << 1) + (g_dspCmdMode << 2);
	g_ilinkTx[n++] = g_invStatus.w46.byte;
	g_ilinkTx[n++] = g_sysFlags.f1_6;
	g_ilinkTx[n++] = g_logicIfState;
	g_ilinkTx[n++] = g_ilinkSetIdx;
	g_ilinkSetIdx++;
	g_ilinkTx[n++] = d[0];
	g_ilinkTx[n++] = d[1];
	g_ilinkTx[n++] = d[2];
	g_ilinkTx[n++] = d[3];
	g_ilinkTx[n++] = d[4];
	g_ilinkTx[n++] = d[5];
	g_ilinkTx[n++] = d[6];
	g_ilinkTx[n++] = d[7];
	g_ilinkTx[n++] = d[8];
	g_ilinkTx[n++] = d[9];
	g_ilinkTx[n++] = g_ctCalib >> 8;
	g_ilinkTx[n++] = g_ctCalib;
	if (g_meterCtrl == SETTING_ON) {
		g_ilinkTx[n++] = g_meterPowerW >> 8;
		g_ilinkTx[n++] = g_meterPowerW;
	} else {
		g_ilinkTx[n++] = 0xAA;
		g_ilinkTx[n++] = 0xAA;
	}
	g_ilinkTx[n++] = (g_invStatus.w46.w & 0x800) >> 8;
	sum = ByteSum(g_ilinkTx + 2, len + 2);
	g_ilinkTx[4 + len] = sum;
	g_ilinkTx[5 + len] = sum >> 8;
	len = len + 6;
	OSSemSet(g_semInternalLinkRx, 0, &err);
	Uart1_Send(UART1, g_ilinkTx, len);
	for (len = 0; len < 0x8A; len++) {
		OSSemPend(g_semInternalLinkRx, tmo, &err);
		if (err == OS_TIMEOUT) {
			g_sysFlags.linkOk = 0;
			g_sysFlags.busy = 0;
			return 1;
		}
	}
	g_sysFlags.linkOk = 1;
	Uart1_Read(UART1, g_ilinkRx, 0x8A);
	if (g_ilinkRx[0] != 1 || g_ilinkRx[2] != 0x20) {
		g_sysFlags.busy = 0;
		return 1;
	}
	if (g_ilinkRx[1] != 0x86) {
		Uart1_FlushRx();
		g_sysFlags.busy = 0;
		return 1;
	}
	len = g_ilinkRx[1];
	sum = g_ilinkRx[len + 2] | (g_ilinkRx[len + 3] << 8);
	if (ByteSum(g_ilinkRx, len + 2) != sum) {
		Uart1_FlushRx();
		g_sysFlags.busy = 0;
		return 1;
	}
	n = 3;
	g_mbInfoRegs[0] = (g_ilinkRx[n] << 8) | g_ilinkRx[n + 1];
	n += 2;
	g_mbInfoRegs[1] = (g_ilinkRx[n] << 8) | g_ilinkRx[n + 1];
	n += 2;
	g_mbInfoRegs[2] = (g_ilinkRx[n] << 8) | g_ilinkRx[n + 1];
	n += 2;
	g_mbInfoRegs[3] = (g_ilinkRx[n] << 8) | g_ilinkRx[n + 1];
	n += 2;
	g_mbInfoRegs[4] = (g_ilinkRx[n] << 8) | g_ilinkRx[n + 1];
	n += 2;
	g_mbInfoRegs[5] = (g_ilinkRx[n] << 8) | g_ilinkRx[n + 1];
	n += 2;
	g_mbInfoRegs[6] = (g_ilinkRx[n] << 8) | g_ilinkRx[n + 1];
	n += 2;
	g_invStatus.w1e = g_mbInfoRegs[6];
	((int16_t *)g_mbInfoRegs)[7] = (int16_t)((g_ilinkRx[n] << 8) | g_ilinkRx[n + 1]);
	n += 2;
	g_invStatus.w20 = g_mbInfoRegs[7];
	g_mbInfoRegs[8] = (g_ilinkRx[n] << 8) | g_ilinkRx[n + 1];
	n += 2;
	g_invStatus.w22 = g_mbInfoRegs[8];
	((int16_t *)g_mbInfoRegs)[9] = (int16_t)((g_ilinkRx[n] << 8) | g_ilinkRx[n + 1]);
	n += 2;
	g_invStatus.w24 = g_mbInfoRegs[9];
	g_mbInfoRegs[10] = (g_ilinkRx[n] << 8) | g_ilinkRx[n + 1];
	n += 2;
	g_invStatus.w26 = g_mbInfoRegs[10];
	((int16_t *)g_mbInfoRegs)[11] = (int16_t)((g_ilinkRx[n] << 8) | g_ilinkRx[n + 1]);
	n += 2;
	g_invStatus.w28 = g_mbInfoRegs[11];
	g_mbInfoRegs[12] = (g_ilinkRx[n] << 8) | g_ilinkRx[n + 1];
	n += 2;
	g_invStatus.w1c = g_mbInfoRegs[12];
	((int16_t *)g_mbInfoRegs)[13] = (int16_t)((g_ilinkRx[n] << 8) | g_ilinkRx[n + 1]);
	n += 2;
	g_mbInfoRegs[14] = (g_ilinkRx[n] << 8) | g_ilinkRx[n + 1];
	n += 2;
	g_invStatus.w56 = g_mbInfoRegs[14];
	g_mbInfoRegs[14] = g_mbInfoRegs[14] * 10;
	((int16_t *)g_mbInfoRegs)[15] = (int16_t)((g_ilinkRx[n] << 8) | g_ilinkRx[n + 1]);
	n += 2;
	g_invStatus.w50 = g_mbInfoRegs[15];
	g_mbInfoRegs[16] = (g_ilinkRx[n] << 8) | g_ilinkRx[n + 1];
	n += 2;
	w22 = (g_ilinkRx[n] << 8) | g_ilinkRx[n + 1];
	n += 2;
	((int16_t *)g_mbInfoRegs)[18] = (int16_t)((g_ilinkRx[n] << 8) | g_ilinkRx[n + 1]);
	n += 2;
	g_invStatus.w18 = g_mbInfoRegs[18];
	g_mbInfoRegs[19] = (g_ilinkRx[n] << 8) | g_ilinkRx[n + 1];
	n += 2;
	g_invStatus.w5e = (int16_t)g_mbInfoRegs[19];
	((int16_t *)g_mbInfoRegs)[20] = (int16_t)((g_ilinkRx[n] << 8) | g_ilinkRx[n + 1]);
	n += 2;
	g_invStatus.w5c = g_mbInfoRegs[20];
	((int16_t *)g_mbInfoRegs)[21] = (int16_t)((g_ilinkRx[n] << 8) | g_ilinkRx[n + 1]);
	n += 2;
	if (((int16_t *)g_mbInfoRegs)[21] < 0)
		((int16_t *)g_mbInfoRegs)[21] = -g_mbInfoRegs[21];
	g_invStatus.w5a = g_mbInfoRegs[21];
	g_mbInfoRegs[22] = (g_ilinkRx[n] << 8) | g_ilinkRx[n + 1];
	n += 2;
	g_mbInfoRegs[23] = (g_ilinkRx[n] << 8) | g_ilinkRx[n + 1];
	n += 2;
	if (g_productSN[3] == 'F') {
		((int16_t *)g_mbInfoRegs)[15] = g_invStatus.w56 % 2 + g_mbInfoRegs[15] * 2;
	} else {
		((int16_t *)g_mbInfoRegs)[13] = ((int16_t *)g_mbInfoRegs)[13] / 10;
		((int16_t *)g_mbInfoRegs)[18] = ((int16_t *)g_mbInfoRegs)[18] / 10;
		g_mbInfoRegs[19] = g_mbInfoRegs[19] / 10;
		((int16_t *)g_mbInfoRegs)[20] = ((int16_t *)g_mbInfoRegs)[20] / 10;
		((int16_t *)g_mbInfoRegs)[21] = ((int16_t *)g_mbInfoRegs)[21] / 10;
		g_mbInfoRegs[23] = g_mbInfoRegs[23] / 10;
	}
	g_dspFlagsFA = g_ilinkRx[n];
	n += 2;
	g_mbInfoRegs[86] = (g_ilinkRx[n] << 8) | g_ilinkRx[n + 1];
	n += 2;
	g_phasePowerR = (int16_t)((g_ilinkRx[n] << 8) | g_ilinkRx[n + 1]);
	n += 2;
	g_phasePowerS = (int16_t)((g_ilinkRx[n] << 8) | g_ilinkRx[n + 1]);
	n += 2;
	g_canIrqCount = 0;
	g_phasePowerT = (int16_t)((g_ilinkRx[n] << 8) | g_ilinkRx[n + 1]);
	n += 2;
	n += 2;
	g_mbInfoRegs[42] = (g_ilinkRx[n] << 8) | g_ilinkRx[n + 1];
	n += 2;
	g_invStatus.w40 = g_mbInfoRegs[42];
	g_mbInfoRegs[43] = (g_ilinkRx[n] << 8) | g_ilinkRx[n + 1];
	n += 2;
	g_mbInfoRegs[44] = (g_ilinkRx[n] << 8) | g_ilinkRx[n + 1];
	n += 2;
	g_mbInfoRegs[45] = (g_ilinkRx[n] << 8) | g_ilinkRx[n + 1];
	n += 2;
	g_mbInfoRegs[46] = (g_ilinkRx[n] << 8) | g_ilinkRx[n + 1];
	n += 2;
	g_mbInfoRegs[47] = (g_ilinkRx[n] << 8) | g_ilinkRx[n + 1];
	n += 2;
	g_mbInfoRegs[48] = (g_ilinkRx[n] << 8) | g_ilinkRx[n + 1];
	n += 2;
	g_mbInfoRegs[49] = (g_ilinkRx[n] << 8) | g_ilinkRx[n + 1];
	n += 2;
	g_mbInfoRegs[50] = (g_ilinkRx[n] << 8) | g_ilinkRx[n + 1];
	n += 2;
	g_mbInfoRegs[51] = (g_ilinkRx[n] << 8) | g_ilinkRx[n + 1];
	n += 2;
	g_mbInfoRegs[52] = (g_ilinkRx[n] << 8) | g_ilinkRx[n + 1];
	n += 2;
	g_mbInfoRegs[53] = (g_ilinkRx[n] << 8) | g_ilinkRx[n + 1];
	n += 2;
	((int16_t *)g_mbInfoRegs)[54] = (int16_t)((g_ilinkRx[n] << 8) | g_ilinkRx[n + 1]);
	n += 2;
	if (g_productSN[3] == 'F')
		((int16_t *)g_mbInfoRegs)[54] = g_mbInfoRegs[54] * 10;
	((int16_t *)g_mbInfoRegs)[55] = (int16_t)((g_ilinkRx[n] << 8) | g_ilinkRx[n + 1]);
	n += 2;
	((int16_t *)g_mbInfoRegs)[56] = (int16_t)((g_ilinkRx[n] << 8) | g_ilinkRx[n + 1]);
	n += 2;
	g_invStatus.w38 = g_mbInfoRegs[56];
	((int16_t *)g_mbInfoRegs)[57] = (int16_t)((g_ilinkRx[n] << 8) | g_ilinkRx[n + 1]);
	n += 2;
	g_mbInfoRegs[58] = (g_ilinkRx[n] << 8) | g_ilinkRx[n + 1];
	n += 2;
	((int16_t *)g_mbInfoRegs)[59] = (int16_t)((g_ilinkRx[n] << 8) | g_ilinkRx[n + 1]);
	n += 2;
	((int16_t *)g_mbInfoRegs)[60] = (int16_t)((g_ilinkRx[n] << 8) | g_ilinkRx[n + 1]);
	n += 2;
	*(u32 *)&g_mbInfoRegs[70] = g_ilinkRx[n] << 24 | g_ilinkRx[n + 1] << 16 | g_ilinkRx[n + 2] << 8 | g_ilinkRx[n + 3];
	n += 4;
	*(u32 *)&g_mbInfoRegs[72] = g_ilinkRx[n] << 24 | g_ilinkRx[n + 1] << 16 | g_ilinkRx[n + 2] << 8 | g_ilinkRx[n + 3];
	n += 4;
	*(u32 *)&g_mbInfoRegs[74] = g_ilinkRx[n] << 24 | g_ilinkRx[n + 1] << 16 | g_ilinkRx[n + 2] << 8 | g_ilinkRx[n + 3];
	n += 4;
	*(u32 *)&g_mbInfoRegs[76] = g_ilinkRx[n] << 24 | g_ilinkRx[n + 1] << 16 | g_ilinkRx[n + 2] << 8 | g_ilinkRx[n + 3];
	n += 4;
	*(u32 *)&g_mbInfoRegs[78] = g_ilinkRx[n] << 24 | g_ilinkRx[n + 1] << 16 | g_ilinkRx[n + 2] << 8 | g_ilinkRx[n + 3];
	n += 4;
	*(u32 *)&g_mbInfoRegs[80] = g_ilinkRx[n] << 24 | g_ilinkRx[n + 1] << 16 | g_ilinkRx[n + 2] << 8 | g_ilinkRx[n + 3];
	n += 4;
	*(u32 *)&g_mbInfoRegs[82] = g_ilinkRx[n] << 24 | g_ilinkRx[n + 1] << 16 | g_ilinkRx[n + 2] << 8 | g_ilinkRx[n + 3];
	n += 4;
	*(u32 *)&g_mbInfoRegs[84] = g_ilinkRx[n] << 24 | g_ilinkRx[n + 1] << 16 | g_ilinkRx[n + 2] << 8 | g_ilinkRx[n + 3];
	n += 4;
	g_pccCfg.state = g_ilinkRx[n];
	n++;
	g_pccCfg.f0b = g_ilinkRx[n];
	n++;
	g_pccCfg.f0c = g_ilinkRx[n];
	n++;
	MemCopy16(&g_invStatus, g_mbInfoRegs, 12);
	MemCopy16((u8 *)&g_invStatus + 0x42, (u8 *)g_mbInfoRegs + 0x56, 2);
	MemCopy16(g_energyStats, (u8 *)g_mbInfoRegs + 0x8C, 32);
	if (g_bms.w0 != BATTYPE_AMASS && g_bms.w0 != BATTYPE_PYLON && g_bms.w0 != BATTYPE_ALPHA && g_bms.w0 != BATTYPE_LG && g_bms.w0 != BATTYPE_GENERAL && g_bms.w0 != BATTYPE_DOWELL) {
		g_invStatus.w58 = g_mbInfoRegs[16];
		g_mbInfoRegs[17] = w22;
		g_invStatus.w36 = (int16_t)g_mbInfoRegs[17];
	} else {
		g_mbInfoRegs[17] = g_invStatus.w36;
	}
	if (g_bms.w0 == BATTYPE_AMASS) {
		g_mbInfoRegs[44] = g_bms.w22;
		g_invStatus.w60 = g_mbInfoRegs[44];
	} else if (g_bms.w22 == 0) {
		g_invStatus.w60 = g_mbInfoRegs[44];
	}
	if ((g_invStatus.b2.f2 || g_invStatus.b2.f3) && g_invStatus.w1e < 500)
		g_invStatus.w1c = 0;
	g_lastReadings.r[g_lastReadings.idx].w0 = (int16_t)g_invStatus.w1e;
	g_lastReadings.r[g_lastReadings.idx].w2 = (int16_t)g_invStatus.w1c;
	g_lastReadings.r[g_lastReadings.idx].w4 = ((int16_t *)g_mbInfoRegs)[7];
	g_lastReadings.r[g_lastReadings.idx].w6 = (int16_t)g_mbInfoRegs[45];
	g_lastReadings.r[g_lastReadings.idx].w8 = (int16_t)g_mbInfoRegs[46];
	g_lastReadings.r[g_lastReadings.idx].wa = (int16_t)g_mbInfoRegs[47];
	g_lastReadings.r[g_lastReadings.idx].wc = (int16_t)g_mbInfoRegs[14];
	g_lastReadings.r[g_lastReadings.idx].we = ((int16_t *)g_mbInfoRegs)[15];
	g_lastReadings.r[g_lastReadings.idx].w10 = ((int16_t *)g_mbInfoRegs)[56];
	g_lastReadings.r[g_lastReadings.idx].w12 = (int16_t)g_mbInfoRegs[17];
	g_lastReadings.r[g_lastReadings.idx].w14 = (int16_t)g_mbInfoRegs[16];
	g_lastReadings.r[g_lastReadings.idx].w16 = ((int16_t *)g_mbInfoRegs)[59];
	g_lastReadings.r[g_lastReadings.idx].w18 = (int16_t)g_bmsChgLimitActive;
	g_lastReadings.r[g_lastReadings.idx].w1a = (int16_t)g_bmsDischgLimitActive;
	do {
		if (g_lastReadings.idx < 3)
			g_lastReadings.idx++;
		else
			g_lastReadings.idx = 0;
	} while (0);
	g_stateFlags.b5.logOn = 1;
	if (!g_stateFlags.b5.linkStarted) {
		g_stateFlags.b5.linkStarted = 1;
		RunClock_Load();
		RtcChip_Read();
		if (g_runClock[0] == g_clockBcd[5] && g_runClock[1] == g_clockBcd[4]) {
			g_runClock[4] = 0;
			likely_Energy_LoadHourly();
			likely_PvEnergyTotal_Load();
			likely_PvEnergyTotalBase_Load();
			Ee19B_Load();
			EnergyTotalBBase_Load();
			EnergyTotalC_Load();
			EnergyTotalCBase_Load();
		} else {
			likely_PvEnergyTotal_Load();
			if (g_invStatus.w32 > 100) {
				likely_PvEnergyTotalBase_Load();
			} else {
				likely_g_pvEnergyTotalBase = likely_g_pvEnergyTotal;
				likely_PvEnergyTotalBase_Save();
				EnergyDate_SetToday();
				tmp = g_invStatus.w32;
				Energy_ClearToday();
				g_invStatus.w32 = tmp;
			}
			Ee19B_Load();
			if (g_invStatus.w52 > 100) {
				EnergyTotalBBase_Load();
			} else {
				g_energyTotalBBase = g_energyTotalB;
				EnergyTotalBBase_Save();
			}
			EnergyTotalC_Load();
			if (g_invStatus.w54 > 100) {
				EnergyTotalCBase_Load();
			} else {
				g_energyTotalCBase = g_energyTotalC;
				EnergyTotalCBase_Save();
			}
			g_stateFlags.b5.f2 = 1;
		}
		likely_g_pvEnergyTotalPrev = likely_g_pvEnergyTotal;
		e = g_invStatus.w32 + likely_g_pvEnergyTotalBase;
		if (likely_g_pvEnergyTotalPrev > 50) {
			if (likely_g_pvEnergyTotalPrev - 50 > e) {
				e = likely_g_pvEnergyTotalPrev;
				likely_g_pvEnergyTotalBase = likely_g_pvEnergyTotalPrev - g_invStatus.w32;
				likely_PvEnergyTotalBase_Save();
			}
			likely_g_pvEnergyTotalPrev = 50;
		}
		likely_g_pvEnergyTotal = e;
		likely_PvEnergyTotal_Save();
		g_energyTotalBPrev = g_energyTotalB;
		e = g_invStatus.w52 + g_energyTotalBBase;
		if (g_energyTotalBPrev > 50) {
			if (g_energyTotalBPrev - 50 > e) {
				e = g_energyTotalBPrev;
				g_energyTotalBBase = g_energyTotalBPrev - g_invStatus.w52;
				EnergyTotalBBase_Save();
			}
			g_energyTotalBPrev = 50;
		}
		g_energyTotalB = e;
		Ee19B_Save();
		g_energyTotalCPrev = g_energyTotalC;
		e = g_invStatus.w54 + g_energyTotalCBase;
		if (g_energyTotalCPrev > 50) {
			if (g_energyTotalCPrev - 50 > e) {
				e = g_energyTotalCPrev;
				g_energyTotalCBase = g_energyTotalCPrev - g_invStatus.w54;
				EnergyTotalCBase_Save();
			}
			g_energyTotalCPrev = 50;
		}
		g_energyTotalC = e;
		EnergyTotalC_Save();
		if (likely_g_lastDateStamp[5] != g_clockBcd[5])
			Energy_ClearMonth();
		if (likely_g_lastDateStamp[6] != g_clockBcd[6]) {
			EeRing_StepBack();
			likely_Energy_ShiftYears();
			Energy_ClearYear();
		}
		maybe_PvEnergyTodaySaved_Load();
		likely_Energy_LoadDaily();
		likely_Energy_LoadMonthly();
		likely_g_pvEnergyMonthBase = 0;
		day = BcdToBin(g_clockBcd[4]);
		if (day > 0 && day <= 31) {
			for (n = 0; day - 1 > n; n++)
				likely_g_pvEnergyMonthBase += likely_g_energyDaily[n];
		}
		likely_g_pvEnergyYearBase = likely_g_pvEnergyMonthBase;
		mon = BcdToBin(g_clockBcd[5]);
		if (mon > 0 && mon <= 12) {
			for (n = 0; mon - 1 > n; n++)
				likely_g_pvEnergyYearBase += likely_g_energyMonthly[n];
		}
	}
	g_sysFlags.busy = 0;
	return 0;
}
