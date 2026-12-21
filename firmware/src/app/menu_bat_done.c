/* Battery parameter screens: leaving them, and the "Battery Paras set complete!" confirmation. */
#include <stdint.h>
#include "menu.h"
#include "me3k_enums.h"
#include "me3k/battery.h"
#include "me3k/dsplink.h"
#include "me3k/lcd.h"
#include "me3k/settings.h"
#include "me3k/ui.h"
#include "me3k/bms.h"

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
	uint8_t r;
	NAV_PUSH_SEL();
	r = BatSet_SendToDsp();
	LCD_Clear();
	if (r == 0)
		LCD_DrawText(0, 3, g_txtSetDisable[1][g_language], 0);
	else
		Msg_SetDisabled();
	if (g_bms.type == BATTYPE_AMASS)
		g_batCanWakeAmass = 1;
	AhChoice_Save();
	g_wizardDone = WIZARD_DONE;
	WizardDone_Save();
	g_menuSel = 0;
	/* CE_MODIFIED: OK closes the message like Back (Sofar: OK did nothing) */
	g_menu[0].ok = g_menu[0].back = Menu_BackToSettings;
	g_menu[0].down = g_menu[0].up = Menu_Nop;
}
