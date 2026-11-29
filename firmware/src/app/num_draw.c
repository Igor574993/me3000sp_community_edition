/* Number drawing for the editors: NumEdit_t passed by value. */
#include <stdint.h>
#include "menu.h"

#define u8  uint8_t
#define u32 uint32_t

extern int LCD_Printf(u8 col, u8 row, u8 inv, const char *fmt, ...);
extern u32 PowU32(u32 base, u8 exp);   /* base ** exp */

/* 0x26948 - draw e.value right-aligned in the width of e.max, with e.dec decimals and e.unit */
int NumEdit_DrawValue(NumEdit_t e)
{
	u8 inv = 0;
	u8 w = 0;
	int ok = 1;
	u32 p;
	u8 i;
	p = 10;
	w = 1;
	for (i = 0; i < 10; i++)
	{
		if ((u32)e.max < p)
			break;
		w++;
		p *= 10;
	}
	if (e.dec == 0)
		LCD_Printf(e.col, e.row, inv, "%*d%s", w, e.value, e.unit);
	else
	{
		p = PowU32(10, e.dec);
		LCD_Printf(e.col, e.row, inv, "%*d.%0*d%s", w - e.dec, (u32)e.value / p, e.dec, (u32)e.value % p, e.unit);
	}
	return ok;
}
