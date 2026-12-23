/* 0x3737C - TOU editor: check value v of field f (2 and 5: power <= 3000, the others BCD-less
 * hh:mm with hh <= 23, mm <= 59) and split it into the editor digits; 1 = invalid.
 * CE_MODIFIED: no caller left (CE_Timing_WritePending, gcc/port/ce_menu.c) */
#include <stdint.h>
#include "me3k/ui.h"

/* NO BIN MATCH, SAME EFFECT (TouEdit_SplitValue): the original keeps a redundant sxtb after every '% 10' before the strb (8 bytes more) */
uint8_t TouEdit_SplitValue(uint8_t f, int16_t v)
{
	if (f == 2 || f == 5) {
		if (v > 3000)
			return 1;
	} else if ((v >> 8) > 23 || (uint8_t)v > 59) {
		return 1;
	}
	switch (f) {
	case 0:
		g_touEditDigits[0] = (int8_t)((v >> 8) / 10);
		g_touEditDigits[1] = (int8_t)((v >> 8) % 10);
		g_touEditDigits[2] = (int8_t)((uint8_t)v / 10);
		g_touEditDigits[3] = (int8_t)((uint8_t)v % 10);
		break;
	case 1:
		g_touEditDigits[4] = (int8_t)((v >> 8) / 10);
		g_touEditDigits[5] = (int8_t)((v >> 8) % 10);
		g_touEditDigits[6] = (int8_t)((uint8_t)v / 10);
		g_touEditDigits[7] = (int8_t)((uint8_t)v % 10);
		break;
	case 3:
		g_touEditDigits[0xC] = (int8_t)((v >> 8) / 10);
		g_touEditDigits[0xD] = (int8_t)((v >> 8) % 10);
		g_touEditDigits[0xE] = (int8_t)((uint8_t)v / 10);
		g_touEditDigits[0xF] = (int8_t)((uint8_t)v % 10);
		break;
	case 4:
		g_touEditDigits[0x10] = (int8_t)((v >> 8) / 10);
		g_touEditDigits[0x11] = (int8_t)((v >> 8) % 10);
		g_touEditDigits[0x12] = (int8_t)((uint8_t)v / 10);
		g_touEditDigits[0x13] = (int8_t)((uint8_t)v % 10);
		break;
	case 2:
		g_touEditDigits[0xB] = (int8_t)(v % 10);
		g_touEditDigits[0xA] = (int8_t)(v / 10 % 10);
		g_touEditDigits[9] = (int8_t)(v / 100 % 10);
		g_touEditDigits[8] = (int8_t)(v / 1000);
		break;
	case 5:
		g_touEditDigits[0x17] = (int8_t)(v % 10);
		g_touEditDigits[0x16] = (int8_t)(v / 10 % 10);
		g_touEditDigits[0x15] = (int8_t)(v / 100 % 10);
		g_touEditDigits[0x14] = (int8_t)(v / 1000);
		break;
	default:
		return 1;
	}
	return 0;
}
