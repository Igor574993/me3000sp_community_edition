/* BCD date helpers: BcdToBin (0x5090A) and the day of the week (0x1B924). DayOfWeek keeps a
 * value in r3 across the BcdToBin call, so both are in one file. */
#include <stdint.h>
#include "me3k/clock.h"
#include "me3k/util.h"

#define u8  uint8_t

extern const u8 g_dowMonthOffset[];   /* indexed by month 1..12 */

/* 0x5090A */
u8 BcdToBin(u8 b)
{
	return (b & 0xF) + (b >> 4) * 10;
}

/* 0x1B924 - day of the week 1..7 from a BCD year, a binary month and a BCD day */
u8 Bcd_DayOfWeek(u8 yBcd, u8 mon, u8 dBcd)
{
	u8 y;
	u8 w;
	y = BcdToBin(yBcd);
	if (y >= 96)
		y -= 96;
	else
		y += 4;
	w = y;
	if ((y & 3) == 0 && mon < 3)
		w += 6;
	w = w + (y >> 2);
	w = w % 7;
	w = w + g_dowMonthOffset[mon];
	w = w + BcdToBin(dBcd);
	w = w + 6;
	w = w % 7;
	w = w + 1;
	return w;
}
