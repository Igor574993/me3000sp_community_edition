/* CRC-16/CCITT with reflected bytes (0x50822, 0x5091E): the widespread CRC16_CCITT example code.
 * The bit reversal helpers are in crc16_invert.c. */
#include <stdint.h>

void InvertUint8(unsigned char *dBuf, unsigned char *srcBuf);
void InvertUint16(unsigned short *dBuf, unsigned short *srcBuf);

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

/* 0x5097A - fill n bytes */
void MemFill(uint8_t *p, uint8_t v, uint16_t n)
{
	do
	{
		*p++ = v;
	} while (--n);
}
