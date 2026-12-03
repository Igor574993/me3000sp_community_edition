/* Info pages: a label with its value right-aligned below (Info_LabelValue). */
#include <stdint.h>
#include <stdio.h>
#include "me3k_enums.h"
#include "me3k/lcd.h"
#include "me3k/ui.h"

/* 0x1D1DC - "label:" on row 2n-1, the value right-aligned below; both branches are the same */
/* NO BIN MATCH, SAME EFFECT (Info_LabelValue): callee-saved register order of the parameters / locals differs; 4 bytes larger */
void Info_LabelValue(const char *label, const char *val, uint8_t flag, uint8_t n)
{
	uint8_t row;
	char buf[0x38];
	row = n * 2 - 1;
	if (flag)
	{
		sprintf(buf, "%s:", label);
		LCD_DrawTextAligned(ALIGN_LEFT, 0, row, buf, 0);
		sprintf(buf, "%s", val);
		LCD_DrawTextAligned(ALIGN_RIGHT, 0, row + 1, buf, 0);
	}
	else
	{
		sprintf(buf, "%s:", label);
		LCD_DrawTextAligned(ALIGN_LEFT, 0, row, buf, 0);
		sprintf(buf, "%s", val);
		LCD_DrawTextAligned(ALIGN_RIGHT, 0, row + 1, buf, 0);
	}
}

