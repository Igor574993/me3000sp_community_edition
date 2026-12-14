/* Number drawing for the editors: NumEdit_t passed by value. */
#include <stdint.h>
#include "menu.h"
#include "me3k/lcd.h"
#include "me3k/util.h"

/* 0x26948 - draw e.value right-aligned in the width of e.max, with e.dec decimals and e.unit */
int NumEdit_DrawValue(NumEdit_t e)
{
	uint8_t inv = 0;
	uint8_t w = 0;
	int ok = 1;
	uint32_t p;
	uint8_t i;
	p = 10;
	w = 1;
	for (i = 0; i < 10; i++)
	{
		if ((uint32_t)e.max < p)
			break;
		w++;
		p *= 10;
	}
	if (e.dec == 0)
		LCD_Printf(e.col, e.row, inv, "%*d%s", w, e.value, e.unit);
	else
	{
		p = PowU32(10, e.dec);
		LCD_Printf(e.col, e.row, inv, "%*d.%0*d%s", w - e.dec, (uint32_t)e.value / p, e.dec, (uint32_t)e.value % p, e.unit);
	}
	return ok;
}
