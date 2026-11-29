/* 0x35660 - Sofar FC 0x63: registers 0xA230..0xA7CA (at most 0x30) = 6 groups of 0xF0, each
 * 5 blocks of 0x2B registers; the block goes to Sofar_Fn63_Record (rx, tx, group, block) */
#include <stdint.h>

#define u8  uint8_t
#define u16 uint16_t

extern u8 Sofar_Fn63_Record(u8 *rx, u8 *tx, u8 group, u8 block);   /* 0x35114 */

u8 Sofar_Fn63_Handler(u8 *rx, u8 *tx)
{
	int reg;
	u8 k;
	u8 g;
	int cnt;
	u8 r;

	cnt = rx[4] << 8 | rx[5];
	if (cnt > 0x30)
		return 0;
	reg = rx[2] << 8 | rx[3];
	if (reg >= 0xA230 && reg <= 0xA7CA) {
		if (reg >= 0xA230 && reg <= 0xA31A) {
			g = 0;
			if (reg >= 0xA230 && reg <= 0xA25A)
				k = 0;
			else if (reg >= 0xA260 && reg <= 0xA28A)
				k = 1;
			else if (reg >= 0xA290 && reg <= 0xA2BA)
				k = 2;
			else if (reg >= 0xA2C0 && reg <= 0xA2EA)
				k = 3;
			else if (reg >= 0xA2F0 && reg <= 0xA31A)
				k = 4;
			else
				return 0;
		} else if (reg >= 0xA320 && reg <= 0xA40A) {
			g = 1;
			if (reg >= 0xA320 && reg <= 0xA34A)
				k = 0;
			else if (reg >= 0xA350 && reg <= 0xA37A)
				k = 1;
			else if (reg >= 0xA380 && reg <= 0xA3AA)
				k = 2;
			else if (reg >= 0xA3B0 && reg <= 0xA3DA)
				k = 3;
			else if (reg >= 0xA3E0 && reg <= 0xA40A)
				k = 4;
			else
				return 0;
		} else if (reg >= 0xA410 && reg <= 0xA4FA) {
			g = 2;
			if (reg >= 0xA410 && reg <= 0xA43A)
				k = 0;
			else if (reg >= 0xA440 && reg <= 0xA46A)
				k = 1;
			else if (reg >= 0xA470 && reg <= 0xA49A)
				k = 2;
			else if (reg >= 0xA4A0 && reg <= 0xA4CA)
				k = 3;
			else if (reg >= 0xA4D0 && reg <= 0xA4FA)
				k = 4;
			else
				return 0;
		} else if (reg >= 0xA500 && reg <= 0xA5EA) {
			g = 3;
			if (reg >= 0xA500 && reg <= 0xA52A)
				k = 0;
			else if (reg >= 0xA530 && reg <= 0xA55A)
				k = 1;
			else if (reg >= 0xA560 && reg <= 0xA58A)
				k = 2;
			else if (reg >= 0xA590 && reg <= 0xA5BA)
				k = 3;
			else if (reg >= 0xA5C0 && reg <= 0xA5EA)
				k = 4;
			else
				return 0;
		} else if (reg >= 0xA5F0 && reg <= 0xA6DA) {
			g = 4;
			if (reg >= 0xA5F0 && reg <= 0xA61A)
				k = 0;
			else if (reg >= 0xA620 && reg <= 0xA64A)
				k = 1;
			else if (reg >= 0xA650 && reg <= 0xA67A)
				k = 2;
			else if (reg >= 0xA680 && reg <= 0xA6AA)
				k = 3;
			else if (reg >= 0xA6B0 && reg <= 0xA6DA)
				k = 4;
			else
				return 0;
		} else if (reg >= 0xA6E0 && reg <= 0xA7CA) {
			g = 5;
			if (reg >= 0xA6E0 && reg <= 0xA70A)
				k = 0;
			else if (reg >= 0xA710 && reg <= 0xA73A)
				k = 1;
			else if (reg >= 0xA740 && reg <= 0xA76A)
				k = 2;
			else if (reg >= 0xA770 && reg <= 0xA79A)
				k = 3;
			else if (reg >= 0xA7A0 && reg <= 0xA7CA)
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

typedef struct {
	uint32_t v00;
	uint32_t v04;            /* +0x04 */
	int16_t  w08;            /* +0x08 */
	uint8_t  name[20];       /* +0x0A */
	uint16_t w1e[16];        /* +0x1E */
	uint16_t s3e;            /* +0x3E */
	uint16_t s40;            /* +0x40 */
	uint16_t w42[4];         /* +0x42 */
	int16_t  w4a;            /* +0x4A */
	int16_t  w4c;            /* +0x4C */
	uint16_t s4e;            /* +0x4E */
	uint16_t s50;            /* +0x50 */
	uint16_t s52;            /* +0x52 */
	uint8_t  b54, b55, b56, b57, b58;
} Fn63Rec_t;                     /* 92 bytes; a u16 member >> 8 gives ldrh+asrs, an int16 one
                                    ldrh+ubfx (the byte store drops the sign) */
extern Fn63Rec_t g_sofarFn63Recs[6][5];   /* 0x2007F8E8 */
extern int Modbus_CrcMismatch(const u8 *p, u8 len);
extern u16 Modbus_CRC16(u8 *p, u8 len);
extern void MemCopy16(uint8_t *dst, uint8_t *src, uint16_t len);

#define R g_sofarFn63Recs[g][k]

/* 0x35114 - Sofar FC 0x63 reply: record [g][k] as big-endian registers */
u8 Sofar_Fn63_Record(u8 *rx, u8 *tx, u8 g, u8 k)
{
	u8 t[2] = {0};
	int cnt;
	u8 n;
	u8 len;
	u8 i;
	u16 crc;

	cnt = rx[4] << 8 | rx[5];
	if (Modbus_CrcMismatch(rx, 6))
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
		MemCopy16(t, (u8 *)&R.w1e[i], 2);
		tx[n++] = t[1];
		tx[n++] = t[0];
	}
	tx[n++] = R.s3e >> 8;
	tx[n++] = R.s3e;
	tx[n++] = R.s40 >> 8;
	tx[n++] = R.s40;
	len = 4;
	for (i = 0; i < len; i++) {
		MemCopy16(t, (u8 *)&R.w42[i], 2);
		tx[n++] = t[1];
		tx[n++] = t[0];
	}
	tx[n++] = R.w4a >> 8;
	tx[n++] = R.w4a;
	tx[n++] = R.w4c >> 8;
	tx[n++] = R.w4c;
	tx[n++] = R.w08 >> 8;
	tx[n++] = R.w08;
	tx[n++] = R.s4e >> 8;
	tx[n++] = R.s4e;
	tx[n++] = R.s50 >> 8;
	tx[n++] = R.s50;
	tx[n++] = R.s52 >> 8;
	tx[n++] = R.s52;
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


typedef struct {
	uint32_t v00;
	uint32_t v04;            /* +0x04 */
	int16_t  w08;            /* +0x08 */
	uint8_t  name[20];       /* +0x0A */
	uint16_t w1e[16];        /* +0x1E */
	uint16_t s3e;            /* +0x3E */
	uint16_t s40;            /* +0x40 */
	uint16_t w42[4];         /* +0x42 */
	int16_t  w4a;            /* +0x4A */
	int16_t  w4c;            /* +0x4C */
	uint16_t s4e;            /* +0x4E */
	uint16_t s50;            /* +0x50 */
	uint16_t s52;            /* +0x52 */
	uint8_t  b54, b55, b56, b57, b58, b59, b5a;
	uint8_t  pad5b[9];
} Fn62Rec_t;                     /* 100 bytes; the u16 fields here are read as (unsigned)x >> 8 */
extern Fn62Rec_t g_batModules[6];   /* 0x2007F5C8 */

#define Q g_batModules[b]

/* 0x35A50 - Sofar FC 0x62 reply: record b as big-endian registers */
u8 Sofar_Fn62_Record(u8 *rx, u8 *tx, u8 b)
{
	u8 t[2] = {0};
	int cnt;
	u8 n;
	u8 len;
	u8 i;
	u16 crc;

	cnt = rx[4] << 8 | rx[5];
	if (Modbus_CrcMismatch(rx, 6))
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
		MemCopy16(t, (u8 *)&Q.w1e[i], 2);
		tx[n++] = t[1];
		tx[n++] = t[0];
	}
	tx[n++] = (unsigned)Q.s3e >> 8;
	tx[n++] = Q.s3e;
	tx[n++] = (unsigned)Q.s40 >> 8;
	tx[n++] = Q.s40;
	len = 4;
	for (i = 0; i < len; i++) {
		MemCopy16(t, (u8 *)&Q.w42[i], 2);
		tx[n++] = t[1];
		tx[n++] = t[0];
	}
	tx[n++] = Q.w4a >> 8;
	tx[n++] = Q.w4a;
	tx[n++] = Q.w4c >> 8;
	tx[n++] = Q.w4c;
	tx[n++] = Q.w08 >> 8;
	tx[n++] = Q.w08;
	tx[n++] = (unsigned)Q.s4e >> 8;
	tx[n++] = Q.s4e;
	tx[n++] = (unsigned)Q.s50 >> 8;
	tx[n++] = Q.s50;
	tx[n++] = (unsigned)Q.s52 >> 8;
	tx[n++] = Q.s52;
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