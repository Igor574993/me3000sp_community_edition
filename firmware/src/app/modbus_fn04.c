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

	if (Modbus_CrcMismatch(rx, 6))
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
	if (cnt > 97)
		return 0;
	n = cnt * 2;
	tx[0] = rx[0];
	tx[1] = rx[1];
	tx[2] = n;
	if (reg >= 0x1000 && reg <= 0x10CF) {
		if (reg + cnt > 0x10D0)
			return 0;
		switch (reg) {
		case 0x1000: err = DspParam_Read(0x30, tx + 3); break;
		case 0x1010: err = DspParam_Read(0x31, tx + 3); break;
		case 0x1020: err = DspParam_Read(0x32, tx + 3); break;
		case 0x1030: err = DspParam_Read(0x33, tx + 3); break;
		case 0x1040: err = DspParam_Read(0x34, tx + 3); break;
		case 0x1050: err = DspParam_Read(0x35, tx + 3); break;
		case 0x1060: err = DspParam_Read(0x36, tx + 3); break;
		case 0x1080: err = DspParam_Read(0x37, tx + 3); break;
		case 0x10A0: err = DspParam_Read(0x38, tx + 3); break;
		case 0x10B0: err = DspParam_Read(0x3B, tx + 3); break;
		default: err = 1; break;
		}
		if (err)
			return 0;
	} else if (reg >= 0x2000 && reg <= 0x200F) {
		if (reg + cnt > 0x2010)
			return 0;
		DeviceInfo_Fill(tx + 3);
	} else if (reg >= 0x3000 && reg <= 0x301F) {
		if (reg + cnt > 0x3020)
			return 0;
		err = ILink_ReadParam3ALocked(tx + 3);
	} else if (reg == 0x3100) {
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
	n = cnt * 2 + 6;
	if (Modbus_CrcMismatch(rx, n))
		return 0;
	n = cnt * 2;
	reg = rx[2];
	reg <<= 8;
	reg |= rx[3];
	if (reg >= 0x1000 && reg <= 0x10CF) {
		if (reg + cnt > 0x10D0)
			return 0;
		switch (reg) {
		case 0x1000: err = DspParam_Write(0x30, rx + 6); break;
		case 0x1010: err = DspParam_Write(0x31, rx + 6); break;
		case 0x1020: err = DspParam_Write(0x32, rx + 6); break;
		case 0x1030: err = DspParam_Write(0x33, rx + 6); break;
		case 0x1040: err = DspParam_Write(0x34, rx + 6); break;
		case 0x1050: err = DspParam_Write(0x35, rx + 6); break;
		case 0x1060: err = DspParam_Write(0x36, rx + 6); break;
		case 0x1080: err = DspParam_Write(0x37, rx + 6); break;
		case 0x10A0: err = DspParam_Write(0x38, rx + 6); break;
		case 0x10B0:
			for (i = 0; i < 19; i++) {
				t[1] = rx[i * 2 + 6];
				t[0] = rx[i * 2 + 1 + 6];
				MemCopy16(&g_bms.h[i], t, 2);
			}
			g_bms.x24 = g_bms.type;
			for (i = 0; i < 7; i++) {
				if (g_bms.x24 == k_batTypes[i].code) {
					g_bms.type = i;
					break;
				}
			}
			err = DspParam_Write(0x3B, rx + 6);
			if (err == 0) {
				BatType_Save();
				Uart2_Setup();
				BmsCan_Init();
			}
			break;
		default: err = 1; break;
		}
	} else if (reg == 0x3100) {
		g_dspParam39.w = rx[6];
		g_dspParam39.w <<= 8;
		g_dspParam39.w |= rx[7];
		err = DspParam_Write(0x39, rx + 6);
	} else {
		return 0;
	}
	if (err)
		return 0;
	n = n + 8;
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

	if (Modbus_CrcMismatch(rx, 6))
		return 0;
	reg = rx[2];
	reg <<= 8;
	reg |= rx[3];
	cnt = rx[4];
	cnt <<= 8;
	cnt |= rx[5];
	if (cnt == 0)
		return 0;
	if (reg < 0x200)
		return 0;
	if (reg > 0x1000) {
		if (rx[0] == MODBUS_ADDR_SOFAR || rx[0] == MODBUS_ADDR_BROADCAST)
			return 0;
		return Modbus_Fn03_ReadRegsExt(tx, reg, cnt);
	}
	if (reg + cnt > 0x256)
		return 0;
	n = cnt * 2;
	tx[0] = rx[0];
	tx[1] = rx[1];
	tx[2] = n;
	v = g_energyStats[0].w[4] / 10;
	v = g_energyCalib[4] * v / 100;
	g_mbInfoRegs[0x218 - 0x200] = v;
	v = g_energyStats[0].w[3] / 10;
	v = g_energyCalib[3] * v / 100;
	g_mbInfoRegs[0x219 - 0x200] = v;
	v = g_energyStats[0].w[2] / 10;
	v = g_energyCalib[2] * v / 100;
	g_mbInfoRegs[0x21A - 0x200] = v;
	v = g_energyStats[0].w[5] / 10;
	v = g_energyCalib[5] * v / 100;
	g_mbInfoRegs[0x21B - 0x200] = v;
	v = (g_energyStats[4].w[4] + g_energyStats[0].w[4]) / 1000;
	v = g_energyCalib[4] * v / 100;
	g_mbInfoRegs[0x21D - 0x200] = v;
	g_mbInfoRegs[0x21C - 0x200] = v >> 16;
	v = (g_energyStats[4].w[3] + g_energyStats[0].w[3]) / 1000;
	v = g_energyCalib[3] * v / 100;
	g_mbInfoRegs[0x21F - 0x200] = v;
	g_mbInfoRegs[0x21E - 0x200] = v >> 16;
	v = (g_energyStats[4].w[2] + g_energyStats[0].w[2]) / 1000;
	v = g_energyCalib[2] * v / 100;
	g_mbInfoRegs[0x221 - 0x200] = v;
	g_mbInfoRegs[0x220 - 0x200] = v >> 16;
	v = (g_energyStats[4].w[5] + g_energyStats[0].w[5]) / 1000;
	v = g_energyCalib[5] * v / 100;
	g_mbInfoRegs[0x223 - 0x200] = v;
	g_mbInfoRegs[0x222 - 0x200] = v >> 16;
	v = g_energyStats[0].w[1] / 10;
	v = g_energyCalib[1] * v / 100;
	g_mbInfoRegs[0x224 - 0x200] = v;
	v = g_energyStats[0].w[0] / 10;
	v = g_energyCalib[0] * v / 100;
	g_mbInfoRegs[0x225 - 0x200] = v;
	v = (g_energyStats[4].w[1] + g_energyStats[0].w[1]) / 1000;
	v = g_energyCalib[1] * v / 100;
	g_mbInfoRegs[0x227 - 0x200] = v;
	g_mbInfoRegs[0x226 - 0x200] = v >> 16;
	v = (g_energyStats[4].w[0] + g_energyStats[0].w[0]) / 1000;
	v = g_energyCalib[0] * v / 100;
	g_mbInfoRegs[0x229 - 0x200] = v;
	g_mbInfoRegs[0x228 - 0x200] = v >> 16;
	g_mbInfoRegs[0x23A - 0x200] = g_countryCode;
	g_mbInfoRegs[0x23D - 0x200] = g_bms.alarms.w;
	((int16_t *)g_mbInfoRegs)[0x237 - 0x200] = (int16_t)g_bms.soh;
	if (g_dspParam39.b[0] & 0x80)
		g_mbInfoRegs[0x242 - 0x200] = g_invStatus.armFaults.w;
	else
		g_mbInfoRegs[0x242 - 0x200] = g_invStatus.armFaults.w & 0xFF5F;
	g_mbInfoRegs[0x243 - 0x200] = g_runClock.b[3] + g_runClock.b[2] * 60;
	g_mbInfoRegs[0x244 - 0x200] = g_chargeTime.hours >> 16;
	g_mbInfoRegs[0x245 - 0x200] = (uint16_t)g_chargeTime.hours;
	for (i = 0; i < cnt; i++) {
		MemCopy16(t, &g_mbInfoRegs[reg - 0x200] + i, 2);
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

	if (Modbus_CrcMismatch(rx, 6))
		return 0;
	reg = rx[2];
	reg <<= 8;
	reg |= rx[3];
	cnt = rx[4];
	cnt <<= 8;
	cnt |= rx[5];
	switch (reg) {
	case 0x6000:
		for (i = 0; i < 24; i++) {
			tx[i * 2 + 3] = g_energyHourly[i] >> 8;
			tx[i * 2 + 4] = (uint8_t)g_energyHourly[i];
		}
		n = 0x30;
		break;
	case 0x6001:
		for (i = 0; i < 31; i++) {
			tx[i * 2 + 3] = g_energyDaily[i] >> 8;
			tx[i * 2 + 4] = (uint8_t)g_energyDaily[i];
		}
		n = 0x3E;
		break;
	case 0x6002:
		for (i = 0; i < 12; i++) {
			tx[i * 4 + 3] = g_energyMonthly[i] >> 24;
			tx[i * 4 + 3 + 1] = (uint8_t)(g_energyMonthly[i] >> 16);
			tx[i * 4 + 3 + 2] = (uint8_t)((uint16_t)g_energyMonthly[i] >> 8);
			tx[i * 4 + 3 + 3] = (uint8_t)g_energyMonthly[i];
		}
		n = 0x30;
		break;
	case 0x6003:
		tx[3] = likely_g_pvEnergyTotal >> 24;
		tx[4] = likely_g_pvEnergyTotal >> 16;
		tx[5] = (uint16_t)likely_g_pvEnergyTotal >> 8;
		tx[6] = (uint8_t)likely_g_pvEnergyTotal;
		n = 4;
		break;
	case 0x6004:
		if (cnt > 0 && cnt <= 20) {
			tx[3] = g_energyYearly[cnt - 1] >> 24;
			tx[4] = g_energyYearly[cnt - 1] >> 16;
			tx[5] = (uint16_t)g_energyYearly[cnt - 1] >> 8;
			tx[6] = (uint8_t)g_energyYearly[cnt - 1];
			n = 4;
		} else if (cnt == 0xFF) {
			for (i = 0; i < 20; i++) {
				tx[4 * i + 3] = (uint8_t)(g_energyYearly[i] >> 24);
				tx[4 * i + 4] = (uint8_t)(g_energyYearly[i] >> 16);
				tx[4 * i + 5] = (uint8_t)((uint16_t)g_energyYearly[i] >> 8);
				tx[4 * i + 6] = (uint8_t)g_energyYearly[i];
			}
			n = 0x50;
		} else {
			return 0;
		}
		break;
	case 0x6005:
		if (cnt == 0)
			return 0;
		for (i = 0; i < 10; i++) {
			p = EventRec_Offset(cnt - 1 + i) + g_eventRecs;
			MemCopy16(tx + 3 + i * 8, p, 8);
		}
		n = 0x50;
		break;
	case 0x6006:
		if (cnt == 0 || cnt > 10)
			return 0;
		EventLogRec_Read(cnt, tx + 3);
		n = 12;
		break;
	case 0x6007:
		if (cnt == 0 || cnt > 10)
			return 0;
		ClrProdLog_Read(cnt, tx + 3);
		n = 6;
		break;
	case 0x6008:
		if (cnt == 0 || cnt > 10)
			return 0;
		ClrEventsLog_Read(cnt, tx + 3);
		n = 6;
		break;
	default:
		return 0;
	}
	tx[0] = g_modbusAddr;
	tx[1] = 0x50;
	tx[2] = n;
	crc = Modbus_CRC16(tx, tx[2] + 3);
	tx[n + 3] = crc >> 8;
	tx[n + 4] = crc;
	n = tx[2] + 5;
	return n;
}
