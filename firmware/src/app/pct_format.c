/* 0x58768 - format a ratio in 1/10000 as percent text ("0.00%" .. "99.99%", "100%"); out gets
 * 14 zero bytes first
 * CE_MODIFIED (whole file): the original's __nop() fillers are left out (one cycle each, no timing role). */
#include <stdint.h>
#include "me3k/ui.h"
#include "me3k/util.h"

void Pct_Format(uint32_t v, char *out)
{
	int8_t i = 0;
	uint32_t n = v;
	char d[12] = {0};
	char *p = out;
	for (; i < 14; i++)
		p[i] = 0;
	if (n == 0) {
		MemCopy16(p, "0.00%", 5);
		return;
	}
	if (n >= 10000) {
		MemCopy16(p, "100%", 4);
		return;
	}
	for (i = 3; i >= 0; i--) {
		d[i] = n % 10 + '0';
		n /= 10;
	}
	for (i = 0; d[i] == '0'; i++)
		;
	if (i > 3) {
		MemCopy16(p, "0.00%", 5);
	} else if (i == 3) {
		MemCopy16(p, "0.0", 3);
		MemCopy16(p + 3, &d[3], 1);
		MemCopy16(p + 4, "%", 1);
	} else if (i == 2) {
		MemCopy16(p, "0.", 2);
		MemCopy16(p + 2, &d[2], 2);
		MemCopy16(p + 4, "%", 1);
	} else if (i == 1) {
		MemCopy16(p, &d[1], 1);
		MemCopy16(p + 1, ".", 1);
		MemCopy16(p + 2, &d[2], 2);
		MemCopy16(p + 4, "%", 1);
	} else {
		MemCopy16(p, d, 2);
		MemCopy16(p + 2, ".", 1);
		MemCopy16(p + 3, &d[2], 2);
		MemCopy16(p + 5, "%", 1);
	}
}

/* 0x588BC - format an energy value (1/100 kWh) as "d.ddKWh" with up to 8 integer digits */
void Energy_FormatKwh(uint32_t v, char *out)
{
	int8_t i = 0;
	uint32_t n = v;
	char d[12] = {0};
	char *p = out;
	for (; i < 14; i++)
		p[i] = 0;
	if (n < 10) {
		MemCopy16(p, "0.00KWh", 7);
		return;
	}
	for (i = 9; i >= 0; i--) {
		d[i] = n % 10 + '0';
		n /= 10;
	}
	for (i = 0; d[i] == '0'; i++)
		;
	if (i > 8) {
		MemCopy16(p, "0.00KWh", 7);
	} else if (i == 8) {
		MemCopy16(p, "0.0", 3);
		MemCopy16(p + 3, &d[8], 1);
		MemCopy16(p + 4, "KWh", 3);
	} else if (i == 7) {
		MemCopy16(p, "0.", 2);
		MemCopy16(p + 2, &d[7], 2);
		MemCopy16(p + 4, "KWh", 3);
	} else if (i == 6) {
		MemCopy16(p, &d[6], 1);
		MemCopy16(p + 1, ".", 1);
		MemCopy16(p + 2, &d[7], 2);
		MemCopy16(p + 4, "KWh", 3);
	} else if (i == 5) {
		MemCopy16(p, &d[5], 2);
		MemCopy16(p + 2, ".", 1);
		MemCopy16(p + 3, &d[7], 2);
		MemCopy16(p + 5, "KWh", 3);
	} else if (i == 4) {
		MemCopy16(p, &d[4], 3);
		MemCopy16(p + 3, ".", 1);
		MemCopy16(p + 4, &d[7], 2);
		MemCopy16(p + 6, "KWh", 3);
	} else if (i == 3) {
		MemCopy16(p, &d[3], 4);
		MemCopy16(p + 4, ".", 1);
		MemCopy16(p + 5, &d[7], 2);
		MemCopy16(p + 7, "KWh", 3);
	} else if (i == 2) {
		MemCopy16(p, &d[2], 5);
		MemCopy16(p + 5, ".", 1);
		MemCopy16(p + 6, &d[7], 2);
		MemCopy16(p + 8, "KWh", 3);
	} else if (i == 1) {
		MemCopy16(p, &d[1], 6);
		MemCopy16(p + 6, ".", 1);
		MemCopy16(p + 7, &d[7], 2);
		MemCopy16(p + 9, "KWh", 3);
	} else {
		MemCopy16(p, d, 7);
		MemCopy16(p + 7, ".", 1);
		MemCopy16(p + 8, &d[7], 2);
		MemCopy16(p + 10, "KWh", 3);
	}
}
