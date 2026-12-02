/* More Sofar Modbus function handlers (0x36800..0x370B8): each takes the request frame and the
 * reply buffer and returns the reply length (0 = no reply). */
#include <stdint.h>
#include "me3k_enums.h"

#define u8 uint8_t

extern u8 Modbus_CrcMismatch(u8 *buf, u8 len);
extern void MemCopy16(u8 *dst, u8 *src, uint16_t len);
extern struct { u8 b0; struct { u8 f0 : 4; u8 addrChanged : 1; u8 f5 : 3; } b1; } g_sysFlags;
extern u8 g_modbusAddr, g_sofarFc44Value, g_fc38Len;   /* 0x2007C0EB 0x2007C0A4 */
extern u8 g_fc38Data[];   /* 0x10000E48 */
extern void ModbusAddr_Save(void), Ee_Save2A(void), EeB00_Save(void);

/* 0x36800 - FC 0x38: addr 38 xx xx n <n bytes> crc: store n bytes in g_fc38Data, save, echo */
u8 Sofar_Fn38_Handler(u8 *req, u8 *resp)
{
	u8 n;
	if (Modbus_CrcMismatch(req, req[4] + 5))
		return 0;
#ifndef __CC_ARM
	/* Bug of the original, fixed in the Community Edition: the block holds 100 bytes, the frame
	 * can carry up to 119. A longer block is refused (no reply), like a frame with a bad CRC. */
	if (req[4] > 100)
		return 0;
#endif
	g_fc38Len = req[4];
	MemCopy16(g_fc38Data, req + 5, g_fc38Len);
	EeB00_Save();
	n = req[4] + 7;
	MemCopy16(resp, req, n);
	return n;
}

/* 0x37078 - FC 0x39: set the Modbus address (1 byte at [5], <= 99), no reply */
u8 Sofar_Fn39_Handler(u8 *req, u8 *resp)
{
	u8 v;
	u8 r = 0;
	if (Modbus_CrcMismatch(req, 6))
		return 0;
	v = req[5];
	if (v <= 99) {
		g_modbusAddr = v;
		ModbusAddr_Save();
		g_sysFlags.b1.addrChanged = 1;
	}
	return r;
}

/* 0x3695C - FC 0x44: set g_sofarFc44Value (EEPROM 0x2A) to [5] = 10..15, echo */
u8 Sofar_Fn44_Handler(u8 *req, u8 *resp)
{
	u8 v;
	if (Modbus_CrcMismatch(req, 6))
		return 0;
	v = req[5];
	if (v < 10 || v > 15)
		return 0;
	g_sofarFc44Value = v;
	Ee_Save2A();
	MemCopy16(resp, req, 8);
	return 8;
}

extern u8 g_epsMode, g_language, g_sofarFc46Value;   /* 0x2007C0EC */
extern uint16_t g_sofarFc47Value;   /* 0x2007C0F6 */
extern void EpsMode_Save(void), Language_Save(void), Ee_Save2B(void), Ee_Save2E(void);

/* 0x36914 - FC 0x41: EPS mode, [6..7] = 0x0055 enables, anything else disables (0xAA); echo 10 */
u8 Sofar_Fn41_Handler(u8 *req, u8 *resp)
{
	u8 v;
	u8 n = 0;
	if (Modbus_CrcMismatch(req, 8))
		return 0;
	v = req[7];
	if (req[6] == 0 && v == 0x55)
		g_epsMode = v;
	else
		g_epsMode = SETTING_OFF;
	EpsMode_Save();
	MemCopy16(resp, req, 10);
	n = 10;
	return n;
}

/* 0x370F4 - FC 0x43: language [5] < 10, echo */
u8 Sofar_Fn43_Handler(u8 *req, u8 *resp)
{
	u8 v;
	if (Modbus_CrcMismatch(req, 6))
		return 0;
	v = req[5];
	if (v < 10) {
		g_language = v;
		Language_Save();
	}
	MemCopy16(resp, req, 8);
	return 8;
}

/* 0x370BC - FC 0x46: g_sofarFc46Value (EEPROM 0x2B) = [5] <= 7, echo */
u8 Sofar_Fn46_Handler(u8 *req, u8 *resp)
{
	u8 v;
	if (Modbus_CrcMismatch(req, 6))
		return 0;
	v = req[5];
	if (v > 7)
		return 0;
	g_sofarFc46Value = v;
	Ee_Save2B();
	MemCopy16(resp, req, 8);
	return 8;
}

/* 0x36C08 - FC 0x47: g_sofarFc47Value (EEPROM 0x2E) = [4..5] <= 500 or 0xAAAA, echo */
u8 Sofar_Fn47_Handler(u8 *req, u8 *resp)
{
	uint16_t v;
	if (Modbus_CrcMismatch(req, 6))
		return 0;
	v = (req[4] << 8) | req[5];
	if (v > 500 && v != 0xAAAA)
		return 0;
	g_sofarFc47Value = v;
	Ee_Save2E();
	MemCopy16(resp, req, 8);
	return 8;
}

extern u8 g_sofarFc36Value;   /* 0x2007C0A3 */
extern uint16_t Modbus_CRC16(u8 *buf, u8 len);
extern void Ee_Save27(void);
extern void MemFill(void *p, u8 v, uint16_t n);
extern u8 ILink_Req80Locked(u8 *data), ILink_Req81Locked(u8 *data), ILink_Req82Locked(u8 *data), ILink_Req83Locked(u8 *data);   /* 0x236FC 0x23B44 0x23F50 0x23C00 */

/* 0x37128 - FC 0x36: g_sofarFc36Value (EEPROM 0x27) = [5], echo */
u8 Sofar_Fn36_Handler(u8 *req, u8 *resp)
{
	u8 n;
	if (Modbus_CrcMismatch(req, 6))
		return 0;
	g_sofarFc36Value = req[5];
	Ee_Save27();
	n = 8;
	MemCopy16(resp, req, n);
	return n;
}

/* 0x3715C - FC 0x01 from the service address 0x88: DSP link commands 0x42 / 0x41 / 0x61 / 0x62 */
u8 Sofar_Fn01_Handler(u8 *req)
{
	u8 r;
	if (Modbus_CrcMismatch(req, 6))
		return 0;
	if (req[0] != MODBUS_ADDR_SOFAR)
		return 0;
	if (req[2] != 1)
		return 0;
	if (req[3] == 0x42) {
		if (req[4] != 0)
			return 0;
		ILink_Req80Locked(req + 5);
	} else if (req[3] == 0x41) {
		ILink_Req81Locked(req + 4);
	} else if (req[3] == 0x61) {
		ILink_Req82Locked(req + 4);
	} else if (req[3] == 0x62) {
		ILink_Req83Locked(req + 4);
	}
	r = 0;
	return r;
}

/* 0x371C8 - FC 0x37: read back the 100-byte block of FC 0x38 (unused bytes 0xFF) */
u8 Sofar_Fn37_Handler(u8 *req, u8 *resp)
{
	u8 n;
	uint16_t crc;
	if (Modbus_CrcMismatch(req, 6))
		return 0;
	n = 100;
	resp[0] = g_modbusAddr;
	resp[1] = 0x37;
	resp[2] = n;
#ifndef __CC_ARM
	/* Bug of the original, fixed in the Community Edition: MemFill counts down from its length
	 * before testing it, so a length of 0 (block of exactly 100 bytes) fills 65536 bytes, and a
	 * stored length above 100 gives a negative count. Both wrote 0xFF over the RAM behind the
	 * reply buffer; Modbus stopped answering afterwards. */
	{
		u8 len = g_fc38Len > 100 ? 100 : g_fc38Len;
		MemCopy16(resp + 3, g_fc38Data, len);
		if (len < 100)
			MemFill(resp + 3 + len, 0xFF, 100 - len);
	}
#else
	MemCopy16(resp + 3, g_fc38Data, g_fc38Len);
	MemFill(resp + 3 + g_fc38Len, 0xFF, 100 - g_fc38Len);
#endif
	crc = Modbus_CRC16(resp, resp[2] + 3);
	resp[n + 3] = crc >> 8;
	resp[n + 4] = crc;
	n = resp[2] + 5;
	return n;
}

/* 0x37240 - FC 0x35: read g_sofarFc36Value */
u8 Sofar_Fn35_Handler(u8 *req, u8 *resp)
{
	u8 n;
	uint16_t crc;
	if (Modbus_CrcMismatch(req, 6))
		return 0;
	n = 1;
	resp[0] = g_modbusAddr;
	resp[1] = 0x35;
	resp[2] = n;
	resp[3] = g_sofarFc36Value;
	crc = Modbus_CRC16(resp, resp[2] + 3);
	resp[n + 3] = crc >> 8;
	resp[n + 4] = crc;
	n = resp[2] + 5;
	return n;
}

extern void Sofar_Fn21_Data(u8 *data);
extern u8 ILink_WriteParam3ALocked(u8 *data);   /* 0x24184 */

/* 0x504E0 - FC 0x21: write registers 0x2000..0x200F (data handed to Sofar_Fn21_Data), echo */
u8 Sofar_Fn21_Handler(u8 *req, u8 *resp)
{
	uint16_t n;
	uint16_t reg;
	u8 len;
	n = req[4];
	n <<= 8;
	n |= req[5];
	len = 6 + n * 2;
	if (Modbus_CrcMismatch(req, len))
		return 0;
	len = n * 2;
	reg = req[2];
	reg <<= 8;
	reg |= req[3];
	if (reg >= 0x2000 && reg <= 0x200F) {
		if (reg + n > 0x2010)
			return 0;
		Sofar_Fn21_Data(req + 6);
	} else {
		return 0;
	}
	len = len + 8;
	MemCopy16(resp, req, len);
	return len;
}

/* 0x5038C - FC 0x07: write registers 0x3000..0x301F = DSP parameter block 0x3A, echo */
u8 Sofar_Fn07_Handler(u8 *req, u8 *resp)
{
	uint16_t n;
	uint16_t reg;
	u8 len;
	u8 r;
	n = req[4];
	n <<= 8;
	n |= req[5];
	len = 6 + n * 2;
	if (Modbus_CrcMismatch(req, len))
		return 0;
	len = n * 2;
	reg = req[2];
	reg <<= 8;
	reg |= req[3];
	if (reg >= 0x3000 && reg <= 0x301F) {
		if (reg + n > 0x3020)
			return 0;
	} else {
		return 0;
	}
	r = ILink_WriteParam3ALocked(req + 6);
	if (r)
		return 0;
	len = len + 8;
	MemCopy16(resp, req, len);
	return len;
}

extern u8 likely_Energy_SetHourly(u8 *d), likely_Energy_SetDaily(u8 *d), likely_Energy_SetMonthly(u8 *d), likely_Energy_SetTotal(u8 *d), likely_Energy_SetYearly(u8 *d);

/* 0x50412 - FC 0x51: write one of the settings blocks 0x6000..0x6004, echo */
u8 Sofar_Fn51_Handler(u8 *req, u8 *resp)
{
	u8 len;
	uint16_t reg;
	u8 r = 0;
	reg = req[2];
	reg <<= 8;
	reg |= req[3];
	len = req[5] + 6;
	if (Modbus_CrcMismatch(req, len))
		return 0;
	switch (reg) {
	case 0x6000: r = likely_Energy_SetHourly(req + 5); break;
	case 0x6001: r = likely_Energy_SetDaily(req + 5); break;
	case 0x6002: r = likely_Energy_SetMonthly(req + 5); break;
	case 0x6003: r = likely_Energy_SetTotal(req + 5); break;
	case 0x6004: r = likely_Energy_SetYearly(req + 4); break;
	default: r = 1;
	}
	if (r)
		return 0;
	len = req[5] + 8;
	MemCopy16(resp, req, len);
	return len;
}

extern u8 g_productSN[], g_countryCode;
extern void CountryCode_Save(void), LogicIf_Default(void);

/* 0x3684C - FC 0x40: set the country code [5] (some codes are refused; codes 1/15/23/32 and
 * 50..99 become 0x83 unless the serial number starts with 'Z'); echo 8 */
u8 Sofar_Fn40_Handler(u8 *req, u8 *resp)
{
	u8 cc;
	u8 n = 0;
	if (Modbus_CrcMismatch(req, 6))
		return 0;
	if (req[5] > 49 && req[5] < 100)
		return 0;
	cc = req[5];
	if (g_productSN[0] != 'Z' && (cc == 1 || cc == 15 || cc == 23 || cc == 32))
		cc = 0x83;
	if (cc >= 50 && cc <= 99)
		cc = 0x83;
	if (cc >= 110 && cc < 116)
		return 0;
	if (cc > 117 && cc <= 127)
		return 0;
	if (cc >= 100 && cc <= 104)
		return 0;
	if (cc < 130 && cc != 34 && cc != 35 && cc != 36 && cc != 37 && cc != 38 && cc != 40
	    && cc != 41 && cc != 42 && cc != 44 && cc != 46 && cc != 47 && cc != 48) {
		g_countryCode = cc;
		CountryCode_Save();
		LogicIf_Default();
		n = 8;
	} else {
		n = 0;
	}
	return n;
}


extern u8 Log_ReadDayFile(u8 *q, u8 *out), Log_ReadMonthFile(u8 *q, u8 *out), Log_ReadYearFile(u8 *q, u8 *out);

/* 0x419EC - FC 0x60: read a record from the SD card logs: register 0x7000 / 0x7002 (48 bytes)
 * or 0x7001 (62 bytes); 1 from the reader = not found, no reply */
/* NOT 1:1 (Sofar_Fn60_Handler): the result r and crc are in r8 / r9 swapped (original: r in r9, crc in r8). Both are callee-saved, pushed and popped by the same push / pop, and every instruction is the original with r8 and r9 exchanged (tools/deadregs.py --rename r8:r9 SAFE) */
u8 Sofar_Fn60_Handler(u8 *req, u8 *resp)
{
	u8 n;
	uint16_t reg;
	uint16_t crc;
	u8 r = 0;
	if (Modbus_CrcMismatch(req, 7))
		return 0;
	reg = req[2];
	reg <<= 8;
	reg |= req[3];
	switch (reg) {
	case 0x7000:
		r = Log_ReadDayFile(req + 4, resp + 3);
		if (r == 1)
			return 0;
		n = 0x30;
		break;
	case 0x7001:
		r = Log_ReadMonthFile(req + 4, resp + 3);
		if (r == 1)
			return 0;
		n = 0x3E;
		break;
	case 0x7002:
		r = Log_ReadYearFile(req + 4, resp + 3);
		if (r == 1)
			return 0;
		n = 0x30;
		break;
	default:
		return 0;
	}
	resp[0] = g_modbusAddr;
	resp[1] = 0x60;
	resp[2] = n;
	crc = Modbus_CRC16(resp, resp[2] + 3);
	resp[n + 3] = crc >> 8;
	resp[n + 4] = crc;
	n = resp[2] + 5;
	return n;
}
