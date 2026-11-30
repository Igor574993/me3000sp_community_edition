/* 0x21024 - home screen refresh (when the screen is shown and not in a menu): page 0 the power
 * flow picture with blinking arrows (directions from the grid / battery power signs), page 1 the
 * values, other pages the CT powers */
#include <stdint.h>
#include "me3k_enums.h"

#define u8 uint8_t

extern struct { u8 b0, b1; struct { u8 shown : 1; u8 f1 : 2; u8 blink : 1; u8 f4 : 4; } b2; } g_stateFlags;   /* 0x100014B0 */
extern struct { u8 b0, b1; struct { u8 f0 : 1; u8 inMenu : 1; u8 f2 : 6; } b2; } g_sysFlags;
extern volatile u8 g_menuSel;
extern struct { uint16_t state; u8 b2[0x16]; int16_t x18; u8 b1a[0x36]; int16_t x50; } g_invStatus;   /* 0x100014D6 */
extern u8 g_uart0ActivityTimer, g_rs485ActivityTimer, g_msgRow, g_homeSel;   /* 0x2007C04D 0x2007C188 0x2007C189 0x2007C213 */
extern void Info_DrawLevelIcon(void), Home_DrawStatus(void), Info_DrawKwAbsF18(void), Info_DrawF5c(void);
extern void Info_DrawKwAbsF5a(void), Info_DrawKwPosF5e(void), Home_DrawDateLine(void);   /* 0x1E490 */
extern void Info_DrawPctLine(void), Info_DrawPctF1e(void), Info_DrawF20(void), Info_DrawHzF1c(void);
extern void Info_DrawPctSel1(void), Info_DrawF50Pos(void), Info_DrawF50Neg(void), Info_DrawSoc(void);
extern void LCD_PctLine(void), Info_DrawTempF36(void), Info_DrawCtPowers(void);
extern void Status_DrawIcons(u8 a, u8 b);
extern void LCD_Icon640CE(u8 x, u8 y, u8 on), LCD_Icon640D5(u8 x, u8 y, u8 on);
extern void LCD_Icon63F86(u8 x, u8 y), LCD_Icon63E33(u8 x, u8 y), LCD_Icon640F4(u8 x, u8 y);
extern void LCD_Icon6416C(u8 x, u8 y), LCD_Bar56(u8 x, u8 y);

#ifndef __CC_ARM
extern void CE_Home_DrawCell(void);
extern int CE_Home_DrawPage(void);
#endif
void Home_Draw(void)
{
	if (!g_stateFlags.b2.shown)
		return;
	if (!g_sysFlags.b2.inMenu)
		return;
#ifndef __CC_ARM
	/* Community Edition: the Pylontech pages after the three original ones (gcc/port/ce_menu.c) */
	if (CE_Home_DrawPage()) {
		g_homeSel = g_menuSel;
		return;
	}
#endif
	if (g_menuSel == 0) {
		Info_DrawLevelIcon();
		if (g_stateFlags.b2.blink) {
			if (g_invStatus.x50 >= 0) {
				LCD_Icon640CE(0x0E, 0x6B, 1);
				LCD_Icon640CE(0x19, 0x6B, 0);
			} else {
				LCD_Icon640D5(0x0E, 0x6B, 0);
				LCD_Icon640D5(0x19, 0x6B, 1);
			}
			LCD_Icon640D5(0x0E, 0x35, 0);
			LCD_Icon640D5(0x19, 0x35, 1);
			if (g_invStatus.x18 >= 0) {
				LCD_Icon640D5(0x36, 0x35, 0);
				LCD_Icon640D5(0x42, 0x35, 1);
			} else {
				LCD_Icon640CE(0x36, 0x35, 1);
				LCD_Icon640CE(0x42, 0x35, 0);
			}
			LCD_Icon640D5(0x36, 0x6B, 0);
			LCD_Icon640D5(0x42, 0x6B, 1);
			g_stateFlags.b2.blink = 0;
		} else {
			if (g_invStatus.x50 >= 0) {
				LCD_Icon640CE(0x0E, 0x6B, 0);
				LCD_Icon640CE(0x19, 0x6B, 1);
			} else {
				LCD_Icon640D5(0x0E, 0x6B, 1);
				LCD_Icon640D5(0x19, 0x6B, 0);
			}
			LCD_Icon640D5(0x19, 0x35, 0);
			LCD_Icon640D5(0x0E, 0x35, 1);
			if (g_invStatus.x18 >= 0) {
				LCD_Icon640D5(0x36, 0x35, 1);
				LCD_Icon640D5(0x42, 0x35, 0);
			} else {
				LCD_Icon640CE(0x36, 0x35, 0);
				LCD_Icon640CE(0x42, 0x35, 1);
			}
			LCD_Icon640D5(0x42, 0x6B, 0);
			LCD_Icon640D5(0x36, 0x6B, 1);
			g_stateFlags.b2.blink = 1;
		}
		Home_DrawStatus();
		Info_DrawKwAbsF18();
		Info_DrawF5c();
		Info_DrawKwAbsF5a();
		Info_DrawKwPosF5e();
		Home_DrawDateLine();
#ifndef __CC_ARM
		CE_Home_DrawCell();   /* Community Edition: highest / lowest cell voltage (gcc/port/ce_menu.c) */
#endif
		Status_DrawIcons(g_rs485ActivityTimer, g_uart0ActivityTimer);
		LCD_Icon63F86(1, 0x27);
		LCD_Icon63E33(0x47, 0x1E);
		LCD_Icon640F4(0x47, 0x5A);
		LCD_Icon6416C(0x20, 0x2D);
		LCD_Bar56(0x0A, 0x38);
		LCD_Bar56(0x32, 0x38);
		LCD_Bar56(0x0A, 0x6E);
		LCD_Bar56(0x32, 0x6E);
	} else if (g_menuSel == 1) {
		g_msgRow = 0;
		switch (g_invStatus.state) {
		case INVSTATE_EPS:
			Info_DrawPctLine();
			break;
		default:
			Info_DrawPctF1e();
			break;
		}
		Info_DrawF20();
		Info_DrawHzF1c();
		Info_DrawPctSel1();
		Info_DrawF50Pos();
		Info_DrawF50Neg();
		Info_DrawSoc();
		LCD_PctLine();
		Info_DrawTempF36();
	} else {
		Info_DrawCtPowers();
	}
	g_homeSel = g_menuSel;
}
