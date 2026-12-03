/* Sofar application code: ASCII-hex helpers used by the Pylontech RS485 protocol
 * (frames are sent as ASCII hex, see docs/pylontech.md). */
#include <stdint.h>
#include "me3k/util.h"

extern const char g_hexDigits[];    /* "0123456789ABCDEF" at 0x0005A0EE */

/* 0x00024BB4 - low nibble -> '0'..'F' */
uint8_t HexNibbleToAscii(uint8_t n)
{
	return g_hexDigits[n & 0x0F];
}
