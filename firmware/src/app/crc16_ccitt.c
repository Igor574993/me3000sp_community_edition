/* CRC-16/CCITT with reflected bytes (0x50822, 0x5091E): the widespread CRC16_CCITT example code.
 * The bit reversal helpers are in crc16_invert.c. */
#include <stdint.h>
#include "me3k/util.h"


/* 0x50822 - CRC-16/KERMIT style (init 0, reflected in and out) */
unsigned short CRC16_CCITT(unsigned char *puchMsg, unsigned int usDataLen)
{
	unsigned short wCRCin = 0x0000;
	unsigned short wCPoly = 0x1021;
	unsigned char wChar = 0;
	unsigned char i = 0;
	while (usDataLen--)
	{
		wChar = *(puchMsg++);
		InvertUint8(&wChar, &wChar);
		wCRCin ^= (wChar << 8);
		for (i = 0; i < 8; i++)
		{
			if (wCRCin & 0x8000)
				wCRCin = (wCRCin << 1) ^ wCPoly;
			else
				wCRCin = wCRCin << 1;
		}
	}
	InvertUint16(&wCRCin, &wCRCin);
	return (wCRCin);
}

/* 0x5091E - the same with a caller-given start value and no output reflection */
unsigned short CRC16_CCITT_Seed(unsigned char *puchMsg, unsigned int usDataLen, unsigned short wCRCin)
{
	unsigned short wCPoly = 0x1021;
	unsigned char wChar = 0;
	unsigned char i = 0;
	while (usDataLen--)
	{
		wChar = *(puchMsg++);
		InvertUint8(&wChar, &wChar);
		wCRCin ^= (wChar << 8);
		for (i = 0; i < 8; i++)
		{
			if (wCRCin & 0x8000)
				wCRCin = (wCRCin << 1) ^ wCPoly;
			else
				wCRCin = wCRCin << 1;
		}
	}
	return (wCRCin);
}

/* 0x5097A - fill n bytes.
 * CE_MODIFIED (bug of the original fixed): the original was do { *p++ = v; } while (--n); which writes before it looks
 * at n, so n = 0 filled 65,536 bytes over the RAM behind the buffer (it happened in the reply to
 * Sofar's Modbus function 0x37, see modbus_sofar_fn3.c). Now n = 0 does nothing; every other
 * length fills the same bytes as before. */
void MemFill(void *dst, uint8_t v, uint16_t n)
{
	uint8_t *p = dst;

	while (n--)
	{
		*p++ = v;
	}
}
