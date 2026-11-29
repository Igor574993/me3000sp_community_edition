/* 0x34E80 - Sofar FC 0x61 handler (own file: g_bms seen as a struct here). */
#include <stdint.h>

#define u8  uint8_t
#define u16 uint16_t

extern u8 Modbus_CrcMismatch(u8 *buf, u8 len);
extern u16 Modbus_CRC16(u8 *buf, u8 len);
extern void MemCopy16(void *dst, const void *src, u16 n);
extern struct { u8 b[0x30]; u16 x30; u8 b32[4]; u8 b36, b37; u16 x38, x3a, x3c, x3e; } g_bms;

extern u8 g_clockBcd[7];   /* 0x2007C0A6 */
extern u8 BcdToBin(u8 b);
extern u8 g_bmsMfrName[8];
extern struct { u8 b[0xC]; u16 x0c; u8 b0e[2]; u16 x10; int16_t x12; u16 x14; } g_pylonCan;
extern u16 g_mbInfoRegs[];

/* 0x34E80 - Sofar FC 0x61 (registers 0xA070..0xA083): time stamp (packed binary), BMS and Pylon
 * battery data */
/* NO BIN MATCH, SAME EFFECT (Sofar_Fn61_Handler): same size; r0/r1 phase of the tx[n++] index temporaries, and asr vs lsr before a strb (only the low byte is stored) */
u8 Sofar_Fn61_Handler(u8 *rx, u8 *tx)
{
	u8 n;
	uint32_t t;
	u16 crc;
	u16 reg;
	u16 cnt;

	cnt = rx[5] | rx[4] << 8;
	if (cnt > 20)
		return 0;
	if (Modbus_CrcMismatch(rx, 6))
		return 0;
	reg = rx[3] | rx[2] << 8;
	if (reg >= 0xA070 && reg <= 0xA083) {
	n = cnt * 2;
	tx[0] = rx[0];
	tx[1] = rx[1];
	tx[2] = n;
	n = 3;
	t = BcdToBin(g_clockBcd[0]) | BcdToBin(g_clockBcd[1]) << 6 | BcdToBin(g_clockBcd[2]) << 12
		| BcdToBin(g_clockBcd[4]) << 17 | BcdToBin(g_clockBcd[5]) << 22 | BcdToBin(g_clockBcd[6]) << 26;
	tx[n++] = t >> 24 & 0xFF;      /* fixes the first store (+0x9A) */
	tx[n++] = (u8)(t >> 16);
	tx[n++] = (u8)(t >> 8);
	tx[n++] = t;
	tx[n++] = (unsigned)g_bms.x38 >> 8;
	tx[n++] = (u8)g_bms.x38;
	MemCopy16(tx + n, g_bmsMfrName, 8);
	n += 8;
	tx[n++] = (unsigned)g_bms.x3a >> 8;
	tx[n++] = (u8)g_bms.x3a;
	tx[n++] = (unsigned)g_bms.x3c >> 8;
	tx[n++] = (u8)g_bms.x3c;
	tx[n++] = g_bms.b36;
	tx[n++] = g_bms.b37;
	tx[n++] = (unsigned)g_bms.x3e >> 8;
	tx[n++] = (u8)g_bms.x3e;
	tx[n++] = (unsigned)g_pylonCan.x10 >> 8;
	tx[n++] = (u8)g_pylonCan.x10;
	tx[n++] = (unsigned)g_pylonCan.x12 >> 8;
	tx[n++] = (u8)g_pylonCan.x12;
	tx[n++] = (unsigned)g_pylonCan.x14 >> 8;
	tx[n++] = (u8)g_pylonCan.x14;
	tx[n++] = (unsigned)g_pylonCan.x0c >> 8;
	tx[n++] = (u8)g_pylonCan.x0c;
	tx[n++] = (unsigned)g_bms.x30 >> 8;
	tx[n++] = (u8)g_bms.x30;
	tx[n++] = (unsigned)g_mbInfoRegs[0x3E] >> 8;
	tx[n++] = (u8)g_mbInfoRegs[0x3E];
	tx[n++] = (unsigned)g_mbInfoRegs[0x3F] >> 8;
	tx[n++] = (u8)g_mbInfoRegs[0x3F];
	tx[n++] = (unsigned)g_mbInfoRegs[0x40] >> 8;
	tx[n++] = (u8)g_mbInfoRegs[0x40];
	tx[n++] = (unsigned)g_mbInfoRegs[0x41] >> 8;
	tx[n++] = (u8)g_mbInfoRegs[0x41];
	crc = Modbus_CRC16(tx, n);
	tx[n++] = crc >> 8;
	tx[n++] = crc;
	} else {
		return 0;
	}
	return n;
}
