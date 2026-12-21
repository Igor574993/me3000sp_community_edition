/* Date / time editor drawing. */
#include <stdint.h>
#include "menu.h"
#include "me3k/clock.h"
#include "me3k/lcd.h"
#include "me3k/ui.h"

/* 0x26D7C - draw "20yy-mm-dd hh:mm:ss" with the selected digit inverted */
void DateEdit_Draw(void)
{
	uint8_t i;
	uint8_t pos;
	uint8_t row = 3;
	uint8_t g[28];
	g[0] = GLYPH_BLANK;
	g[1] = GLYPH_BLANK;
	g[2] = 2;
	g[3] = 0;
	g[4] = g_dateEditDigits[0];
	g[5] = g_dateEditDigits[1];
	g[6] = GLYPH_MINUS;
	g[7] = g_dateEditDigits[2];
	g[8] = g_dateEditDigits[3];
	g[9] = GLYPH_MINUS;
	g[10] = g_dateEditDigits[4];
	g[11] = g_dateEditDigits[5];
	g[12] = GLYPH_BLANK;
	g[13] = g_dateEditDigits[6];
	g[14] = g_dateEditDigits[7];
	g[15] = GLYPH_COLON;
	g[16] = g_dateEditDigits[8];
	g[17] = g_dateEditDigits[9];
	g[18] = GLYPH_COLON;
	g[19] = g_dateEditDigits[10];
	g[20] = g_dateEditDigits[11];
	g[21] = GLYPH_BLANK;
	g[22] = GLYPH_BLANK;
	g[23] = GLYPH_BLANK;
	g[24] = GLYPH_BLANK;
	g[25] = GLYPH_BLANK;
	g[26] = GLYPH_BLANK;
	pos = 3;
	switch (g_menuSel)
	{
	case 0: pos = 4; break;
	case 1: pos = 5; break;
	case 2: pos = 7; break;
	case 3: pos = 8; break;
	case 4: pos = 10; break;
	case 5: pos = 11; break;
	case 6: pos = 13; break;
	case 7: pos = 14; break;
	case 8: pos = 16; break;
	case 9: pos = 17; break;
	case 10: pos = 19; break;
	case 11: pos = 20; break;
	default: break;
	}
	if (g_sysFlags.b2.inWizard)
		LCD_DrawText(0, 0, k_wizardSteps[g_wizardStep].title[g_language], 0);
	for (i = 0; i < 27; i++)
	{
		if (i == pos)
			LCD_PutGlyphInv(i, row, g[i]);
		else
			LCD_PutGlyph(i, row, g[i]);
	}
}

/* 0x2DED8 - open the date/time editor: split the clock into 12 digits (yy mm dd hh mm ss), keep
 * a copy of the clock, install the digit handlers and draw */
void DateEdit_Open(void)
{
	uint8_t i;
	g_dateEditDigits[0] = g_clockBcd.year >> 4;
	g_dateEditDigits[1] = g_clockBcd.year & 0xF;
	g_dateEditDigits[2] = g_clockBcd.month >> 4;
	g_dateEditDigits[3] = g_clockBcd.month & 0xF;
	g_dateEditDigits[4] = g_clockBcd.day >> 4;
	g_dateEditDigits[5] = g_clockBcd.day & 0xF;
	g_dateEditDigits[6] = g_clockBcd.hour >> 4;
	g_dateEditDigits[7] = g_clockBcd.hour & 0xF;
	g_dateEditDigits[8] = g_clockBcd.min >> 4;
	g_dateEditDigits[9] = g_clockBcd.min & 0xF;
	g_dateEditDigits[10] = g_clockBcd.sec >> 4;
	g_dateEditDigits[11] = g_clockBcd.sec & 0xF;
	g_menuLast = 11;
	g_menuSel = 0;
	LCD_Clear();
	g_clockSaved = g_clockBcd;
	for (i = 0; i < 12; i++) {
		g_menu[i].back = Wizard_DateStep;
		g_menu[i].ok = DateEdit_Ok;
		g_menu[i].up = DateEdit_Up;
		g_menu[i].down = DateEdit_Down;
	}
	DateEdit_Draw();
}

/* 0x33074 - "Set Time" screen: the date/time editor with its own Back */
void Menu_SetTime(void)
{
	uint8_t i;
	NAV_PUSH_SEL();
	g_dateEditDigits[0] = g_clockBcd.year >> 4;
	g_dateEditDigits[1] = g_clockBcd.year & 0xF;
	g_dateEditDigits[2] = g_clockBcd.month >> 4;
	g_dateEditDigits[3] = g_clockBcd.month & 0xF;
	g_dateEditDigits[4] = g_clockBcd.day >> 4;
	g_dateEditDigits[5] = g_clockBcd.day & 0xF;
	g_dateEditDigits[6] = g_clockBcd.hour >> 4;
	g_dateEditDigits[7] = g_clockBcd.hour & 0xF;
	g_dateEditDigits[8] = g_clockBcd.min >> 4;
	g_dateEditDigits[9] = g_clockBcd.min & 0xF;
	g_dateEditDigits[10] = g_clockBcd.sec >> 4;
	g_dateEditDigits[11] = g_clockBcd.sec & 0xF;
	g_menuLast = 11;
	g_menuSel = 0;
	LCD_Clear();
	g_clockSaved = g_clockBcd;
	for (i = 0; i < 12; i++) {
		g_menu[i].back = SetTime_Back;
		g_menu[i].ok = DateEdit_Ok;
		g_menu[i].up = DateEdit_Up;
		g_menu[i].down = DateEdit_Down;
	}
	LCD_DrawText(0, 0, g_txtSetCountry[4][g_language], 0);
	DateEdit_Draw();
}

/* 0x331E0 - date/time editor Down: the selected BCD digit -1 (not below 0, month / day units
 * not below 1 with a 0 tens digit) */
void DateEdit_Down(void)
{
	uint8_t d = g_dateEditDigits[g_menuSel];
	uint8_t ok = 0;

	switch (g_menuSel) {
	case 0:
	case 1:
		if (d > 0) {
			if (g_menuSel == 0)
				g_clockSaved.b[6] -= 0x10;
			else
				g_clockSaved.b[6]--;
			g_dateEditDigits[g_menuSel]--;
		}
		break;
	case 2:
		if (d > 0) {
			g_clockSaved.b[5] -= 0x10;
			g_dateEditDigits[g_menuSel]--;
		}
		break;
	case 3:
		if (g_clockSaved.b[5] / 16 == 0) {
			if (d > 1) {
				g_clockSaved.b[5]--;
				g_dateEditDigits[g_menuSel]--;
			}
		} else if (d > 0) {
			g_clockSaved.b[5]--;
			g_dateEditDigits[g_menuSel]--;
		}
		break;
	case 4:
		if (d > 0) {
			g_clockSaved.b[4] -= 0x10;
			g_dateEditDigits[g_menuSel]--;
		}
		break;
	case 5:
		if (g_clockSaved.b[4] / 16 == 0) {
			if (d > 1)
				ok = 1;
		} else if (d > 0) {
			ok = 1;
		}
		if (ok == 1) {
			g_clockSaved.b[4]--;
			g_dateEditDigits[g_menuSel]--;
		}
		break;
	case 6:
		if (d > 0) {
			g_clockSaved.b[2] -= 0x10;
			g_dateEditDigits[g_menuSel]--;
		}
		break;
	case 7:
		if (d > 0) {
			g_clockSaved.b[2]--;
			g_dateEditDigits[g_menuSel]--;
		}
		break;
	case 8:
		if (d > 0) {
			g_clockSaved.b[1] -= 0x10;
			g_dateEditDigits[g_menuSel]--;
		}
		break;
	case 9:
		if (d > 0) {
			g_clockSaved.b[1]--;
			g_dateEditDigits[g_menuSel]--;
		}
		break;
	case 10:
		if (d > 0) {
			g_clockSaved.b[0] -= 0x10;
			g_dateEditDigits[g_menuSel]--;
		}
		break;
	case 11:
		if (d > 0) {
			g_clockSaved.b[0]--;
			g_dateEditDigits[g_menuSel]--;
		}
		break;
	default:
		break;
	}
	DateEdit_Draw();
}

/* 0x333C4 - date/time editor Up: the selected BCD digit +1 within the month / day (leap year,
 * 30-day months) / hour / minute limits */
void DateEdit_Up(void)
{
	uint8_t d = g_dateEditDigits[g_menuSel];
	uint8_t ok = 0;

	switch (g_menuSel) {
	case 0:
	case 1:
		if (d < 9) {
			if (g_menuSel == 0)
				g_clockSaved.b[6] += 0x10;
			else
				g_clockSaved.b[6]++;
			g_dateEditDigits[g_menuSel]++;
		}
		break;
	case 2:
		if (d == 0) {
			g_clockSaved.b[5] += 0x10;
			g_dateEditDigits[g_menuSel]++;
		}
		break;
	case 3:
		if (g_clockSaved.b[5] / 16 == 0 || (g_clockSaved.b[5] / 16 == 1 && d < 2))
		if (g_dateEditDigits[g_menuSel] < 9) {
			g_clockSaved.b[5]++;
			g_dateEditDigits[g_menuSel]++;
		}
		break;
	case 4:
		if (g_clockSaved.b[5] == 2) {
			if (d < 2)
				ok = 1;
		} else if (d < 3) {
			ok = 1;
		}
		if (ok == 1) {
			g_clockSaved.b[4] += 0x10;
			g_dateEditDigits[g_menuSel]++;
		}
		break;
	case 5:
		if (g_clockSaved.b[4] / 16 == 0) {
			if (d < 9)
				ok = 1;
		} else {
			switch (g_clockSaved.b[5]) {
			case 2:
				if (Bcd_IsLeapYear(g_clockSaved.b[6]) == 0) {
					if (g_clockSaved.b[4] / 16 == 1) {
						if (d < 9)
							ok = 1;
					} else if (g_clockSaved.b[4] / 16 == 2) {
						if (d < 8)
							ok = 1;
					}
				} else if (g_clockSaved.b[4] / 16 == 1 || g_clockSaved.b[4] / 16 == 2) {
					if (d < 9)
						ok = 1;
				}
				break;
			case 4:
			case 6:
			case 9:
			case 0x11:
				if (g_clockSaved.b[4] / 16 == 1 || g_clockSaved.b[4] / 16 == 2) {
					if (d < 9)
						ok = 1;
				}
				break;
			default:
				if (g_clockSaved.b[4] / 16 == 1 || g_clockSaved.b[4] / 16 == 2) {
					if (d < 9)
						ok = 1;
				} else if (g_clockSaved.b[4] / 16 == 3) {
					if (d == 0)
						ok = 1;
				}
				break;
			}
		}
		if (ok == 1) {
			g_clockSaved.b[4]++;
			g_dateEditDigits[g_menuSel]++;
		}
		break;
	case 6:
		if (d < 2) {
			g_clockSaved.b[2] += 0x10;
			g_dateEditDigits[g_menuSel]++;
		}
		break;
	case 7:
		if (g_clockSaved.b[2] / 16 < 2) {
			if (d < 9)
				ok = 1;
		} else if (g_clockSaved.b[2] / 16 == 2) {
			if (d < 3)
				ok = 1;
		}
		if (ok == 1) {
			g_clockSaved.b[2]++;
			g_dateEditDigits[g_menuSel]++;
		}
		break;
	case 8:
		if (d < 5) {
			g_clockSaved.b[1] += 0x10;
			g_dateEditDigits[g_menuSel]++;
		}
		break;
	case 9:
		if (d < 9) {
			g_clockSaved.b[1]++;
			g_dateEditDigits[g_menuSel]++;
		}
		break;
	case 10:
		if (d < 5) {
			g_clockSaved.b[0] += 0x10;
			g_dateEditDigits[g_menuSel]++;
		}
		break;
	case 11:
		if (d < 9) {
			g_clockSaved.b[0]++;
			g_dateEditDigits[g_menuSel]++;
		}
		break;
	default:
		break;
	}
	DateEdit_Draw();
}
