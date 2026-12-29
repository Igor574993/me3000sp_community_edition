/* Modbus / Sofar function handlers: 0x04 and 0x13 (the DSP parameter blocks), 0x03 (the info
 * registers 0x200..0x255) and 0x50 (the energy history). */
#include <stdint.h>
#include "me3k_enums.h"
#include "me3k/battery.h"
#include "me3k/dsplink.h"
#include "me3k/events.h"
#include "me3k/modbus.h"
#include "me3k/settings.h"
#include "me3k/util.h"
#include "me3k/energy.h"
#include "me3k/inv_status.h"
#include "me3k/bms.h"
#include "me3k/clock.h"

/* 0x41840 - FC 0x04 read input registers: 0x1000.. DSP parameter blocks 0x30..0x3B (16 registers
 * each), 0x2000.. device info, 0x3000.. ILink_ReadParam3ALocked, 0x3100 DSP parameter 0x39 */
uint8_t Modbus_Fn04_Handler(uint8_t *rx, uint8_t *tx)
{
	uint16_t reg;
	uint16_t cnt;
	uint8_t n;
	uint16_t crc;
	uint8_t err = 0;

	if (Modbus_CrcMismatch(rx, MB_HEAD_LEN))
		return 0;
	reg = rx[2];
	reg <<= 8;
	reg |= rx[3];
	cnt = rx[4];
	cnt <<= 8;
	cnt |= rx[5];
	if (cnt == 0)
		return 0;
	/* CE_MODIFIED: no reply to a request for more than 97 registers. The reply buffer has 200
	 * bytes (3 + 2 * 97 + 2 = 199); the original checked only the register range, and with 99 to
	 * 107 registers the two CRC bytes landed on the ring pointers of UART3 behind the buffer. */
	if (cnt > MB_READ_MAX_REGS)
		return 0;
	n = cnt * 2;
	tx[0] = rx[0];
	tx[1] = rx[1];
	tx[2] = n;
	if (reg >= REG_PARAM_FIRST && reg <= REG_PARAM_LAST) {
		if (reg + cnt > REG_PARAM_LAST + 1)
			return 0;
		switch (reg) {
		case REG_PARAM_START: err = DspParam_Read(DSPPARAM_START, tx + 3); break;
		case REG_PARAM_VOLT: err = DspParam_Read(DSPPARAM_VOLT, tx + 3); break;
		case REG_PARAM_FREQ: err = DspParam_Read(DSPPARAM_FREQ, tx + 3); break;
		case REG_PARAM_33: err = DspParam_Read(0x33, tx + 3); break;
		case REG_PARAM_POWER_LIMIT: err = DspParam_Read(DSPPARAM_POWER_LIMIT, tx + 3); break;
		case REG_PARAM_OVERFREQ: err = DspParam_Read(DSPPARAM_OVERFREQ, tx + 3); break;
		case REG_PARAM_REACTIVE: err = DspParam_Read(DSPPARAM_REACTIVE, tx + 3); break;
		case REG_PARAM_37: err = DspParam_Read(0x37, tx + 3); break;
		case REG_PARAM_INSULATION: err = DspParam_Read(DSPPARAM_INSULATION, tx + 3); break;
		case REG_PARAM_BATTERY: err = DspParam_Read(DSPPARAM_BATTERY, tx + 3); break;
		default: err = 1; break;
		}
		if (err)
			return 0;
	} else if (reg >= REG_DEVINFO_FIRST && reg <= REG_DEVINFO_LAST) {
		if (reg + cnt > REG_DEVINFO_LAST + 1)
			return 0;
		DeviceInfo_Fill(tx + 3);
	} else if (reg >= REG_PARAM_3A_FIRST && reg <= REG_PARAM_3A_LAST) {
		if (reg + cnt > REG_PARAM_3A_LAST + 1)
			return 0;
		err = ILink_ReadParam3ALocked(tx + 3);
	} else if (reg == REG_PARAM_39) {
		err = DspParam_Read(0x39, tx + 3);
	} else {
		return 0;
	}
	if (err)
		return 0;
	crc = Modbus_CRC16(tx, tx[2] + 3);
	tx[n + 3] = crc >> 8;
	tx[n + 4] = crc;
	n = n + 5;
	return n;
}

/* 0x36A24 - FC 0x13 write registers: 0x1000.. DSP parameter blocks 0x30..0x3B (0x10B0 = the
 * battery settings: also into g_bms, battery type looked up, saved, BMS links restarted),
 * 0x3100 DSP parameter 0x39; the reply echoes the first 8 + 2 n bytes */
uint8_t Sofar_Fn13_WriteDspParams(uint8_t *rx, uint8_t *tx)
{
	uint8_t t[2];
	uint8_t i;
	uint16_t reg;
	uint16_t cnt;
	uint8_t n;
	uint8_t err = 0;

	cnt = rx[4];
	cnt <<= 8;
	cnt |= rx[5];
	n = cnt * 2 + MB_HEAD_LEN;
	if (Modbus_CrcMismatch(rx, n))
		return 0;
	n = cnt * 2;
	reg = rx[2];
	reg <<= 8;
	reg |= rx[3];
	if (reg >= REG_PARAM_FIRST && reg <= REG_PARAM_LAST) {
		if (reg + cnt > REG_PARAM_LAST + 1)
			return 0;
		switch (reg) {
		case REG_PARAM_START: err = DspParam_Write(DSPPARAM_START, rx + MB_HEAD_LEN); break;
		case REG_PARAM_VOLT: err = DspParam_Write(DSPPARAM_VOLT, rx + MB_HEAD_LEN); break;
		case REG_PARAM_FREQ: err = DspParam_Write(DSPPARAM_FREQ, rx + MB_HEAD_LEN); break;
		case REG_PARAM_33: err = DspParam_Write(0x33, rx + MB_HEAD_LEN); break;
		case REG_PARAM_POWER_LIMIT: err = DspParam_Write(DSPPARAM_POWER_LIMIT, rx + MB_HEAD_LEN); break;
		case REG_PARAM_OVERFREQ: err = DspParam_Write(DSPPARAM_OVERFREQ, rx + MB_HEAD_LEN); break;
		case REG_PARAM_REACTIVE: err = DspParam_Write(DSPPARAM_REACTIVE, rx + MB_HEAD_LEN); break;
		case REG_PARAM_37: err = DspParam_Write(0x37, rx + MB_HEAD_LEN); break;
		case REG_PARAM_INSULATION: err = DspParam_Write(DSPPARAM_INSULATION, rx + MB_HEAD_LEN); break;
		case REG_PARAM_BATTERY:
			/* CE_MODIFIED (added): the whole block (18 words; a 19th is ignored, as by the DSPs), a known type code and depths of at most 100 %, else refused (no
			 * reply); and the DSPs first, g_bms only when they took it (original: anything, g_bms first: refused values
			 * stayed in use) */
			if (cnt < 18 || rx[MB_HEAD_LEN + 18] != 0 || rx[MB_HEAD_LEN + 19] > 100 || rx[MB_HEAD_LEN + 20] != 0
				|| rx[MB_HEAD_LEN + 21] > 100)
				return 0;
			for (i = 0; i < BATTYPE_COUNT; i++)
				if (k_batTypes[i].code == ((rx[MB_HEAD_LEN] << 8) | rx[MB_HEAD_LEN + 1]))
					break;
			if (i == BATTYPE_COUNT)
				return 0;
			err = DspParam_Write(DSPPARAM_BATTERY, rx + MB_HEAD_LEN);
			if (err != 0)
				break;
			for (i = 0; i < 18; i++) {
				t[1] = rx[i * 2 + MB_HEAD_LEN];
				t[0] = rx[i * 2 + 1 + MB_HEAD_LEN];
				MemCopy16(&g_bms.h[i], t, 2);
			}
			g_bms.x24 = g_bms.type;
			for (i = 0; i < BATTYPE_COUNT; i++) {
				if (g_bms.x24 == k_batTypes[i].code) {
					g_bms.type = i;
					break;
				}
			}
			BatType_Save();
			Uart2_Setup();
			BmsCan_Init();
			break;
		default: err = 1; break;
		}
	} else if (reg == REG_PARAM_39) {
		g_dspParam39.w = rx[6];
		g_dspParam39.w <<= 8;
		g_dspParam39.w |= rx[7];
		err = DspParam_Write(0x39, rx + MB_HEAD_LEN);
	} else {
		return 0;
	}
	if (err)
		return 0;
	n = n + MB_REQ_LEN;
	MemCopy16(tx, rx, n);
	return n;
}

/* 0x41488 - FC 0x03 read holding registers 0x200..0x255 (g_mbInfoRegs, with the energy and
 * status values refreshed first); above 0x1000 Modbus_Fn03_ReadRegsExt (not for 0x88 / broadcast) */
uint8_t Modbus_Fn03_ReadRegs(uint8_t *rx, uint8_t *tx)
{
	uint8_t t[2];
	uint32_t v;
	uint8_t n;
	uint16_t crc;
	uint16_t i;
	uint16_t cnt;
	uint16_t reg;

	if (Modbus_CrcMismatch(rx, MB_HEAD_LEN))
		return 0;
	reg = rx[2];
	reg <<= 8;
	reg |= rx[3];
	cnt = rx[4];
	cnt <<= 8;
	cnt |= rx[5];
	if (cnt == 0)
		return 0;
	if (reg < INFOREG_FIRST)
		return 0;
	if (reg > 0x1000) {
		if (rx[0] == MODBUS_ADDR_SOFAR || rx[0] == MODBUS_ADDR_BROADCAST)
			return 0;
		return Modbus_Fn03_ReadRegsExt(tx, reg, cnt);
	}
	if (reg + cnt > INFOREG_LAST + 1)
		return 0;
	n = cnt * 2;
	tx[0] = rx[0];
	tx[1] = rx[1];
	tx[2] = n;
	v = g_energyStats[ENERGYREC_TODAY].w[ENERGYCNT_GENERATION] / 10;
	v = g_energyCalib[ENERGYCNT_GENERATION] * v / 100;
	INFO_REG(INFOREG_PV_TODAY) = v;
	v = g_energyStats[ENERGYREC_TODAY].w[ENERGYCNT_SOLD] / 10;
	v = g_energyCalib[ENERGYCNT_SOLD] * v / 100;
	INFO_REG(INFOREG_SOLD_TODAY) = v;
	v = g_energyStats[ENERGYREC_TODAY].w[ENERGYCNT_BOUGHT] / 10;
	v = g_energyCalib[ENERGYCNT_BOUGHT] * v / 100;
	INFO_REG(INFOREG_BOUGHT_TODAY) = v;
	v = g_energyStats[ENERGYREC_TODAY].w[ENERGYCNT_LOAD] / 10;
	v = g_energyCalib[ENERGYCNT_LOAD] * v / 100;
	INFO_REG(INFOREG_LOAD_TODAY) = v;
	v = (g_energyStats[ENERGYREC_TOTAL].w[ENERGYCNT_GENERATION] + g_energyStats[ENERGYREC_TODAY].w[ENERGYCNT_GENERATION]) / 1000;
	v = g_energyCalib[ENERGYCNT_GENERATION] * v / 100;
	INFO_REG(INFOREG_PV_TOTAL_LO) = v;
	INFO_REG(INFOREG_PV_TOTAL_HI) = v >> 16;
	v = (g_energyStats[ENERGYREC_TOTAL].w[ENERGYCNT_SOLD] + g_energyStats[ENERGYREC_TODAY].w[ENERGYCNT_SOLD]) / 1000;
	v = g_energyCalib[ENERGYCNT_SOLD] * v / 100;
	INFO_REG(INFOREG_SOLD_TOTAL_LO) = v;
	INFO_REG(INFOREG_SOLD_TOTAL_HI) = v >> 16;
	v = (g_energyStats[ENERGYREC_TOTAL].w[ENERGYCNT_BOUGHT] + g_energyStats[ENERGYREC_TODAY].w[ENERGYCNT_BOUGHT]) / 1000;
	v = g_energyCalib[ENERGYCNT_BOUGHT] * v / 100;
	INFO_REG(INFOREG_BOUGHT_TOTAL_LO) = v;
	INFO_REG(INFOREG_BOUGHT_TOTAL_HI) = v >> 16;
	v = (g_energyStats[ENERGYREC_TOTAL].w[ENERGYCNT_LOAD] + g_energyStats[ENERGYREC_TODAY].w[ENERGYCNT_LOAD]) / 1000;
	v = g_energyCalib[ENERGYCNT_LOAD] * v / 100;
	INFO_REG(INFOREG_LOAD_TOTAL_LO) = v;
	INFO_REG(INFOREG_LOAD_TOTAL_HI) = v >> 16;
	v = g_energyStats[ENERGYREC_TODAY].w[ENERGYCNT_CHARGE] / 10;
	v = g_energyCalib[ENERGYCNT_CHARGE] * v / 100;
	INFO_REG(INFOREG_CHG_TODAY) = v;
	v = g_energyStats[ENERGYREC_TODAY].w[ENERGYCNT_DISCHARGE] / 10;
	v = g_energyCalib[ENERGYCNT_DISCHARGE] * v / 100;
	INFO_REG(INFOREG_DISCHG_TODAY) = v;
	v = (g_energyStats[ENERGYREC_TOTAL].w[ENERGYCNT_CHARGE] + g_energyStats[ENERGYREC_TODAY].w[ENERGYCNT_CHARGE]) / 1000;
	v = g_energyCalib[ENERGYCNT_CHARGE] * v / 100;
	INFO_REG(INFOREG_CHG_TOTAL_LO) = v;
	INFO_REG(INFOREG_CHG_TOTAL_HI) = v >> 16;
	v = (g_energyStats[ENERGYREC_TOTAL].w[ENERGYCNT_DISCHARGE] + g_energyStats[ENERGYREC_TODAY].w[ENERGYCNT_DISCHARGE]) / 1000;
	v = g_energyCalib[ENERGYCNT_DISCHARGE] * v / 100;
	INFO_REG(INFOREG_DISCHG_TOTAL_LO) = v;
	INFO_REG(INFOREG_DISCHG_TOTAL_HI) = v >> 16;
	INFO_REG(INFOREG_COUNTRY) = g_countryCode;
	INFO_REG(INFOREG_BATT_FAULT1) = g_bms.alarms.w;
	INFO_REG_S(INFOREG_SOH) = (int16_t)g_bms.soh;
	if (g_dspParam39.b[0] & DSPPARAM39_TEST_MODE)
		INFO_REG(INFOREG_ARM_FAULTS) = g_invStatus.armFaults.w;
	else
		INFO_REG(INFOREG_ARM_FAULTS) = g_invStatus.armFaults.w & ARMFAULT_NOT_SD_RTC;
	INFO_REG(INFOREG_RUN_MIN_TODAY) = g_runClock.b[3] + g_runClock.b[2] * 60;
	INFO_REG(INFOREG_RUN_HOURS_HI) = g_chargeTime.hours >> 16;
	INFO_REG(INFOREG_RUN_HOURS_LO) = (uint16_t)g_chargeTime.hours;
	for (i = 0; i < cnt; i++) {
		MemCopy16(t, &INFO_REG(reg) + i, 2);
		tx[i * 2 + 3] = t[1];
		tx[i * 2 + 4] = t[0];
	}
	crc = Modbus_CRC16(tx, tx[2] + 3);
	tx[n + 3] = crc >> 8;
	tx[n + 4] = crc;
	n = n + 5;
	return n;
}

/* 0x41208 - Sofar FC 0x50: energy history (0x6000 hours, 0x6001 days, 0x6002 months, 0x6003
 * total, 0x6004 years (n or 0xFF = all), 0x6005 event records, 0x6006..0x6008 record n) */
/* NOT 1:1 (Sofar_Fn50_EnergyHistory): 4 bytes: in the 0x6004 all-years loop the first store tx[4*i+3] = y[i] >> 24 has value / index in r1 / r0 instead of r0 / r1 (same operations; the registers are rewritten before use - tools/deadregs.py SAFE) */
uint8_t Sofar_Fn50_EnergyHistory(uint8_t *rx, uint8_t *tx)
{
	uint16_t i;
	uint8_t *p;
	uint16_t crc;
	uint8_t n;
	uint16_t reg;
	uint16_t cnt;

	if (Modbus_CrcMismatch(rx, MB_HEAD_LEN))
		return 0;
	reg = rx[2];
	reg <<= 8;
	reg |= rx[3];
	cnt = rx[4];
	cnt <<= 8;
	cnt |= rx[5];
	switch (reg) {
	case REG_ENERGY_HOURS:
		for (i = 0; i < 24; i++) {
			tx[i * 2 + 3] = g_energyHourly[i] >> 8;
			tx[i * 2 + 4] = (uint8_t)g_energyHourly[i];
		}
		n = MBLEN_ENERGY_HOURS;
		break;
	case REG_ENERGY_DAYS:
		for (i = 0; i < 31; i++) {
			tx[i * 2 + 3] = g_energyDaily[i] >> 8;
			tx[i * 2 + 4] = (uint8_t)g_energyDaily[i];
		}
		n = MBLEN_ENERGY_DAYS;
		break;
	case REG_ENERGY_MONTHS:
		for (i = 0; i < 12; i++) {
			tx[i * 4 + 3] = g_energyMonthly[i] >> 24;
			tx[i * 4 + 3 + 1] = (uint8_t)(g_energyMonthly[i] >> 16);
			tx[i * 4 + 3 + 2] = (uint8_t)((uint16_t)g_energyMonthly[i] >> 8);
			tx[i * 4 + 3 + 3] = (uint8_t)g_energyMonthly[i];
		}
		n = MBLEN_ENERGY_MONTHS;
		break;
	case REG_ENERGY_TOTAL:
		tx[3] = g_pvEnergyTotal >> 24;
		tx[4] = g_pvEnergyTotal >> 16;
		tx[5] = (uint16_t)g_pvEnergyTotal >> 8;
		tx[6] = (uint8_t)g_pvEnergyTotal;
		n = MBLEN_ENERGY_TOTAL;
		break;
	case REG_ENERGY_YEARS:
		if (cnt > 0 && cnt <= 20) {
			tx[3] = g_energyYearly[cnt - 1] >> 24;
			tx[4] = g_energyYearly[cnt - 1] >> 16;
			tx[5] = (uint16_t)g_energyYearly[cnt - 1] >> 8;
			tx[6] = (uint8_t)g_energyYearly[cnt - 1];
			n = MBLEN_ENERGY_TOTAL;
		} else if (cnt == ENERGY_YEARS_ALL) {
			for (i = 0; i < 20; i++) {
				tx[4 * i + 3] = (uint8_t)(g_energyYearly[i] >> 24);
				tx[4 * i + 4] = (uint8_t)(g_energyYearly[i] >> 16);
				tx[4 * i + 5] = (uint8_t)((uint16_t)g_energyYearly[i] >> 8);
				tx[4 * i + 6] = (uint8_t)g_energyYearly[i];
			}
			n = MBLEN_ENERGY_YEARS;
		} else {
			return 0;
		}
		break;
	case REG_EVENT_RECORDS:
		if (cnt == 0)
			return 0;
		for (i = 0; i < 10; i++) {
			p = EventRec_Offset(cnt - 1 + i) + g_eventRecs;
			MemCopy16(tx + 3 + i * EVENTREC_SIZE, p, EVENTREC_SIZE);
		}
		n = 10 * EVENTREC_SIZE;
		break;
	case REG_EVENT_LOG:
		if (cnt == 0 || cnt > EELOG_SLOTS)
			return 0;
		EventLogRec_Read(cnt, tx + 3);
		n = 12;
		break;
	case REG_CLRPROD_LOG:
		if (cnt == 0 || cnt > EELOG_SLOTS)
			return 0;
		ClrProdLog_Read(cnt, tx + 3);
		n = 6;
		break;
	case REG_CLREVENTS_LOG:
		if (cnt == 0 || cnt > EELOG_SLOTS)
			return 0;
		ClrEventsLog_Read(cnt, tx + 3);
		n = 6;
		break;
	default:
		return 0;
	}
	tx[0] = g_modbusAddr;
	tx[1] = MBFN_ENERGY_HISTORY;
	tx[2] = n;
	crc = Modbus_CRC16(tx, tx[2] + 3);
	tx[n + 3] = crc >> 8;
	tx[n + 4] = crc;
	n = tx[2] + 5;
	return n;
}
