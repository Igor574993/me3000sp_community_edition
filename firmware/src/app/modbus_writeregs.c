/* 0x35EFC - Modbus FC 0x10 write multiple registers: each register through
 * Modbus_WriteHoldingReg; exception 0x90 with code 2 (too long), 3 (CRC) or the write's code */
#include <stdint.h>
#include "me3k/modbus.h"
#include "me3k/as_built.h"
ME3K_AS_BUILT(int, Modbus_CrcMismatch_int, Modbus_CrcMismatch, (const uint8_t *buf, uint8_t len));   /* defined returning uint8_t; see me3k/as_built.h */

#define u8  uint8_t
#define u16 uint16_t

extern u8 g_modbusAddr;

u8 Modbus_WriteRegs(u8 *rx, u8 *tx)
{
	u16 crc;
	u8 i;
	u8 n;
	int cnt;
	int reg;
	u8 err = 0;
	u16 a;                 /* no register left: kept on the stack */

	if (rx[6] >= 0x8D) {
		err = 2;
		goto fail;
	}
	n = rx[6] + 9;
	if (Modbus_CrcMismatch_int(rx, n - 2)) {
		err = 3;
		goto fail;
	}
	reg = rx[2] << 8 | rx[3];
	cnt = rx[4] << 8 | rx[5];
	n = rx[6] < cnt * 2 ? rx[6] : cnt * 2;
	for (i = 0; i + 1 < n; i += 2) {
		a = reg + (i >> 1);
		err = Modbus_WriteHoldingReg(a, rx[i + 7] << 8 | rx[i + 8]);
		if (err != 0)
			goto fail;
	}
	tx[0] = g_modbusAddr;
	tx[1] = 0x10;
	tx[2] = rx[2];
	tx[3] = rx[3];
	tx[4] = rx[4];
	tx[5] = rx[5];
	crc = Modbus_CRC16(tx, 6);
	tx[6] = crc >> 8;
	tx[7] = crc;
	n = 8;
	return n;
fail:
	tx[0] = g_modbusAddr;
	tx[1] = 0x90;
	tx[2] = err;
	crc = Modbus_CRC16(tx, 3);
	tx[3] = crc >> 8;
	tx[4] = crc;
	n = 5;
	return n;
}
