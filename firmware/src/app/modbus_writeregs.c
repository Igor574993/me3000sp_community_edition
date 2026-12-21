/* 0x35EFC - Modbus FC 0x10 write multiple registers: each register through
 * Modbus_WriteHoldingReg; exception 0x90 with code 2 (too long), 3 (CRC) or the write's code */
#include <stdint.h>
#include "me3k_enums.h"
#include "me3k/modbus.h"
#include "me3k/as_built.h"
ME3K_AS_BUILT(int, Modbus_CrcMismatch_int, Modbus_CrcMismatch, (const uint8_t *buf, uint8_t len));   /* defined returning uint8_t; see me3k/as_built.h */

uint8_t Modbus_WriteRegs(uint8_t *rx, uint8_t *tx)
{
	uint16_t crc;
	uint8_t i;
	uint8_t n;
	int cnt;
	int reg;
	uint8_t err = 0;
	uint16_t a;                 /* no register left: kept on the stack */

	if (rx[6] >= 0x8D) {
		err = MB_EX_BAD_REG;
		goto fail;
	}
	n = rx[6] + 9;
	if (Modbus_CrcMismatch_int(rx, n - 2)) {
		err = MB_EX_BAD_VALUE;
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
	tx[1] = MBFN_WRITE_REGS;
	tx[2] = rx[2];
	tx[3] = rx[3];
	tx[4] = rx[4];
	tx[5] = rx[5];
	crc = Modbus_CRC16(tx, MB_HEAD_LEN);
	tx[6] = crc >> 8;
	tx[7] = crc;
	n = MB_REQ_LEN;
	return n;
fail:
	tx[0] = g_modbusAddr;
	tx[1] = MBFN_ERROR | MBFN_WRITE_REGS;
	tx[2] = err;
	crc = Modbus_CRC16(tx, 3);
	tx[3] = crc >> 8;
	tx[4] = crc;
	n = 5;
	return n;
}
