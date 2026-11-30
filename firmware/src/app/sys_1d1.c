/* Application functions 0x1D1DC..0x1D333: "label:" / value text pair, status icons. */
#include <stdint.h>
#include <stdio.h>
#include "me3k_enums.h"

#define u8  uint8_t
#define u16 uint16_t

extern void LCD_DrawTextAligned(u8 mode, u8 col, u8 row, const char *s, u8 inv);
extern void LCD_Image32(u8 x, u8 y, const u8 *img);

extern u8 g_meterCtrl;
typedef struct {
	u8 b[0x47];
	struct { u8 f0 : 3; u8 f3 : 1; u8 f4 : 4; } b47;
} Status14d6_t;
extern Status14d6_t g_invStatus;   /* 0x100014D6 */
extern u8 g_iconBlink;   /* 0x2007E151 */
extern const u8 k_iconA[], k_iconB[], k_iconBlank[], k_iconC[];   /* 0x64016 0x64052 0x64092 0x63FDA */

/* 0x1D26C - status icons at x 0 (blinking when both a and the meter are on) and x 0x45 */
void Status_DrawIcons(u8 a, u8 b)
{
	u8 on = 0;
	if (g_meterCtrl == SETTING_ON && !g_invStatus.b47.f3)
		on = 1;
	else
		on = 0;
	if (a && on)
	{
		if (g_iconBlink < 5)
		{
			LCD_Image32(0, 0, k_iconA);
			g_iconBlink++;
		}
		else
			LCD_Image32(0, 0, k_iconB);
		if (g_iconBlink < 10)
			g_iconBlink++;
		else
			g_iconBlink = 0;
	}
	else if (a)
		LCD_Image32(0, 0, k_iconA);
	else if (on)
		LCD_Image32(0, 0, k_iconB);
	else
		LCD_Image32(0, 0, k_iconBlank);
	if (b)
		LCD_Image32(0x45, 0, k_iconC);
	else
		LCD_Image32(0x45, 0, k_iconBlank);
}
