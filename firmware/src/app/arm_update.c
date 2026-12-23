/* Battery (BMS) firmware update from the SD card. */
#include <stdint.h>
#include "menu.h"
#include "me3k_enums.h"
#include "me3k/battery.h"
#include "me3k/ce.h"
#include "me3k/dsplink.h"
#include "me3k/eeprom.h"
#include "me3k/energy.h"
#include "me3k/events.h"
#include "me3k/lcd.h"
#include "me3k/system.h"
#include "me3k/util.h"
#include "me3k/ui.h"
#include "me3k/state_flags.h"
#include "me3k/inv_status.h"
#include "me3k/fs.h"
#include "LPC17xx.h"
#include "me3k/hw.h"


/* 0x272C8 - "Start Update": find ARM.hex / ARM.bin on the SD card and mark the update for the boot loader */
/* NOT 1:1 (ArmUpdate_Start): 6 bytes: the two g_stateFlags +5 bit-3 clears use bic r0 / ldr r1 / strb r0,[r1] instead of bic r1 / ldr r0 / strb r1,[r0] (same value, same byte; both paths continue at movw r0,#5000; bl SoftDelay, which overwrites r0 and does not read r1) */
void ArmUpdate_Start(void)
{
	uint8_t tries = 0;
	FIL_t fil;
	int res;
	SF_SET(b5, serviceHold, 1);   /* CE_MODIFIED: SF_SET */
	LCD_Clear();
	g_msgRow = 2;
	while (g_invStatus.armFaults.sdFault && tries++ <= 3)
	{
		SD_Init();
		SoftDelay(1);
		Sd_ReadCsd();
	}
	SoftDelay(5);
	if (g_invStatus.armFaults.sdFault)
	{
		LCD_DrawTextAligned(ALIGN_CENTER, 0, g_msgRow, g_txtSdFault[0][g_language], 0);
		SF_SET(b5, serviceHold, 0);   /* CE_MODIFIED: no update runs (original: left set, no DSP exchange until the main menu was opened) */
		/* CE_MODIFIED: OK looks at the card again, with the warnings (the page before this one may have been the
		 * question about the DSPs or a warning: its OK would start the update with whatever card is in now) */
		g_menuSel = g_menuLast = 0;
		g_menu[0].ok = CE_Update_Start;
		g_menu[0].back = Menu_Update;
		g_menu[0].up = g_menu[0].down = Menu_Nop;
		return;
	}
	/* CE_MODIFIED: 0 A, and wait for it, while nobody watches the battery
	 * (gcc/port/ce_menu.c). Not when a DSP update follows: that part then runs as in the vendor's
	 * firmware (only the wait for the card below comes before it), with nothing new on the link to
	 * the DSPs before it, and the DSPs stop the power stage themselves while they are programmed. */
	CE_Update_DrawHint();   /* rows 6..8: what to do when the screen stays dead after the restart */
	g_msgRow = 0;           /* "Start Update" on the top row: rows 1 and 2 are the Community Edition's */
	LCD_DrawTextAligned(ALIGN_CENTER, 0, g_msgRow, g_txtStartUpdate[g_language], 0);   /* already now: the wait below shows nothing itself */
	if (!Dsp_AnyFileOnCard())
		CE_BatteryIdleBeforeReset(1, 0xFF);   /* 0xFF: no text about the battery current on this screen */
	EnergyStats_StampAll();
	CE_Card_WaitFree();   /* CE_MODIFIED: the 0 A wait and the EEPROM writes let the lower tasks run: off the card first */
	LCD_DrawTextAligned(ALIGN_CENTER, 0, g_msgRow, g_txtStartUpdate[g_language], 0);
	LPC_GPIO0->FIOCLR = P0_LED0;
	LPC_GPIO0->FIOCLR = P0_LED1;
	LPC_GPIO0->FIOCLR = P0_LED_FAULT;
	Dsp_UpdateBothFromSd();
	/* CE_MODIFIED: a note when a DSP did not take its file. Text only, no wait: that is a common sight (see
	 * docs/flashing.md), and the cure is to run the same update once more. The ARM part goes
	 * on exactly as before. */
	if (Dsp_UpdateFailed())
		CE_Update_DspFailNote();
	SoftDelay(100);
	g_msgRow = 4;   /* CE_MODIFIED: below the two DSP rows (2, 3); row 5 stays empty above the hint (original: row 5) */
	res = f_open(&fil, k_pathArmHex, FA_READ);
	if (res != 0)
		res = f_open(&fil, k_pathArmBin, FA_READ);
	if (res == 0)
	{
		LCD_DrawTextAligned(ALIGN_CENTER, 0, g_msgRow, g_txtUpdating[0][g_language], 0);
		CE_UpdMark_New(ARMUPD_CARD);   /* CE_MODIFIED: the 45 s of an earlier update must not end this one */
		g_armUpdateFlag = ARMUPD_CARD;
		Eeprom_Write(&g_armUpdateFlag, EE_ARM_UPDATE, 1);
		Eeprom_Write(&g_armUpdateFlag, EE_ARM_UPDATE + EE_MIRROR, 1);
		SF_SET(b5, serviceHold, 0);   /* CE_MODIFIED: SF_SET */
	}
	else
	{
		LCD_DrawTextAligned(ALIGN_CENTER, 0, g_msgRow, g_txtUpdateArmFail[g_language], 0);
		SF_SET(b5, serviceHold, 0);   /* CE_MODIFIED: SF_SET */
	}
	SoftDelay(5000);
	CE_RESTART_NOTE(CE_RR_UPDATE);   /* CE_MODIFIED: "Last restart" (me3k/ce.h) */
	Key_HoldAction();
}