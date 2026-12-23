/* Battery (BMS) firmware update from the SD card. */
#include <stdint.h>
#include "menu.h"
#include "me3k_enums.h"
#include "me3k/battery.h"
#include "me3k/events.h"
#include "me3k/lcd.h"
#include "me3k/ui.h"
#include "me3k/util.h"
#include "me3k/state_flags.h"
#include "me3k/inv_status.h"
#include "me3k/fs.h"
#include "me3k/ce.h"
#include "LPC17xx.h"
#include "me3k/hw.h"


/* CE_MODIFIED: back to the Update menu, still on the battery's line: a second OK must not start the inverter's update */
static void BmsUpdate_Leave(void)
{
	Menu_Update();
	g_menuSel = 1;
	Menu_DrawLine(1, 0, g_menu[0].text, 0);
	Menu_DrawLine(2, 1, g_menu[1].text, 1);
}

/* CE_MODIFIED: the end of the battery update, with its result on the screen. The DSP exchange goes on (original:
 * serviceHold stayed set until the main menu was opened: no limits, protections or readings), and OK and Back go to
 * the Update menu (original: OK ran the whole update again, Back went to the main menu) */
static void BmsUpdate_End(const char *text)
{
	SF_SET(b5, serviceHold, 0);
	g_menuSel = g_menuLast = 0;
	g_menu[0].ok = g_menu[0].back = BmsUpdate_Leave;
	g_menu[0].up = g_menu[0].down = Menu_Nop;
	LCD_DrawTextAligned(ALIGN_CENTER, 0, g_msgRow, text, 0);
}

/* 0x27164 - "Start Update BMS": check the SD card, then flash the BMS application and core */
void Menu_StartBmsUpdate(void)
{
	uint8_t tries = 0;
	uint8_t err = 0;
	DIR_t dir;
	int res;
	SF_SET(b5, serviceHold, 1);   /* CE_MODIFIED: SF_SET */
	CE_Card_WaitFree();   /* CE_MODIFIED: the lower tasks off the card first (gcc/port/ce_menu.c; original: no such wait) */
	LCD_Clear();
	g_msgRow = 2;
	while (tries++ <= 3)
	{
		res = f_opendir(&dir, "0:/");
		if (res != 0 || Sd_ReadCsd() != 0)
		{
			g_invStatus.armFaults.sdFault = 1;
			Sd_Mount();
		}
		else
		{
			g_invStatus.armFaults.sdFault = 0;
			break;
		}
	}
	SoftDelay(50);
	if (g_invStatus.armFaults.sdFault)
	{
		BmsUpdate_End(g_txtSdFault[0][g_language]);   /* CE_MODIFIED: see BmsUpdate_End, also below */
		return;
	}
	LCD_DrawTextAligned(ALIGN_CENTER, 0, g_msgRow, g_txtBmsUpdate[0][g_language], 0);
	LPC_GPIO0->FIOCLR = P0_LED1;
	LPC_GPIO0->FIOCLR = P0_LED0;
	LPC_GPIO0->FIOCLR = P0_LED_FAULT;
	g_bmsUpdateStarted = 1;
	err = BatUpg_FlashApp();
	if (err == 0)
		err = BatUpg_FlashCore();
	LCD_Clear();
	g_bmsUpdateStarted = 0;
	if (err)
	{
		BmsUpdate_End(g_txtBmsUpdateOk2[g_language]);
		return;
	}
	BmsUpdate_End(g_txtBmsUpdateOk[g_language]);
}
