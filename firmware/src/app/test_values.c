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

void InfoRegs_LoadStartValues(void)
{
	uint16_t i;

	/* CE_MODIFIED: clears what was meant. The original's loop was wrong in its bound (5 rows, each
	 * sizeof(whole array) / 2 halfwords long instead of one row), so it ran 160 bytes past g_energyStats:
	 * over g_dspEnergyAtHello, 8 bytes nothing uses, and the first three of the five records of
	 * g_energyBlkCopy. A second loop then cleared 40 bytes of the 32-byte g_dspEnergyAtHello.
	 * g_energyBlkCopy needs no clearing: EnergyStats_StampAll fills a record completely (values, date,
	 * checksum) each time before it writes it to the EEPROM, and nothing else reads it. This routine
	 * runs once, from main() before the tasks start, when the start-up code has just zeroed all of this
	 * memory anyway: the two clears below only say what the routine relies on. */
	MemFill(g_energyStats, 0, sizeof(g_energyStats));
	MemFill(g_dspEnergyAtHello, 0, sizeof(g_dspEnergyAtHello));
	for (i = 0; i < INFOREG_COUNT; i++)
		g_mbInfoRegs[i] = k_mbTestRegs[i];
	g_invStatus.gridV = INFO_REG(INFOREG_GRID_V);
	g_invStatus.gridI = INFO_REG(INFOREG_GRID_I);
	g_invStatus.gridBV = INFO_REG(INFOREG_GRID_B_V);
	g_invStatus.gridBI = INFO_REG(INFOREG_GRID_B_I);
	g_invStatus.gridCV = INFO_REG(INFOREG_GRID_C_V);
	g_invStatus.gridCI = INFO_REG(INFOREG_GRID_C_I);
	g_invStatus.gridFreq = INFO_REG(INFOREG_GRID_FREQ);
	g_invStatus.battV = 0x237;
	INV_SET_WORD(battI, INFO_REG(INFOREG_BATT_I));
	INV_SET_WORD(gridPower, INFO_REG(INFOREG_GRID_POWER));
	INFO_REG_S(INFOREG_GRID_POWER) = INFO_REG_S(INFOREG_GRID_POWER) / 10;
	g_invStatus.loadPower = (int16_t)INFO_REG(INFOREG_LOAD_POWER);
	INFO_REG(INFOREG_LOAD_POWER) = INFO_REG(INFOREG_LOAD_POWER) / 10;
	INV_SET_WORD(invPower, INFO_REG(INFOREG_INV_POWER));
	INFO_REG_S(INFOREG_INV_POWER) = INFO_REG_S(INFOREG_INV_POWER) / 10;
	INV_SET_WORD(pvPower, INFO_REG(INFOREG_PV_POWER));
	INFO_REG_S(INFOREG_PV_POWER) = INFO_REG_S(INFOREG_PV_POWER) / 10;
	g_invStatus.wait = INFO_REG(INFOREG_WAIT);
	g_invStatus.innerTempC = INFO_REG(INFOREG_INNER_TEMP);
	MemCopy16(&g_invStatus, g_mbInfoRegs, 12);
	MemCopy16(&g_invStatus.alerts.w, &INFO_REG(INFOREG_ALERTS), 2);
	g_invStatus.soc = INFO_REG(INFOREG_SOC);
	g_invStatus.battTempC = (int16_t)INFO_REG(INFOREG_BATT_TEMP);
	g_invStatus.battCycles = INFO_REG(INFOREG_BATT_CYCLES);
	for (i = 0; i < 8; i++) {
		g_pylonBatt[i].soc = 80;
		g_pylonBatt[i].failCount = 6;
	}
	INFO_REG(INFOREG_BATT_FAULT2) = 0;
	INFO_REG(INFOREG_BATT_FAULT3) = 0;
	INFO_REG(INFOREG_BATT_FAULT4) = 0;
	INFO_REG(INFOREG_BATT_FAULT5) = 0;
	g_canStarted = 0;
	g_bmsCanFrameCnt = 0;
	g_unk_2007c164 = 0;
	g_lastReadings.idx = 0;
	g_modbusAddr = 1;
	g_dspChargePowerW = 0;
	SysFlags_B2Write(SYSF_B2_ENERGY_BITS, 0);   /* CE_MODIFIED: locked */
	SYSF_B1_SET(SYSF_B1_BMS_COMM_OK, 0);   /* CE_MODIFIED: locked */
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

