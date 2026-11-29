/* Date / time editor drawing. */
#include <stdint.h>
#include "menu.h"

#define u8 uint8_t

extern u8 g_dateEditDigits[12];   /* 0x10005114 edited date/time digits */
extern u8 g_wizardStep;       /* 0x2007C247 country index */
extern const struct { void (*fn)(void); const char *name[11]; } k_wizardSteps[];   /* setup wizard steps */
extern void LCD_PutGlyph(u8 col, u8 row, u8 idx), LCD_PutGlyphInv(u8 col, u8 row, u8 idx);

/* 0x26D7C - draw "20yy-mm-dd hh:mm:ss" with the selected digit inverted */
void DateEdit_Draw(void)
{
	u8 i;
	u8 pos;
	u8 row = 3;
	u8 g[28];
	g[0] = 13;
	g[1] = 13;
	g[2] = 2;
	g[3] = 0;
	g[4] = g_dateEditDigits[0];
	g[5] = g_dateEditDigits[1];
	g[6] = 11;
	g[7] = g_dateEditDigits[2];
	g[8] = g_dateEditDigits[3];
	g[9] = 11;
	g[10] = g_dateEditDigits[4];
	g[11] = g_dateEditDigits[5];
	g[12] = 13;
	g[13] = g_dateEditDigits[6];
	g[14] = g_dateEditDigits[7];
	g[15] = 12;
	g[16] = g_dateEditDigits[8];
	g[17] = g_dateEditDigits[9];
	g[18] = 12;
	g[19] = g_dateEditDigits[10];
	g[20] = g_dateEditDigits[11];
	g[21] = 13;
	g[22] = 13;
	g[23] = 13;
	g[24] = 13;
	g[25] = 13;
	g[26] = 13;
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
	if (g_sysFlags.f2_3)
		LCD_DrawText(0, 0, k_wizardSteps[g_wizardStep].name[g_language], 0);
	for (i = 0; i < 27; i++)
	{
		if (i == pos)
			LCD_PutGlyphInv(i, row, g[i]);
		else
			LCD_PutGlyph(i, row, g[i]);
	}
}
extern u8 g_clockBcd[14];   /* 0x2007C0A6 BCD clock sec, min, hour, wday, day, month, year; +7 saved copy */
typedef struct { u8 b[7]; } Clock7_t;
extern Clock7_t g_clockSaved;      /* 0x2007C0AD */
extern void Wizard_DateStep(void), DateEdit_Ok(void), DateEdit_Up(void), DateEdit_Down(void);   /* 0x2E994 */
extern void LCD_Clear(void);

/* 0x2DED8 - open the date/time editor: split the clock into 12 digits (yy mm dd hh mm ss), keep
 * a copy of the clock, install the digit handlers and draw */
void DateEdit_Open(void)
{
	u8 i;
	g_dateEditDigits[0] = g_clockBcd[6] >> 4;
	g_dateEditDigits[1] = g_clockBcd[6] & 0xF;
	g_dateEditDigits[2] = g_clockBcd[5] >> 4;
	g_dateEditDigits[3] = g_clockBcd[5] & 0xF;
	g_dateEditDigits[4] = g_clockBcd[4] >> 4;
	g_dateEditDigits[5] = g_clockBcd[4] & 0xF;
	g_dateEditDigits[6] = g_clockBcd[2] >> 4;
	g_dateEditDigits[7] = g_clockBcd[2] & 0xF;
	g_dateEditDigits[8] = g_clockBcd[1] >> 4;
	g_dateEditDigits[9] = g_clockBcd[1] & 0xF;
	g_dateEditDigits[10] = g_clockBcd[0] >> 4;
	g_dateEditDigits[11] = g_clockBcd[0] & 0xF;
	g_menuLast = 11;
	g_menuSel = 0;
	LCD_Clear();
	g_clockSaved = *(Clock7_t *)g_clockBcd;
	for (i = 0; i < 12; i++) {
		g_menu[i].back = Wizard_DateStep;
		g_menu[i].ok = DateEdit_Ok;
		g_menu[i].up = DateEdit_Up;
		g_menu[i].down = DateEdit_Down;
	}
	DateEdit_Draw();
}

extern const char *g_txtSetCountry[][10];   /* 0x2007D020 */
extern void SetTime_Back(void);   /* 0x331B0 */
extern u8 LCD_DrawText(u8 col, u8 row, const char *s, u8 inv);

/* 0x33074 - "Set Time" screen: the date/time editor with its own Back */
void Menu_SetTime(void)
{
	u8 i;
	NAV_PUSH_SEL();
	g_dateEditDigits[0] = g_clockBcd[6] >> 4;
	g_dateEditDigits[1] = g_clockBcd[6] & 0xF;
	g_dateEditDigits[2] = g_clockBcd[5] >> 4;
	g_dateEditDigits[3] = g_clockBcd[5] & 0xF;
	g_dateEditDigits[4] = g_clockBcd[4] >> 4;
	g_dateEditDigits[5] = g_clockBcd[4] & 0xF;
	g_dateEditDigits[6] = g_clockBcd[2] >> 4;
	g_dateEditDigits[7] = g_clockBcd[2] & 0xF;
	g_dateEditDigits[8] = g_clockBcd[1] >> 4;
	g_dateEditDigits[9] = g_clockBcd[1] & 0xF;
	g_dateEditDigits[10] = g_clockBcd[0] >> 4;
	g_dateEditDigits[11] = g_clockBcd[0] & 0xF;
	g_menuLast = 11;
	g_menuSel = 0;
	LCD_Clear();
	g_clockSaved = *(Clock7_t *)g_clockBcd;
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
	u8 d = g_dateEditDigits[g_menuSel];
	u8 ok = 0;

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

extern u8 Bcd_IsLeapYear(u8 x);   /* 0x1BEF0 */

/* 0x333C4 - date/time editor Up: the selected BCD digit +1 within the month / day (leap year,
 * 30-day months) / hour / minute limits */
void DateEdit_Up(void)
{
	u8 d = g_dateEditDigits[g_menuSel];
	u8 ok = 0;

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
