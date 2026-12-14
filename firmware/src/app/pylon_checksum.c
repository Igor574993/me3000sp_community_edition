/* Sofar application code: Pylontech RS485 frame checksum (spec "CHKSUM"):
 * sum of the ASCII characters after '~' and before CHKSUM, modulo 65536, inverted, plus one. */
#include <stdint.h>
#include "me3k/battery.h"

/* 0x0003A568 */
uint16_t Pylon_FrameChecksum(uint8_t *buf, uint16_t len)
{
	uint16_t sum = 0;
	uint16_t i;

	for (i = 0; i < len; i++)
	{
		sum += buf[i];
	}
	sum = ~(sum % 65536) + 1;   /* assigning back to sum (not returning the expression) is what matches */
	return sum;
}
