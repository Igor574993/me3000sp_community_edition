/* Sofar application code: Modbus RTU CRC-16 and helpers.
 * Modbus_CRC16 is the classic table-driven reference implementation (Modbus over Serial Line spec). */
#include <stdint.h>
#include "me3k/modbus.h"
#include "me3k/util.h"

extern const uint8_t auchCRCHi[256];   /* 0x0005A124 */
extern const uint8_t auchCRCLo[256];   /* 0x0005A224 */

/* 0x0001AFBE - byte copy with 16-bit length. */
void MemCopy16(void *dst, const void *src, uint16_t len)
{
	uint8_t *d = dst;
	const uint8_t *s = src;

	while (len--)
	{
		*d = *s;
		d++;
		s++;
	}
}

/* 0x0001B67C - CRC-16/Modbus over usDataLen bytes; returns (hi << 8) | lo (hi is sent first).
 * Matching note: the separate "uIndex &= 0xFF;" statement is required - it emits the UXTB and
 * also changes armcc's register assignment (hi=r3, lo=r4, len=r5 as in the firmware). */
uint16_t Modbus_CRC16(const uint8_t *puchMsg, uint8_t usDataLen)
{
	uint8_t uchCRCHi = 0xFF;
	uint8_t uchCRCLo = 0xFF;
	unsigned int uIndex;

	while (usDataLen--)
	{
		uIndex = uchCRCHi ^ *puchMsg++;
		uIndex &= 0xFF;
		uchCRCHi = uchCRCLo ^ auchCRCHi[uIndex];
		uchCRCLo = auchCRCLo[uIndex];
	}
	return (uchCRCHi << 8) | uchCRCLo;
}
