/* 0x3EDFC - one data exchange with the DSP over the internal link (UART1). Builds the 36-byte
 * request (55 AA 01 len, day, 0x20, settings, battery limits in three rotating sets, CT / meter
 * values, checksum), waits for the 0x8A-byte answer and unpacks it into g_mbInfoRegs (the Modbus
 * input registers) and the status block g_invStatus; keeps a 4-entry ring of the last
 * readings; on the first exchange after start-up loads / rolls over the energy counters.
 * Returns 0 = ok, 1 = link off, busy, timeout or bad frame. */
#include <stdint.h>
#include "me3k_enums.h"
#include "me3k/ce.h"
#include "me3k/clock.h"
#include "me3k/dsplink.h"
#include "me3k/eeprom.h"
#include "me3k/energy.h"
#include "me3k/settings.h"
#include "me3k/util.h"
#include "me3k/battery.h"
#include "me3k/events.h"
#include "me3k/modbus.h"
#include "me3k/ui.h"
#include "me3k/state_flags.h"
#include "me3k/sys_flags.h"
#include "me3k/inv_status.h"
#include "me3k/bms.h"
#include "me3k/os.h"
#include "me3k/as_built.h"
#include "me3k/hw.h"
#include "LPC17xx.h"
ME3K_AS_BUILT(void, OSSemPend_tmo32, OSSemPend, (OS_EVENT *pevent, uint32_t timeout, uint8_t *err));   /* defined
 * with a uint16_t timeout; this file passes its uint32_t tmo whole; see me3k/as_built.h */


#define PUT16(k, v) d[k] = (v) >> 8; d[k + 1] = (v)

/* NOT 1:1 (ILink_Exchange): 5 instructions: in the first 'g_ilinkTx[n++] = 0xAA' of the no-meter branch the index / base temporaries r0 and r1 are swapped (same value stored to the same byte) */
uint8_t ILink_Exchange(void)
{
	volatile uint32_t tmo;
	uint8_t err;
	uint8_t d[10];
	volatile uint32_t tmp;
	uint8_t n;
	uint8_t len;
	uint16_t chgLim, disLim;   /* CE_MODIFIED: see CE_Prot_Latch */
	uint8_t set;               /* CE_MODIFIED: the set of this frame, see CE_Prot_Latch */
	uint32_t e;
	int day;
	int mon;
	uint8_t stampMon, stampYear;   /* CE_MODIFIED: the date stamp as it was at the start, see below */
	uint32_t sum;
	uint8_t tries;
	uint16_t w22;

	if (!g_sysFlags.b0.dspReady)
		return 1;
	if (g_stateFlags.b5.serviceHold)
		return 1;
	OSMutexPend(g_mtxInternalLink, 0, &err);
	tries = 0;
	while (g_sysFlags.b0.busy) {
		OSMutexPost(g_mtxInternalLink);
		OSTimeDly(5);
		tries++;
		if (tries > 3)
			return 1;
		OSMutexPend(g_mtxInternalLink, 0, &err);
	}
	SYSF_B0_SET(SYSF_B0_BUSY, 1);   /* CE_MODIFIED: locked */
	OSMutexPost(g_mtxInternalLink);
	tmo = 100;
	Uart1_FlushRx();
	LPC_GPIO2->FIOSET = P2_DSP_SELECT;   /* CE_MODIFIED: plain store, was |= (see Uart3_Send) */
	if (g_invStatus.armFaults.bmsCommFault) {
		/* CE_MODIFIED. The original answers a battery communication fault
		 * (no frame from the BMS for 60 s, 10 s for some types) by sending the configured
		 * Max Charge (A) / Max Discharge (A) to the DSPs in place of the battery's own limits:
		 * a battery that had asked for 10 A or 0 A is offered 65 A the moment it falls silent.
		 * A battery with a BMS that does not answer is now given 0 A until it answers again.
		 * Type 6 (no BMS protocol) keeps the original behaviour. */
		if (g_bms.type != BATTYPE_DEFAULT && !CE_InEps()) {   /* not in EPS operation, see CE_InEps */
			g_bmsChgLimitActive = 0;
			g_bmsDischgLimitActive = 0;
			CE_NoteDischargeZero();   /* and no EPS in that state, see CE_EpsModeForDsp */
		} else {
			g_bmsChgLimitActive = g_bms.maxChargeA;
			g_bmsDischgLimitActive = g_bms.maxDischargeA;
		}
	}
	CE_Prot_Clamp();   /* CE_MODIFIED: cell voltage protections (gcc/port/ce_menu.c) */
	/* CE_MODIFIED: the limits and the set index read once, with interrupts out (CE_Prot_Latch);
	 * the original read the globals below, which the CAN interrupt may change meanwhile, and stepped
	 * g_ilinkSetIdx at the end of the frame */
	set = CE_Prot_Latch(&chgLim, &disLim);
	len = 30;
	g_ilinkTx[0] = DSPLINK_HEAD_0;
	g_ilinkTx[1] = DSPLINK_HEAD_1;
	g_ilinkTx[2] = DSPLINK_ADDRESS;
	g_ilinkTx[3] = len;
	if (g_sysFlags.b1.dspNewDay) {
		if (Bcd_DaysInMonth(g_clockBcd.year, g_clockBcd.month) > g_clockBcd.day)
			g_ilinkTx[4] = BcdToBin(g_clockBcd.day) + 1;
		else
			g_ilinkTx[4] = 1;
		SYSF_B1_SET(SYSF_B1_DSP_NEW_DAY, 0);   /* CE_MODIFIED: locked */
	} else {
		g_ilinkTx[4] = BcdToBin(g_clockBcd.day);
	}
	switch (set) {   /* CE_MODIFIED: set, chgLim, disLim (original: g_ilinkSetIdx, reset above 2, g_bmsChgLimitActive, g_bmsDischgLimitActive) */
	case 0:
		PUT16(0, chgLim);
		PUT16(2, disLim);
		PUT16(4, g_dspChargePowerW);
		PUT16(6, g_dspDischargePowerW);
		d[8] = *(const uint16_t *)&g_dspPowerOffsetW >> 8;
		d[9] = *(const uint16_t *)&g_dspPowerOffsetW;   /* the word as it is sent */
		break;
	case 1:
		PUT16(0, g_ctpvScale);
		PUT16(2, disLim);
		PUT16(4, g_epsChangeoverTime);
		d[6] = g_bms.h[0x32 / 2] >> 8;   /* tempC, as the word it is sent */
		d[7] = g_bms.h[0x32 / 2];
		PUT16(8, g_bms.maxChargeV);
		break;
	case 2:
		PUT16(0, CE_SocForDsp(g_invStatus.soc));   /* CE_MODIFIED: 0 while a low cell must end EPS operation (original: g_invStatus.soc) */
		PUT16(2, disLim);
		PUT16(4, g_dspChargePowerW);
		PUT16(6, g_dspDischargePowerW);
		PUT16(8, g_bms.minDischargeV);
		break;
	default:
		break;
	}
	g_ilinkTx[5] = DSPLINK_EXCHANGE;
	n = 6;
	g_ilinkTx[n++] = 100;
	g_ilinkTx[n++] = g_logicIfImportPct;
	g_ilinkTx[n++] = g_logicIfExportPct;
	g_ilinkTx[n++] = g_bms.voltage >> 8;
	g_ilinkTx[n++] = g_bms.voltage;
	g_ilinkTx[n++] = g_bms.current >> 8;
	g_ilinkTx[n++] = g_bms.current;
	g_ilinkTx[n++] = CE_EpsModeForDsp(g_epsMode);   /* CE_MODIFIED: no EPS while it holds the discharge current at 0 A (original: g_epsMode) */
	g_ilinkTx[n++] = g_sysFlags.b2.forcedCharge + (g_sysFlags.b2.dischargeBlocked << 1) + (g_dspCmdMode << 2);
	g_ilinkTx[n++] = g_invStatus.armFaults.byte;
	g_ilinkTx[n++] = g_sysFlags.b1.bmsCommOk;
	g_ilinkTx[n++] = g_logicIfState;
	g_ilinkTx[n++] = set;   /* CE_MODIFIED: set (original: g_ilinkSetIdx++; CE_Prot_Latch steps it) */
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
	g_ilinkTx[n++] = (g_invStatus.armFaults.w & ARMFAULT_METER_LOST) >> 8;
	sum = ByteSum(g_ilinkTx + 2, len + 2);
	g_ilinkTx[4 + len] = sum;
	g_ilinkTx[5 + len] = sum >> 8;
	len = len + 6;
	OSSemSet(g_semInternalLinkRx, 0, &err);
	Uart1_Send((LPC_UART_TypeDef *)LPC_UART1, g_ilinkTx, len);
	for (len = 0; len < DSPLINK_EXCHANGE_LEN + DSPLINK_FRAME_EXTRA; len++) {
		OSSemPend_tmo32(g_semInternalLinkRx, tmo, &err);
		if (err == OS_TIMEOUT) {
			SysFlags_Write(0, SYSF_B0_DSP_REPLIED | SYSF_B0_BUSY, 0);   /* CE_MODIFIED: locked, both in one */
			return 1;
		}
	}
	SYSF_B0_SET(SYSF_B0_DSP_REPLIED, 1);   /* CE_MODIFIED: locked */
	Uart1_Read((LPC_UART_TypeDef *)LPC_UART1, g_ilinkRx, DSPLINK_EXCHANGE_LEN + DSPLINK_FRAME_EXTRA);
	if (g_ilinkRx[0] != DSPLINK_ADDRESS || g_ilinkRx[2] != DSPLINK_EXCHANGE) {
		SYSF_B0_SET(SYSF_B0_BUSY, 0);   /* CE_MODIFIED: locked */
		return 1;
	}
	if (g_ilinkRx[1] != DSPLINK_EXCHANGE_LEN) {
		Uart1_FlushRx();
		SYSF_B0_SET(SYSF_B0_BUSY, 0);   /* CE_MODIFIED: locked */
		return 1;
	}
	len = g_ilinkRx[1];
	sum = g_ilinkRx[len + 2] | (g_ilinkRx[len + 3] << 8);
	if (ByteSum(g_ilinkRx, len + 2) != sum) {
		Uart1_FlushRx();
		SYSF_B0_SET(SYSF_B0_BUSY, 0);   /* CE_MODIFIED: locked */
		return 1;
	}
	n = 3;
	INFO_REG(INFOREG_STATE) = (g_ilinkRx[n] << 8) | g_ilinkRx[n + 1];
	n += 2;
	INFO_REG(INFOREG_FAULT1) = (g_ilinkRx[n] << 8) | g_ilinkRx[n + 1];
	n += 2;
	INFO_REG(INFOREG_FAULT2) = (g_ilinkRx[n] << 8) | g_ilinkRx[n + 1];
	n += 2;
	INFO_REG(INFOREG_FAULT3) = (g_ilinkRx[n] << 8) | g_ilinkRx[n + 1];
	n += 2;
	INFO_REG(INFOREG_FAULT4) = (g_ilinkRx[n] << 8) | g_ilinkRx[n + 1];
	n += 2;
	INFO_REG(INFOREG_FAULT5) = (g_ilinkRx[n] << 8) | g_ilinkRx[n + 1];
	n += 2;
	INFO_REG(INFOREG_GRID_V) = (g_ilinkRx[n] << 8) | g_ilinkRx[n + 1];
	n += 2;
	g_invStatus.gridV = INFO_REG(INFOREG_GRID_V);
	INFO_REG_S(INFOREG_GRID_I) = (int16_t)((g_ilinkRx[n] << 8) | g_ilinkRx[n + 1]);
	n += 2;
	g_invStatus.gridI = INFO_REG(INFOREG_GRID_I);
	INFO_REG(INFOREG_GRID_B_V) = (g_ilinkRx[n] << 8) | g_ilinkRx[n + 1];
	n += 2;
	g_invStatus.gridBV = INFO_REG(INFOREG_GRID_B_V);
	INFO_REG_S(INFOREG_GRID_B_I) = (int16_t)((g_ilinkRx[n] << 8) | g_ilinkRx[n + 1]);
	n += 2;
	g_invStatus.gridBI = INFO_REG(INFOREG_GRID_B_I);
	INFO_REG(INFOREG_GRID_C_V) = (g_ilinkRx[n] << 8) | g_ilinkRx[n + 1];
	n += 2;
	g_invStatus.gridCV = INFO_REG(INFOREG_GRID_C_V);
	INFO_REG_S(INFOREG_GRID_C_I) = (int16_t)((g_ilinkRx[n] << 8) | g_ilinkRx[n + 1]);
	n += 2;
	g_invStatus.gridCI = INFO_REG(INFOREG_GRID_C_I);
	INFO_REG(INFOREG_GRID_FREQ) = (g_ilinkRx[n] << 8) | g_ilinkRx[n + 1];
	n += 2;
	g_invStatus.gridFreq = INFO_REG(INFOREG_GRID_FREQ);
	INFO_REG_S(INFOREG_BATT_POWER) = (int16_t)((g_ilinkRx[n] << 8) | g_ilinkRx[n + 1]);
	n += 2;
	INFO_REG(INFOREG_BATT_V) = (g_ilinkRx[n] << 8) | g_ilinkRx[n + 1];
	n += 2;
	g_invStatus.battV = INFO_REG(INFOREG_BATT_V);
	INFO_REG(INFOREG_BATT_V) = INFO_REG(INFOREG_BATT_V) * 10;
	INFO_REG_S(INFOREG_BATT_I) = (int16_t)((g_ilinkRx[n] << 8) | g_ilinkRx[n + 1]);
	n += 2;
	INV_SET_WORD(battI, INFO_REG(INFOREG_BATT_I));
	INFO_REG(INFOREG_SOC) = (g_ilinkRx[n] << 8) | g_ilinkRx[n + 1];
	n += 2;
	w22 = (g_ilinkRx[n] << 8) | g_ilinkRx[n + 1];
	n += 2;
	INFO_REG_S(INFOREG_GRID_POWER) = (int16_t)((g_ilinkRx[n] << 8) | g_ilinkRx[n + 1]);
	n += 2;
	INV_SET_WORD(gridPower, INFO_REG(INFOREG_GRID_POWER));
	INFO_REG(INFOREG_LOAD_POWER) = (g_ilinkRx[n] << 8) | g_ilinkRx[n + 1];
	n += 2;
	g_invStatus.loadPower = (int16_t)INFO_REG(INFOREG_LOAD_POWER);
	INFO_REG_S(INFOREG_INV_POWER) = (int16_t)((g_ilinkRx[n] << 8) | g_ilinkRx[n + 1]);
	n += 2;
	INV_SET_WORD(invPower, INFO_REG(INFOREG_INV_POWER));
	INFO_REG_S(INFOREG_PV_POWER) = (int16_t)((g_ilinkRx[n] << 8) | g_ilinkRx[n + 1]);
	n += 2;
	if (INFO_REG_S(INFOREG_PV_POWER) < 0)
		INFO_REG_S(INFOREG_PV_POWER) = -INFO_REG(INFOREG_PV_POWER);
	INV_SET_WORD(pvPower, INFO_REG(INFOREG_PV_POWER));
	INFO_REG(INFOREG_EPS_V) = (g_ilinkRx[n] << 8) | g_ilinkRx[n + 1];
	n += 2;
	INFO_REG(INFOREG_EPS_POWER) = (g_ilinkRx[n] << 8) | g_ilinkRx[n + 1];
	n += 2;
	if (g_productSN[3] == 'F') {
		INFO_REG_S(INFOREG_BATT_I) = g_invStatus.battV % 2 + INFO_REG(INFOREG_BATT_I) * 2;
	} else {
		INFO_REG_S(INFOREG_BATT_POWER) = INFO_REG_S(INFOREG_BATT_POWER) / 10;
		INFO_REG_S(INFOREG_GRID_POWER) = INFO_REG_S(INFOREG_GRID_POWER) / 10;
		INFO_REG(INFOREG_LOAD_POWER) = INFO_REG(INFOREG_LOAD_POWER) / 10;
		INFO_REG_S(INFOREG_INV_POWER) = INFO_REG_S(INFOREG_INV_POWER) / 10;
		INFO_REG_S(INFOREG_PV_POWER) = INFO_REG_S(INFOREG_PV_POWER) / 10;
		INFO_REG(INFOREG_EPS_POWER) = INFO_REG(INFOREG_EPS_POWER) / 10;
	}
	g_dspFlagsFA.byte = g_ilinkRx[n];
	n += 2;
	INFO_REG(0x256) = (g_ilinkRx[n] << 8) | g_ilinkRx[n + 1];
	n += 2;
	g_phasePowerR = (int16_t)((g_ilinkRx[n] << 8) | g_ilinkRx[n + 1]);
	n += 2;
	g_phasePowerS = (int16_t)((g_ilinkRx[n] << 8) | g_ilinkRx[n + 1]);
	n += 2;
	g_canIrqCount = 0;
	g_phasePowerT = (int16_t)((g_ilinkRx[n] << 8) | g_ilinkRx[n + 1]);
	n += 2;
	n += 2;
	INFO_REG(INFOREG_WAIT) = (g_ilinkRx[n] << 8) | g_ilinkRx[n + 1];
	n += 2;
	g_invStatus.wait = INFO_REG(INFOREG_WAIT);
	INFO_REG(INFOREG_ALERTS) = (g_ilinkRx[n] << 8) | g_ilinkRx[n + 1];
	n += 2;
	INFO_REG(INFOREG_BATT_CYCLES) = (g_ilinkRx[n] << 8) | g_ilinkRx[n + 1];
	n += 2;
	INFO_REG(INFOREG_BUS_V) = (g_ilinkRx[n] << 8) | g_ilinkRx[n + 1];
	n += 2;
	INFO_REG(INFOREG_LLC_V) = (g_ilinkRx[n] << 8) | g_ilinkRx[n + 1];
	n += 2;
	INFO_REG(INFOREG_BUCK_I) = (g_ilinkRx[n] << 8) | g_ilinkRx[n + 1];
	n += 2;
	INFO_REG(INFOREG_GRID_R_V) = (g_ilinkRx[n] << 8) | g_ilinkRx[n + 1];
	n += 2;
	INFO_REG(INFOREG_GRID_R_I) = (g_ilinkRx[n] << 8) | g_ilinkRx[n + 1];
	n += 2;
	INFO_REG(INFOREG_GRID_S_V) = (g_ilinkRx[n] << 8) | g_ilinkRx[n + 1];
	n += 2;
	INFO_REG(INFOREG_GRID_S_I) = (g_ilinkRx[n] << 8) | g_ilinkRx[n + 1];
	n += 2;
	INFO_REG(INFOREG_GRID_T_V) = (g_ilinkRx[n] << 8) | g_ilinkRx[n + 1];
	n += 2;
	INFO_REG(INFOREG_GRID_T_I) = (g_ilinkRx[n] << 8) | g_ilinkRx[n + 1];
	n += 2;
	INFO_REG_S(INFOREG_PV_I) = (int16_t)((g_ilinkRx[n] << 8) | g_ilinkRx[n + 1]);
	n += 2;
	if (g_productSN[3] == 'F')
		INFO_REG_S(INFOREG_PV_I) = INFO_REG(INFOREG_PV_I) * 10;
	INFO_REG_S(0x237) = (int16_t)((g_ilinkRx[n] << 8) | g_ilinkRx[n + 1]);
	n += 2;
	INFO_REG_S(INFOREG_INNER_TEMP) = (int16_t)((g_ilinkRx[n] << 8) | g_ilinkRx[n + 1]);
	n += 2;
	g_invStatus.innerTempC = INFO_REG(INFOREG_INNER_TEMP);
	INFO_REG_S(INFOREG_HEATSINK_TEMP) = (int16_t)((g_ilinkRx[n] << 8) | g_ilinkRx[n + 1]);
	n += 2;
	INFO_REG(INFOREG_COUNTRY) = (g_ilinkRx[n] << 8) | g_ilinkRx[n + 1];
	n += 2;
	INFO_REG_S(INFOREG_DC_I) = (int16_t)((g_ilinkRx[n] << 8) | g_ilinkRx[n + 1]);
	n += 2;
	INFO_REG_S(INFOREG_DC_V) = (int16_t)((g_ilinkRx[n] << 8) | g_ilinkRx[n + 1]);
	n += 2;
	*(uint32_t *)&INFO_REG(INFOREG_DSP_TODAY) = g_ilinkRx[n] << 24 | g_ilinkRx[n + 1] << 16 | g_ilinkRx[n + 2] << 8 | g_ilinkRx[n + 3];
	n += 4;
	*(uint32_t *)&INFO_REG(INFOREG_DSP_TODAY + 2) = g_ilinkRx[n] << 24 | g_ilinkRx[n + 1] << 16 | g_ilinkRx[n + 2] << 8 | g_ilinkRx[n + 3];
	n += 4;
	*(uint32_t *)&INFO_REG(INFOREG_DSP_TODAY + 4) = g_ilinkRx[n] << 24 | g_ilinkRx[n + 1] << 16 | g_ilinkRx[n + 2] << 8 | g_ilinkRx[n + 3];
	n += 4;
	*(uint32_t *)&INFO_REG(INFOREG_DSP_TODAY + 6) = g_ilinkRx[n] << 24 | g_ilinkRx[n + 1] << 16 | g_ilinkRx[n + 2] << 8 | g_ilinkRx[n + 3];
	n += 4;
	*(uint32_t *)&INFO_REG(INFOREG_DSP_TODAY + 8) = g_ilinkRx[n] << 24 | g_ilinkRx[n + 1] << 16 | g_ilinkRx[n + 2] << 8 | g_ilinkRx[n + 3];
	n += 4;
	*(uint32_t *)&INFO_REG(INFOREG_DSP_TODAY + 10) = g_ilinkRx[n] << 24 | g_ilinkRx[n + 1] << 16 | g_ilinkRx[n + 2] << 8 | g_ilinkRx[n + 3];
	n += 4;
	*(uint32_t *)&INFO_REG(INFOREG_DSP_TODAY + 12) = g_ilinkRx[n] << 24 | g_ilinkRx[n + 1] << 16 | g_ilinkRx[n + 2] << 8 | g_ilinkRx[n + 3];
	n += 4;
	*(uint32_t *)&INFO_REG(INFOREG_DSP_TODAY + 14) = g_ilinkRx[n] << 24 | g_ilinkRx[n + 1] << 16 | g_ilinkRx[n + 2] << 8 | g_ilinkRx[n + 3];
	n += 4;
	g_pccCfg.state = g_ilinkRx[n];
	n++;
	g_pccCfg.faultBits = g_ilinkRx[n];
	n++;
	g_pccCfg.f0c = g_ilinkRx[n];
	n++;
	MemCopy16(&g_invStatus, g_mbInfoRegs, 12);
	MemCopy16(&g_invStatus.alerts, &INFO_REG(INFOREG_ALERTS), 2);
	/* CE_MODIFIED: was MemCopy16(g_energyStats, (uint8_t *)g_mbInfoRegs + 0x8C, 32). The "today" counters no
	 * longer go back when the DSPs reload theirs at a hello (gcc/port/ce_menu.c). */
	CE_Energy_Take(&INFO_REG(INFOREG_DSP_TODAY));
	if (g_bms.type != BATTYPE_AMASS && g_bms.type != BATTYPE_PYLON && g_bms.type != BATTYPE_ALPHA && g_bms.type != BATTYPE_LG && g_bms.type != BATTYPE_GENERAL && g_bms.type != BATTYPE_DOWELL) {
		g_invStatus.soc = INFO_REG(INFOREG_SOC);
		INFO_REG(INFOREG_BATT_TEMP) = w22;
		g_invStatus.battTempC = (int16_t)INFO_REG(INFOREG_BATT_TEMP);
	} else {
		INFO_REG(INFOREG_BATT_TEMP) = g_invStatus.battTempC;
	}
	CE_SocEcho();   /* CE_MODIFIED: register 0x210 keeps the battery's SOC while the DSPs are sent 0 (gcc/port/ce_menu.c) */
	if (g_bms.type == BATTYPE_AMASS) {
		INFO_REG(INFOREG_BATT_CYCLES) = g_bms.cycles;
		g_invStatus.battCycles = INFO_REG(INFOREG_BATT_CYCLES);
	} else if (g_bms.cycles == 0) {
		g_invStatus.battCycles = INFO_REG(INFOREG_BATT_CYCLES);
	}
	if ((g_invStatus.fault1.f2 || g_invStatus.fault1.f3) && g_invStatus.gridV < 500)
		g_invStatus.gridFreq = 0;
	g_lastReadings.r[g_lastReadings.idx].gridV = (int16_t)g_invStatus.gridV;
	g_lastReadings.r[g_lastReadings.idx].gridFreq = (int16_t)g_invStatus.gridFreq;
	g_lastReadings.r[g_lastReadings.idx].outI = INFO_REG_S(INFOREG_GRID_I);
	g_lastReadings.r[g_lastReadings.idx].busV = (int16_t)INFO_REG(INFOREG_BUS_V);
	g_lastReadings.r[g_lastReadings.idx].midV = (int16_t)INFO_REG(INFOREG_LLC_V);
	g_lastReadings.r[g_lastReadings.idx].ibb = (int16_t)INFO_REG(INFOREG_BUCK_I);
	g_lastReadings.r[g_lastReadings.idx].battV = (int16_t)INFO_REG(INFOREG_BATT_V);
	g_lastReadings.r[g_lastReadings.idx].battI = INFO_REG_S(INFOREG_BATT_I);
	g_lastReadings.r[g_lastReadings.idx].invTemp = INFO_REG_S(INFOREG_INNER_TEMP);
	g_lastReadings.r[g_lastReadings.idx].battTemp = (int16_t)INFO_REG(INFOREG_BATT_TEMP);
	g_lastReadings.r[g_lastReadings.idx].soc = (int16_t)INFO_REG(INFOREG_SOC);
	g_lastReadings.r[g_lastReadings.idx].dci = INFO_REG_S(INFOREG_DC_I);
	g_lastReadings.r[g_lastReadings.idx].chgLimit = (int16_t)g_bmsChgLimitActive;
	g_lastReadings.r[g_lastReadings.idx].dischgLimit = (int16_t)g_bmsDischgLimitActive;
	do {
		if (g_lastReadings.idx < 3)
			g_lastReadings.idx++;
		else
			g_lastReadings.idx = 0;
	} while (0);
	SF_SET(b5, logOn, 1);   /* CE_MODIFIED: SF_SET */
	if (!g_stateFlags.b5.linkStarted) {
		/* CE_MODIFIED: the month and year of the date stamp before anything can stamp the new date. Task08
		 * stamped it as soon as the DSPs answered (task08.c), and when it came first the month / year
		 * catch-up below was skipped (a controller that was off at midnight: the new year never shifted).
		 * Task08 now waits for linkStarted; with the copy the catch-up holds whichever task runs first. */
		stampMon = g_lastDateStamp[5];
		stampYear = g_lastDateStamp[6];
		SF_SET(b5, linkStarted, 1);   /* CE_MODIFIED: SF_SET */
		RunClock_Load();
		RtcChip_Read();
		if (g_runClock.b[0] == g_clockBcd.month && g_runClock.b[1] == g_clockBcd.day) {
			g_runClock.b[4] = 0;
			Energy_LoadHourly();
			PvEnergyTotal_Load();
			PvEnergyTotalBase_Load();
			EnergyTotalB_Load();
			EnergyTotalBBase_Load();
			EnergyTotalC_Load();
			EnergyTotalCBase_Load();
		} else {
			PvEnergyTotal_Load();
			if (g_invStatus.pvToday > 100) {
				PvEnergyTotalBase_Load();
			} else {
				g_pvEnergyTotalBase = g_pvEnergyTotal;
				PvEnergyTotalBase_Save();
				EnergyDate_SetToday();
				tmp = g_invStatus.pvToday;
				Energy_ClearToday();
				g_invStatus.pvToday = tmp;
			}
			EnergyTotalB_Load();
			if (g_invStatus.todayB > 100) {
				EnergyTotalBBase_Load();
			} else {
				g_energyTotalBBase = g_energyTotalB;
				EnergyTotalBBase_Save();
			}
			EnergyTotalC_Load();
			if (g_invStatus.todayC > 100) {
				EnergyTotalCBase_Load();
			} else {
				g_energyTotalCBase = g_energyTotalC;
				EnergyTotalCBase_Save();
			}
			SF_SET(b5, f2, 1);   /* CE_MODIFIED: SF_SET */
		}
		g_pvEnergyTotalPrev = g_pvEnergyTotal;
		e = g_invStatus.pvToday + g_pvEnergyTotalBase;
		if (g_pvEnergyTotalPrev > 50) {
			if (g_pvEnergyTotalPrev - 50 > e) {
				e = g_pvEnergyTotalPrev;
				g_pvEnergyTotalBase = g_pvEnergyTotalPrev - g_invStatus.pvToday;
				PvEnergyTotalBase_Save();
			}
			g_pvEnergyTotalPrev = 50;
		}
		g_pvEnergyTotal = e;
		PvEnergyTotal_Save();
		g_energyTotalBPrev = g_energyTotalB;
		e = g_invStatus.todayB + g_energyTotalBBase;
		if (g_energyTotalBPrev > 50) {
			if (g_energyTotalBPrev - 50 > e) {
				e = g_energyTotalBPrev;
				g_energyTotalBBase = g_energyTotalBPrev - g_invStatus.todayB;
				EnergyTotalBBase_Save();
			}
			g_energyTotalBPrev = 50;
		}
		g_energyTotalB = e;
		EnergyTotalB_Save();
		g_energyTotalCPrev = g_energyTotalC;
		e = g_invStatus.todayC + g_energyTotalCBase;
		if (g_energyTotalCPrev > 50) {
			if (g_energyTotalCPrev - 50 > e) {
				e = g_energyTotalCPrev;
				g_energyTotalCBase = g_energyTotalCPrev - g_invStatus.todayC;
				EnergyTotalCBase_Save();
			}
			g_energyTotalCPrev = 50;
		}
		g_energyTotalC = e;
		EnergyTotalC_Save();
		if (stampMon != g_clockBcd.month)   /* CE_MODIFIED: was g_lastDateStamp[5], [6] (see above) */
			Energy_ClearMonth();
		/* CE_MODIFIED: not while Task09's midnight pass has the new year pending (b1.year: this exchange
		 * runs inside that pass, Task09_PeriodicJobs, and EnergyStats_NewYear follows): the year moved twice */
		if (stampYear != g_clockBcd.year && !g_stateFlags.b1.year) {
			EeRing_StepBack();
			Energy_ShiftYears();
			Energy_ClearYear();
		}
		PvEnergyTodaySaved_Load();
		Energy_LoadDaily();
		Energy_LoadMonthly();
		g_pvEnergyMonthBase = 0;
		day = BcdToBin(g_clockBcd.day);
		if (day > 0 && day <= 31) {
			for (n = 0; day - 1 > n; n++)
				g_pvEnergyMonthBase += g_energyDaily[n];
		}
		g_pvEnergyYearBase = g_pvEnergyMonthBase;
		mon = BcdToBin(g_clockBcd.month);
		if (mon > 0 && mon <= 12) {
			for (n = 0; mon - 1 > n; n++)
				g_pvEnergyYearBase += g_energyMonthly[n];
		}
	}
	SYSF_B0_SET(SYSF_B0_BUSY, 0);   /* CE_MODIFIED: locked */
	return 0;
}
