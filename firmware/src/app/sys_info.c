/* System Information page. */
#include <stdint.h>
#include <stdio.h>
#include "menu.h"
#include "me3k_enums.h"

#define u8 uint8_t

extern u8 g_accessLevel;
extern const char *g_txtMainMenu[][10];
extern const char *g_txtSysInfo[][10];   /* 0x2007D430 [3] "Hardware Version", [11], [12], [13] "Software Version" */
extern u8 g_versionDigits[8];               /* 0x2007C108 two version numbers as ASCII digits */
extern void LCD_DrawTextAligned(u8 align, u8 col, u8 row, const char *s, u8 inv);
extern void MemZero(void *p, unsigned n);
extern void Info_DrawFwVersion(char *s), Info_DrawVersion16(char *s);   /* 0x2171C */
extern void Info_LabelValue(const char *label, const char *value, u8 col, u8 row);   /* 0x1D1DC */
extern void Menu_SystemInfoPages(void);   /* 0x26CB0 */

/* 0x26B60 - System Information: serial, software versions, hardware version */
void SystemInfo_Draw(void)
{
	char buf[0x38] = {0};
	u8 col = 1;
	u8 row = 1;
	LCD_Clear();
	if (g_accessLevel >= ACCESS_LEVEL2)
	{
		sprintf(buf, "%s(%d)", g_txtMainMenu[2][g_language], col);
		LCD_DrawTextAligned(ALIGN_CENTER, 0, 0, buf, 0);
		MemZero(buf, 0x1C);
		Info_DrawFwVersion(buf);
		Info_LabelValue(g_txtSysInfo[13][g_language], buf, col, row++);
		MemZero(buf, 0x1C);
		sprintf(buf, "%c%c.%c%c", g_versionDigits[0], g_versionDigits[1], g_versionDigits[2], g_versionDigits[3]);
		Info_LabelValue(g_txtSysInfo[11][g_language], buf, col, row++);
		MemZero(buf, 0x1C);
		sprintf(buf, "%c%c.%c%c", g_versionDigits[4], g_versionDigits[5], g_versionDigits[6], g_versionDigits[7]);
		Info_LabelValue(g_txtSysInfo[12][g_language], buf, col, row++);
		MemZero(buf, 0x1C);
		Info_DrawVersion16(buf);
		Info_LabelValue(g_txtSysInfo[3][g_language], buf, col, row++);
	}
	g_menu[0].back = Menu_SystemInfoPages;
	g_menu[0].ok = Menu_Nop;
	g_menu[0].up = Menu_Nop;
	g_menu[0].down = Menu_Nop;
}