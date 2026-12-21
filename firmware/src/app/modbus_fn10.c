/* 0x40E10 - Modbus FC 0x10. A frame with register count 0 (8 bytes, the receiver's length) and a
 * valid CRC over its 6 bytes is Sofar's clock read (register 0x8000 = RTC time, 0x8001 =
 * g_lastDateStamp, 7 BCD bytes; other registers: no reply); anything else is a normal "write
 * multiple registers" (Modbus_WriteRegs), not answered for address 0 / 0x88. */
#include <stdint.h>
#include "me3k_enums.h"
#include "me3k/modbus.h"
#include "me3k/util.h"
#include "me3k/clock.h"

uint8_t Modbus_Fn10_Handler(uint8_t *req, uint8_t *resp)
{
	uint8_t n;
	uint16_t crc;
	uint16_t reg;
	/* CE_MODIFIED: Sofar's tested the CRC alone, so a write whose byte count and first data byte
	 * happened to equal the CRC of its first 6 bytes was taken for a clock read: no reply, not
	 * written. A clock read has register count 0. */
	if (req[4] != 0 || req[5] != 0 || Modbus_CrcMismatch(req, MB_HEAD_LEN)) {
		n = Modbus_WriteRegs(req, resp);
		if (req[0] == MODBUS_ADDR_SOFAR || req[0] == MODBUS_ADDR_BROADCAST)
			n = 0;
		return n;
	}
	reg = req[2];
	reg <<= 8;
	reg |= req[3];
	switch (reg) {
	case REG_CLOCK: MemCopy16(resp + 3, g_clockBcd.b, 7); break;
	case REG_DATE_STAMP: MemCopy16(resp + 3, g_lastDateStamp, 7); break;
	default: return 0;
	}
	n = 7;
	resp[0] = g_modbusAddr;
	resp[1] = MBFN_WRITE_REGS;
	resp[2] = n;
	crc = Modbus_CRC16(resp, resp[2] + 3);
	resp[n + 3] = crc >> 8;
	resp[n + 4] = crc;
	n = resp[2] + 5;
	return n;
}
