#include <stdint.h>
#include "me3k_enums.h"
#define u8  uint8_t
#define u16 uint16_t
extern u8 Modbus_CrcMismatch(u8 *buf, u8 len);
extern u16 Modbus_CRC16(u8 *buf, u8 len);
extern u8 DspParam_Read(u8 id, u8 *buf);
extern void DeviceInfo_Fill(u8 *d);
extern u8 ILink_ReadParam3ALocked(u8 *d);   /* 0x23E48 */

/* 0x41840 - FC 0x04 read input registers: 0x1000.. DSP parameter blocks 0x30..0x3B (16 registers
 * each), 0x2000.. device info, 0x3000.. ILink_ReadParam3ALocked, 0x3100 DSP parameter 0x39 */
u8 Modbus_Fn04_Handler(u8 *rx, u8 *tx)
{
	u16 reg;
	u16 cnt;
	u8 n;
	u16 crc;
	u8 err = 0;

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



extern u8 DspParam_Write(u8 id, u8 *buf);
extern void MemCopy16(void *dst, const void *src, u16 n);
extern u16 g_bms[];
extern const struct { u8 b[0x22]; u16 code; } k_batTypes[7];   /* 0x62E8C battery types */
extern u16 g_dspParam39;   /* 0x2007C18C */
extern void BatType_Save(void), Uart2_Setup(void), BmsCan_Init(void);

/* 0x36A24 - FC 0x13 write registers: 0x1000.. DSP parameter blocks 0x30..0x3B (0x10B0 = the
 * battery settings: also into g_bms, battery type looked up, saved, BMS links restarted),
 * 0x3100 DSP parameter 0x39; the reply echoes the first 8 + 2 n bytes */
u8 Sofar_Fn13_Handler(u8 *rx, u8 *tx)
{
	u8 t[2];
	u8 i;
	u16 reg;
	u16 cnt;
	u8 n;
	u8 err = 0;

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
				MemCopy16(&g_bms[i], t, 2);
			}
			g_bms[0x12] = g_bms[0];
			for (i = 0; i < 7; i++) {
				if (g_bms[0x12] == k_batTypes[i].code) {
					g_bms[0] = i;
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
		g_dspParam39 = rx[6];
		g_dspParam39 <<= 8;
		g_dspParam39 |= rx[7];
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



extern uint32_t g_energyStats[];
extern u8 g_energyCalib[8];
extern u16 g_mbInfoRegs[];
extern u8 g_countryCode;
extern u16 g_dspParam39;   /* 0x2007C18C */
extern u8 g_runClock[4];
extern struct { uint32_t f0; uint32_t f4; } g_runTime69;   /* 0x2007C0C8 */
extern struct { u8 b[0x46]; u16 x46; } g_invStatus;   /* 0x100014D6 */
extern u8 Modbus_Fn03_ReadRegsExt(u8 *tx, u16 reg, u16 cnt);

/* 0x41488 - FC 0x03 read holding registers 0x200..0x255 (g_mbInfoRegs, with the energy and
 * status values refreshed first); above 0x1000 Modbus_Fn03_ReadRegsExt (not for 0x88 / broadcast) */
u8 Modbus_Fn03_ReadRegs(u8 *rx, u8 *tx)
{
	u8 t[2];
	uint32_t v;
	u8 n;
	u16 crc;
	u16 i;
	u16 cnt;
	u16 reg;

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
	v = g_energyStats[4] / 10;
	v = g_energyCalib[4] * v / 100;
	g_mbInfoRegs[0x18] = v;
	v = g_energyStats[3] / 10;
	v = g_energyCalib[3] * v / 100;
	g_mbInfoRegs[0x19] = v;
	v = g_energyStats[2] / 10;
	v = g_energyCalib[2] * v / 100;
	g_mbInfoRegs[0x1A] = v;
	v = g_energyStats[5] / 10;
	v = g_energyCalib[5] * v / 100;
	g_mbInfoRegs[0x1B] = v;
	v = (g_energyStats[44] + g_energyStats[4]) / 1000;
	v = g_energyCalib[4] * v / 100;
	g_mbInfoRegs[0x1D] = v;
	g_mbInfoRegs[0x1C] = v >> 16;
	v = (g_energyStats[43] + g_energyStats[3]) / 1000;
	v = g_energyCalib[3] * v / 100;
	g_mbInfoRegs[0x1F] = v;
	g_mbInfoRegs[0x1E] = v >> 16;
	v = (g_energyStats[42] + g_energyStats[2]) / 1000;
	v = g_energyCalib[2] * v / 100;
	g_mbInfoRegs[0x21] = v;
	g_mbInfoRegs[0x20] = v >> 16;
	v = (g_energyStats[45] + g_energyStats[5]) / 1000;
	v = g_energyCalib[5] * v / 100;
	g_mbInfoRegs[0x23] = v;
	g_mbInfoRegs[0x22] = v >> 16;
	v = g_energyStats[1] / 10;
	v = g_energyCalib[1] * v / 100;
	g_mbInfoRegs[0x24] = v;
	v = g_energyStats[0] / 10;
	v = g_energyCalib[0] * v / 100;
	g_mbInfoRegs[0x25] = v;
	v = (g_energyStats[41] + g_energyStats[1]) / 1000;
	v = g_energyCalib[1] * v / 100;
	g_mbInfoRegs[0x27] = v;
	g_mbInfoRegs[0x26] = v >> 16;
	v = (g_energyStats[40] + g_energyStats[0]) / 1000;
	v = g_energyCalib[0] * v / 100;
	g_mbInfoRegs[0x29] = v;
	g_mbInfoRegs[0x28] = v >> 16;
	g_mbInfoRegs[0x3A] = g_countryCode;
	g_mbInfoRegs[0x3D] = g_bms[0x15];
	((int16_t *)g_mbInfoRegs)[0x37] = (int16_t)g_bms[0x18];
	if (*(u8 *)&g_dspParam39 & 0x80)
		g_mbInfoRegs[0x42] = g_invStatus.x46;
	else
		g_mbInfoRegs[0x42] = g_invStatus.x46 & 0xFF5F;
	g_mbInfoRegs[0x43] = g_runClock[3] + g_runClock[2] * 60;
	g_mbInfoRegs[0x44] = g_runTime69.f4 >> 16;
	g_mbInfoRegs[0x45] = (u16)g_runTime69.f4;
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

extern u16 likely_g_energyHourly[24], likely_g_energyDaily[31];
extern uint32_t likely_g_energyMonthly[12], likely_g_energyYearly[20];
extern uint32_t likely_g_pvEnergyTotal;   /* 0x2007C114 */
extern u8 g_eventRecs[];   /* 0x10000FCC */
extern u8 g_modbusAddr;
extern int EventRec_Offset(u8 x);   /* 0x1B8B4 */
extern void EventLogRec_Read(u8 idx, u8 *dst), EventRec_Read(u8 idx, u8 *dst), EeRec10C3_Read(u8 idx, u8 *dst);   /* 0x40EBC */

/* 0x41208 - Sofar FC 0x50: energy history (0x6000 hours, 0x6001 days, 0x6002 months, 0x6003
 * total, 0x6004 years (n or 0xFF = all), 0x6005 event records, 0x6006..0x6008 record n) */
/* NOT 1:1 (Sofar_Fn50_Handler): 4 bytes: in the 0x6004 all-years loop the first store tx[4*i+3] = y[i] >> 24 has value / index in r1 / r0 instead of r0 / r1 (same operations; the registers are rewritten before use - tools/deadregs.py SAFE) */
u8 Sofar_Fn50_Handler(u8 *rx, u8 *tx)
{
	u16 i;
	u8 *p;
	u16 crc;
	u8 n;
	u16 reg;
	u16 cnt;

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
			tx[i * 2 + 3] = likely_g_energyHourly[i] >> 8;
			tx[i * 2 + 4] = (u8)likely_g_energyHourly[i];
		}
		n = 0x30;
		break;
	case 0x6001:
		for (i = 0; i < 31; i++) {
			tx[i * 2 + 3] = likely_g_energyDaily[i] >> 8;
			tx[i * 2 + 4] = (u8)likely_g_energyDaily[i];
		}
		n = 0x3E;
		break;
	case 0x6002:
		for (i = 0; i < 12; i++) {
			tx[i * 4 + 3] = likely_g_energyMonthly[i] >> 24;
			tx[i * 4 + 3 + 1] = (u8)(likely_g_energyMonthly[i] >> 16);
			tx[i * 4 + 3 + 2] = (u8)((u16)likely_g_energyMonthly[i] >> 8);
			tx[i * 4 + 3 + 3] = (u8)likely_g_energyMonthly[i];
		}
		n = 0x30;
		break;
	case 0x6003:
		tx[3] = likely_g_pvEnergyTotal >> 24;
		tx[4] = likely_g_pvEnergyTotal >> 16;
		tx[5] = (u16)likely_g_pvEnergyTotal >> 8;
		tx[6] = (u8)likely_g_pvEnergyTotal;
		n = 4;
		break;
	case 0x6004:
		if (cnt > 0 && cnt <= 20) {
			tx[3] = likely_g_energyYearly[cnt - 1] >> 24;
			tx[4] = likely_g_energyYearly[cnt - 1] >> 16;
			tx[5] = (u16)likely_g_energyYearly[cnt - 1] >> 8;
			tx[6] = (u8)likely_g_energyYearly[cnt - 1];
			n = 4;
		} else if (cnt == 0xFF) {
			for (i = 0; i < 20; i++) {
				tx[4 * i + 3] = (u8)(likely_g_energyYearly[i] >> 24);
				tx[4 * i + 4] = (u8)(likely_g_energyYearly[i] >> 16);
				tx[4 * i + 5] = (u8)((u16)likely_g_energyYearly[i] >> 8);
				tx[4 * i + 6] = (u8)likely_g_energyYearly[i];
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
		EventRec_Read(cnt, tx + 3);
		n = 6;
		break;
	case 0x6008:
		if (cnt == 0 || cnt > 10)
			return 0;
		EeRec10C3_Read(cnt, tx + 3);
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
