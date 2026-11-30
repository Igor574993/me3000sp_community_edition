/* Battery parameter screens: leaving them, and the "Battery Paras set complete!" confirmation. */
#include <stdint.h>
#include "menu.h"
#include "me3k_enums.h"

#define u8 uint8_t

extern u8 LCD_DrawText(u8 col, u8 row, const char *s, u8 inv);
extern const char *g_txtSetDisable[][10];   /* 0x2007DDB8 [1] "Battery Paras set complete!" */
extern void Menu_Settings(void);
extern u8 BatSet_SendToDsp(void);
extern void Msg_SetDisabled(void), Bms34_Save(void), Ee_Save33(void);
extern struct { uint16_t type; } g_bms;
extern u8 g_unk_10000401;
extern u8 g_wizardDone;   /* 0x2007C0F8 */

/* 0x25FAC - Back: two levels up, to Settings */
void Menu_BackToSettings(void)
{
	NAV_POP_SEL();
	NAV_POP_SEL();
	Menu_Settings();
}

/* 0x25FFC - apply the battery parameters (BatSet_SendToDsp), show the result, mark them as set */
void BatParam_Apply(void)
{
	u8 r;
	NAV_PUSH_SEL();
	r = BatSet_SendToDsp();
	LCD_Clear();
	if (r == 0)
		LCD_DrawText(0, 3, g_txtSetDisable[1][g_language], 0);
	else
		Msg_SetDisabled();
	if (g_bms.type == BATTYPE_AMASS)
		g_unk_10000401 = 1;
	Bms34_Save();
	g_wizardDone = 0x55;
	Ee_Save33();
	g_menuSel = 0;
	g_menu[0].back = Menu_BackToSettings;
	g_menu[0].down = g_menu[0].up = g_menu[0].ok = Menu_Nop;
}
