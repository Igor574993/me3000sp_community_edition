/* 0x40E10 - Modbus FC 0x10. A 6-byte frame with a valid CRC is Sofar's clock read
 * (register 0x8000 = RTC time, 0x8001 = likely_g_lastDateStamp, 7 BCD bytes); anything else is a
 * normal "write multiple registers" (Modbus_WriteRegs), not answered for address 0 / 0x88. */
#include <stdint.h>
#include "me3k_enums.h"

#define u8 uint8_t

extern u8 Modbus_CrcMismatch(u8 *buf, u8 len);
extern uint16_t Modbus_CRC16(u8 *buf, u8 len);
extern void MemCopy16(u8 *dst, u8 *src, uint16_t len);
extern u8 Modbus_WriteRegs(u8 *req, u8 *resp);
extern u8 g_modbusAddr;
extern u8 g_clockBcd[7], likely_g_lastDateStamp[7];   /* 0x2007C0A6 0x2007C0B4 */

u8 Modbus_Fn10_Handler(u8 *req, u8 *resp)
{
	u8 n;
	uint16_t crc;
	uint16_t reg;
	if (Modbus_CrcMismatch(req, 6)) {
		n = Modbus_WriteRegs(req, resp);
		if (req[0] == MODBUS_ADDR_SOFAR || req[0] == MODBUS_ADDR_BROADCAST)
			n = 0;
		return n;
	}
	reg = req[2];
	reg <<= 8;
	reg |= req[3];
	switch (reg) {
	case 0x8000: MemCopy16(resp + 3, g_clockBcd, 7); break;
	case 0x8001: MemCopy16(resp + 3, likely_g_lastDateStamp, 7); break;
	default: return 0;
	}
	n = 7;
	resp[0] = g_modbusAddr;
	resp[1] = 0x10;
	resp[2] = n;
	crc = Modbus_CRC16(resp, resp[2] + 3);
	resp[n + 3] = crc >> 8;
	resp[n + 4] = crc;
	n = resp[2] + 5;
	return n;
}
