/* Sofar application code: ASCII-hex digit parser used by the Pylontech RS485 protocol. */
#include <stdint.h>
#include "me3k/util.h"

/* 0x0001AA1C - '0'..'9', 'A'..'F', 'a'..'f' -> 0..15.
 * Any other character is returned unchanged: the original leaves the result variable
 * uninitialised, and at -O0 it lives in r0, which still holds the argument. */
uint8_t AsciiToHexNibble(uint8_t c)
{
	uint8_t v;

#ifndef __CC_ARM
	v = c;      /* armcc keeps v in r0, which still holds c: a non-hex character comes back unchanged */
#endif
	if ((c >= '0') && (c <= '9'))
	{
		v = c - '0';
	}
	else if ((c >= 'A') && (c <= 'F'))
	{
		v = c - 'A' + 10;
	}
	else if ((c >= 'a') && (c <= 'f'))
	{
		v = c - 'a' + 10;
	}
	return v;
}
