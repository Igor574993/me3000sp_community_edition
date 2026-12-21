/* 0x35660 - Sofar FC 0x63: registers 0xA230..0xA7CA (at most 0x30) = 6 groups of 0xF0, each
 * 5 blocks of 0x2B registers; the block goes to Sofar_Fn63_Record (rx, tx, group, block) */
#include <stdint.h>
#include "me3k_enums.h"
#include "me3k/modbus.h"
#include "me3k/util.h"
#include "me3k/battery.h"

uint8_t Sofar_Fn63_BatClusters(uint8_t *rx, uint8_t *tx)
{
	int reg;
	uint8_t k;
	uint8_t g;
	int cnt;
	uint8_t r;

	cnt = rx[4] << 8 | rx[5];
	if (cnt > 0x30)
		return 0;
	reg = rx[2] << 8 | rx[3];
	if (reg >= REG_BATT_CLUSTER(0, 0) && reg <= REG_BATT_CLUSTER(5, 4) + BATT_CLUSTER_REGS - 1) {
		if (reg >= REG_BATT_CLUSTER(0, 0) && reg <= REG_BATT_CLUSTER(0, 4) + BATT_CLUSTER_REGS - 1) {
			g = 0;
			if (reg >= REG_BATT_CLUSTER(0, 0) && reg <= REG_BATT_CLUSTER(0, 0) + BATT_CLUSTER_REGS - 1)
				k = 0;
			else if (reg >= REG_BATT_CLUSTER(0, 1) && reg <= REG_BATT_CLUSTER(0, 1) + BATT_CLUSTER_REGS - 1)
				k = 1;
			else if (reg >= REG_BATT_CLUSTER(0, 2) && reg <= REG_BATT_CLUSTER(0, 2) + BATT_CLUSTER_REGS - 1)
				k = 2;
			else if (reg >= REG_BATT_CLUSTER(0, 3) && reg <= REG_BATT_CLUSTER(0, 3) + BATT_CLUSTER_REGS - 1)
				k = 3;
			else if (reg >= REG_BATT_CLUSTER(0, 4) && reg <= REG_BATT_CLUSTER(0, 4) + BATT_CLUSTER_REGS - 1)
				k = 4;
			else
				return 0;
		} else if (reg >= REG_BATT_CLUSTER(1, 0) && reg <= REG_BATT_CLUSTER(1, 4) + BATT_CLUSTER_REGS - 1) {
			g = 1;
			if (reg >= REG_BATT_CLUSTER(1, 0) && reg <= REG_BATT_CLUSTER(1, 0) + BATT_CLUSTER_REGS - 1)
				k = 0;
			else if (reg >= REG_BATT_CLUSTER(1, 1) && reg <= REG_BATT_CLUSTER(1, 1) + BATT_CLUSTER_REGS - 1)
				k = 1;
			else if (reg >= REG_BATT_CLUSTER(1, 2) && reg <= REG_BATT_CLUSTER(1, 2) + BATT_CLUSTER_REGS - 1)
				k = 2;
			else if (reg >= REG_BATT_CLUSTER(1, 3) && reg <= REG_BATT_CLUSTER(1, 3) + BATT_CLUSTER_REGS - 1)
				k = 3;
			else if (reg >= REG_BATT_CLUSTER(1, 4) && reg <= REG_BATT_CLUSTER(1, 4) + BATT_CLUSTER_REGS - 1)
				k = 4;
			else
				return 0;
		} else if (reg >= REG_BATT_CLUSTER(2, 0) && reg <= REG_BATT_CLUSTER(2, 4) + BATT_CLUSTER_REGS - 1) {
			g = 2;
			if (reg >= REG_BATT_CLUSTER(2, 0) && reg <= REG_BATT_CLUSTER(2, 0) + BATT_CLUSTER_REGS - 1)
				k = 0;
			else if (reg >= REG_BATT_CLUSTER(2, 1) && reg <= REG_BATT_CLUSTER(2, 1) + BATT_CLUSTER_REGS - 1)
				k = 1;
			else if (reg >= REG_BATT_CLUSTER(2, 2) && reg <= REG_BATT_CLUSTER(2, 2) + BATT_CLUSTER_REGS - 1)
				k = 2;
			else if (reg >= REG_BATT_CLUSTER(2, 3) && reg <= REG_BATT_CLUSTER(2, 3) + BATT_CLUSTER_REGS - 1)
				k = 3;
			else if (reg >= REG_BATT_CLUSTER(2, 4) && reg <= REG_BATT_CLUSTER(2, 4) + BATT_CLUSTER_REGS - 1)
				k = 4;
			else
				return 0;
		} else if (reg >= REG_BATT_CLUSTER(3, 0) && reg <= REG_BATT_CLUSTER(3, 4) + BATT_CLUSTER_REGS - 1) {
			g = 3;
			if (reg >= REG_BATT_CLUSTER(3, 0) && reg <= REG_BATT_CLUSTER(3, 0) + BATT_CLUSTER_REGS - 1)
				k = 0;
			else if (reg >= REG_BATT_CLUSTER(3, 1) && reg <= REG_BATT_CLUSTER(3, 1) + BATT_CLUSTER_REGS - 1)
				k = 1;
			else if (reg >= REG_BATT_CLUSTER(3, 2) && reg <= REG_BATT_CLUSTER(3, 2) + BATT_CLUSTER_REGS - 1)
				k = 2;
			else if (reg >= REG_BATT_CLUSTER(3, 3) && reg <= REG_BATT_CLUSTER(3, 3) + BATT_CLUSTER_REGS - 1)
				k = 3;
			else if (reg >= REG_BATT_CLUSTER(3, 4) && reg <= REG_BATT_CLUSTER(3, 4) + BATT_CLUSTER_REGS - 1)
				k = 4;
			else
				return 0;
		} else if (reg >= REG_BATT_CLUSTER(4, 0) && reg <= REG_BATT_CLUSTER(4, 4) + BATT_CLUSTER_REGS - 1) {
			g = 4;
			if (reg >= REG_BATT_CLUSTER(4, 0) && reg <= REG_BATT_CLUSTER(4, 0) + BATT_CLUSTER_REGS - 1)
				k = 0;
			else if (reg >= REG_BATT_CLUSTER(4, 1) && reg <= REG_BATT_CLUSTER(4, 1) + BATT_CLUSTER_REGS - 1)
				k = 1;
			else if (reg >= REG_BATT_CLUSTER(4, 2) && reg <= REG_BATT_CLUSTER(4, 2) + BATT_CLUSTER_REGS - 1)
				k = 2;
			else if (reg >= REG_BATT_CLUSTER(4, 3) && reg <= REG_BATT_CLUSTER(4, 3) + BATT_CLUSTER_REGS - 1)
				k = 3;
			else if (reg >= REG_BATT_CLUSTER(4, 4) && reg <= REG_BATT_CLUSTER(4, 4) + BATT_CLUSTER_REGS - 1)
				k = 4;
			else
				return 0;
		} else if (reg >= REG_BATT_CLUSTER(5, 0) && reg <= REG_BATT_CLUSTER(5, 4) + BATT_CLUSTER_REGS - 1) {
			g = 5;
			if (reg >= REG_BATT_CLUSTER(5, 0) && reg <= REG_BATT_CLUSTER(5, 0) + BATT_CLUSTER_REGS - 1)
				k = 0;
			else if (reg >= REG_BATT_CLUSTER(5, 1) && reg <= REG_BATT_CLUSTER(5, 1) + BATT_CLUSTER_REGS - 1)
				k = 1;
			else if (reg >= REG_BATT_CLUSTER(5, 2) && reg <= REG_BATT_CLUSTER(5, 2) + BATT_CLUSTER_REGS - 1)
				k = 2;
			else if (reg >= REG_BATT_CLUSTER(5, 3) && reg <= REG_BATT_CLUSTER(5, 3) + BATT_CLUSTER_REGS - 1)
				k = 3;
			else if (reg >= REG_BATT_CLUSTER(5, 4) && reg <= REG_BATT_CLUSTER(5, 4) + BATT_CLUSTER_REGS - 1)
				k = 4;
			else
				return 0;
		} else {
			return 0;
		}
		r = Sofar_Fn63_Record(rx, tx, g, k);
	} else {
		return 0;
	}
	return r;
}

					 /* 92 bytes; a uint16_t member >> 8 gives ldrh+asrs, an int16 one
									ldrh+ubfx (the byte store drops the sign) */

#define R g_sofarFn63Recs[g][k]

/* 0x35114 - Sofar FC 0x63 reply: record [g][k] as big-endian registers */
uint8_t Sofar_Fn63_Record(uint8_t *rx, uint8_t *tx, uint8_t g, uint8_t k)
{
	uint8_t t[2] = {0};
	int cnt;
	uint8_t n;
	uint8_t len;
	uint8_t i;
	uint16_t crc;

	cnt = rx[4] << 8 | rx[5];
	if (Modbus_CrcMismatch(rx, MB_HEAD_LEN))
		return 0;
	n = cnt * 2;
	tx[0] = rx[0];
	tx[1] = rx[1];
	tx[2] = n;
	n = 3;
	tx[n++] = R.v04 >> 24;
	tx[n++] = R.v04 >> 16;
	tx[n++] = R.v04 >> 8;
	tx[n++] = R.v04;
	len = 20;
	MemCopy16(&tx[n], R.name, len);
	n += len;
	len = 16;
	for (i = 0; i < len; i++) {
		MemCopy16(t, (uint8_t *)&R.likely_cellV[i], 2);
		tx[n++] = t[1];
		tx[n++] = t[0];
	}
	tx[n++] = R.w3e >> 8;
	tx[n++] = R.w3e;
	tx[n++] = R.w40 >> 8;
	tx[n++] = R.w40;
	len = 4;
	for (i = 0; i < len; i++) {
		MemCopy16(t, (uint8_t *)&R.likely_temp[i], 2);
		tx[n++] = t[1];
		tx[n++] = t[0];
	}
	tx[n++] = R.w4a >> 8;
	tx[n++] = R.w4a;
	tx[n++] = R.w4c >> 8;
	tx[n++] = R.w4c;
	tx[n++] = R.w08 >> 8;
	tx[n++] = R.w08;
	tx[n++] = R.w4e >> 8;
	tx[n++] = R.w4e;
	tx[n++] = R.w50 >> 8;
	tx[n++] = R.w50;
	tx[n++] = R.w52 >> 8;
	tx[n++] = R.w52;
	tx[n++] = R.b55;
	tx[n++] = R.b54;
	tx[n++] = R.b57;
	tx[n++] = R.b56;
	tx[n++] = 0;
	tx[n++] = R.b58;
	tx[n++] = 0;
	tx[n++] = 0;
	tx[n++] = 0;
	tx[n++] = 0;
	tx[n++] = 0;
	tx[n++] = 0;
	tx[n++] = 0;
	tx[n++] = 0;
	tx[n++] = 0;
	tx[n++] = 0;
	crc = Modbus_CRC16(tx, n);
	tx[n++] = crc >> 8;
	tx[n++] = crc;
	return n;
}

#define Q g_batModules[b]

/* 0x35A50 - Sofar FC 0x62 reply: record b as big-endian registers */
uint8_t Sofar_Fn62_Record(uint8_t *rx, uint8_t *tx, uint8_t b)
{
	uint8_t t[2] = {0};
	int cnt;
	uint8_t n;
	uint8_t len;
	uint8_t i;
	uint16_t crc;

	cnt = rx[4] << 8 | rx[5];
	if (Modbus_CrcMismatch(rx, MB_HEAD_LEN))
		return 0;
	n = cnt * 2;
	tx[0] = rx[0];
	tx[1] = rx[1];
	tx[2] = n;
	n = 3;
tx[n++] = Q.v04 >> 24 & 0xFF;      /* the mask moves the value to r1 (Sofar_Fn63_Record has none) */
	tx[n++] = Q.v04 >> 16;
	tx[n++] = Q.v04 >> 8;
	tx[n++] = Q.v04;
	len = 20;
	MemCopy16(&tx[n], Q.name, len);
	n += len;
	len = 16;
	for (i = 0; i < len; i++) {
		MemCopy16(t, (uint8_t *)&Q.likely_cellV[i], 2);
		tx[n++] = t[1];
		tx[n++] = t[0];
	}
	tx[n++] = (unsigned)Q.w3e >> 8;
	tx[n++] = Q.w3e;
	tx[n++] = (unsigned)Q.w40 >> 8;
	tx[n++] = Q.w40;
	len = 4;
	for (i = 0; i < len; i++) {
		MemCopy16(t, (uint8_t *)&Q.likely_temp[i], 2);
		tx[n++] = t[1];
		tx[n++] = t[0];
	}
	tx[n++] = Q.w4a >> 8;
	tx[n++] = Q.w4a;
	tx[n++] = Q.w4c >> 8;
	tx[n++] = Q.w4c;
	tx[n++] = Q.w08 >> 8;
	tx[n++] = Q.w08;
	tx[n++] = (unsigned)Q.w4e >> 8;
	tx[n++] = Q.w4e;
	tx[n++] = (unsigned)Q.w50 >> 8;
	tx[n++] = Q.w50;
	tx[n++] = (unsigned)Q.w52 >> 8;
	tx[n++] = Q.w52;
	tx[n++] = Q.b54;
	tx[n++] = Q.b55;
	tx[n++] = Q.b57;
	tx[n++] = Q.b56;
	tx[n++] = Q.b59;
	tx[n++] = Q.b58;
	tx[n++] = 0;
	tx[n++] = Q.b5a;
	crc = Modbus_CRC16(tx, n);
	tx[n++] = crc >> 8;
	tx[n++] = crc;
	return n;
}