/* CRC-16/CCITT bit reversal helpers (0x5089E, 0x508C8). The CRC functions that call them are in
 * crc16_ccitt.c: their frames keep the alignment pad, so the callees were in another file. */
#include <stdint.h>
#include "me3k/util.h"

/* 0x508C8 - reverse the bits of a byte */
void InvertUint8(unsigned char *dBuf, unsigned char *srcBuf)
{
	unsigned char tmp = 0;
	unsigned int i;
	for (i = 0; i < 8; i++)
	{
		if (srcBuf[0] & (1 << i))
			tmp |= 1 << (7 - i);
	}
	dBuf[0] = tmp;
}

/* 0x5089E - reverse the bits of a halfword */
void InvertUint16(unsigned short *dBuf, unsigned short *srcBuf)
{
	unsigned short tmp = 0;
	unsigned int i;
	for (i = 0; i < 16; i++)
	{
		if (srcBuf[0] & (1 << i))
			tmp |= 1 << (15 - i);
	}
	dBuf[0] = tmp;
}
