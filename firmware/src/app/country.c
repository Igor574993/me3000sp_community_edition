/* Country (safety standard) selection. */
#include <stdint.h>
#include "menu.h"
#include "me3k_enums.h"
#include "me3k/battery.h"
#include "me3k/dsplink.h"
#include "me3k/energy.h"
#include "me3k/lcd.h"
#include "me3k/settings.h"
#include "me3k/ui.h"
#include "me3k/util.h"
#include "me3k/bms.h"

/* 0x2E5A0 - country list (0..0x81) */
void Menu_CountryList(void)
{
	uint8_t i;
	g_menuLast = COUNTRY_LAST;
	g_menuSel = 0;
	for (i = 0; i < 64; i++)
	{
		g_menu[i].back = Wizard_DateStep;
		g_menu[i].ok = Country_ListOk;
		g_menu[i].up = Country_ListDown;
		g_menu[i].down = Country_ListUp;
	}
	LCD_Clear();
	LCD_DrawText(0, 0, k_wizardSteps[g_wizardStep].title[g_language], 0);
	LCD_TextCentered(3, k_countries[g_menuSel].name);
}

/* 0x2E774 - country selected; some codes are not allowed here */
void Country_ListOk(void)
{
	uint8_t row = 3;
	g_countryCode = g_menuSel;
	if (COUNTRY_NOT_UNUSED(g_countryCode))
	{
		CountryCode_Save();
		SetupWizard_Next();
	}
	else
	{
		LCD_Clear();
		LCD_DrawTextAligned(ALIGN_CENTER, 0, row, g_txtInvalidCountry[g_language], 0);
	}
}

#define COUNTRY_DRAW() \
	LCD_Clear(); \
	LCD_DrawText(0, 0, k_wizardSteps[g_wizardStep].title[g_language], 0); \
	LCD_TextCentered(3, k_countries[g_menuSel].name)

/* 0x2E650 - country list Up: skip the hidden codes (unless 0x5A) and the 50..99 / 110..127 gaps */
void Country_ListUp(void)
{
	if (g_menuSel == 0)
	{
		g_menuSel = g_menuLast;
		if (g_productSN[0] != SERIAL_AZZURRO && COUNTRY_HIDDEN(g_menuSel))
			g_menuSel--;
	}
	else
	{
		g_menuSel--;
		if (g_productSN[0] != SERIAL_AZZURRO && COUNTRY_HIDDEN(g_menuSel))
			g_menuSel--;
		if (g_menuSel >= COUNTRY_REPEAT_FIRST && g_menuSel <= COUNTRY_REPEAT_LAST)
		{
			g_menuSel -= 50;
			if (g_menuSel == 0)
				g_menuSel = g_menuLast;
		}
		if (g_menuSel >= COUNTRY_LIST_SKIP_FIRST && g_menuSel <= COUNTRY_RESERVED_LAST)
		{
			g_menuSel -= 110;
			if (g_menuSel == 0)
				g_menuSel = g_menuLast;
		}
	}
	COUNTRY_DRAW();
}

/* 0x2E818 - country list Down */
void Country_ListDown(void)
{
	if (g_menuSel >= g_menuLast)
		g_menuSel = 0;
	else
	{
		g_menuSel++;
		if (g_productSN[0] != SERIAL_AZZURRO && COUNTRY_HIDDEN(g_menuSel))
		{
			g_menuSel++;
			if (g_menuSel > g_menuLast)
				g_menuSel = 0;
		}
		if (g_menuSel >= COUNTRY_REPEAT_FIRST && g_menuSel <= COUNTRY_REPEAT_LAST)
		{
			g_menuSel += 50;
			if (g_menuSel > g_menuLast)
				g_menuSel = 0;
		}
		if (g_menuSel >= COUNTRY_LIST_SKIP_FIRST && g_menuSel <= COUNTRY_RESERVED_LAST)
		{
			g_menuSel += 110;
			if (g_menuSel > g_menuLast)
				g_menuSel = 0;
		}
	}
	COUNTRY_DRAW();
}

/* 0x52DB4 - setup wizard: next step (k_wizardSteps[n].fn; 13 steps, 3 for battery types 0..5);
 * after the last one show "Wait...", take the battery settings and send them (3 tries) */
void SetupWizard_Next(void)
{
	uint8_t tries;
	uint8_t r;
	uint8_t steps = WIZSTEP_COUNT;
	tries = 3;
	if (g_bms.type == BATTYPE_AMASS || g_bms.type == BATTYPE_PYLON || g_bms.type == BATTYPE_ALPHA || g_bms.type == BATTYPE_LG || g_bms.type == BATTYPE_GENERAL
		|| g_bms.type == BATTYPE_DOWELL)
		steps = WIZSTEP_CAPACITY;   /* done after the battery type */
	if (++g_wizardStep >= steps) {
		LCD_Clear();
		LCD_DrawTextAligned(ALIGN_CENTER, 0, 3, g_txtSysInit[3][g_language], 0);
		g_bms.depthOnGrid = g_bms.depthOffGrid;
		MemCopy(&g_batteryTypeSetting, &g_bms, sizeof(g_bms));
		while (tries) {
			r = BatSet_SendToDsp();
			if (r == 0) {
				Msg_SetOk();
				CountryValid_Save();
				g_wizardDone = WIZARD_DONE;
				WizardDone_Save();
				g_menuSel = 0;
				g_menu[0].back = Menu_Nop;
				g_menu[0].ok = Wizard_Finish;
				g_menu[0].down = g_menu[0].up = Menu_Nop;
				g_menu[0].ok();
				break;
			}
			if (--tries == 0) {
				Msg_SetDisabled();
				SoftDelay(2000);
				g_menu[0].up();
				g_menu[0].down();
			}
		}
	} else {
		k_wizardSteps[g_wizardStep].fn();
	}
}

/* 0x2DFD4 - setup wizard: battery type list (Trina / SN 0x5A / standard name tables) */
void Wizard_BatteryType(void)
{
	uint8_t i;
	g_menuLast = BATTYPE_COUNT;
	g_menuSel = BATTYPE_PYLON;
	g_menu[0].back = Wizard_CountryStep;
	g_menu[0].ok = Bat_ApplySettings;
	g_menu[0].up = Wizard_BatteryTypeUp;
	g_menu[0].down = Wizard_BatteryTypeDown;
	for (i = 1; i < g_menuLast; i++) {
		g_menu[i].back = Wizard_CountryStep;
		g_menu[i].ok = Bat_ApplySettings;
		g_menu[i].up = Wizard_BatteryTypeUp;
		g_menu[i].down = Wizard_BatteryTypeDown;
	}
	LCD_Clear();
	LCD_DrawText(0, 0, k_wizardSteps[g_wizardStep].title[g_language], 0);
	if (g_oemTrina == 1)
		LCD_DrawTextAligned(ALIGN_CENTER, 10, 3, g_batNamesTrina[g_menuSel][g_language > LANG_ENGLISH ? LANG_ENGLISH : g_language], 0);
	else if (g_productSN[0] == SERIAL_AZZURRO)
		LCD_DrawTextAligned(ALIGN_CENTER, 10, 3, g_batNamesAzzurro[g_menuSel][g_language > LANG_ENGLISH ? LANG_ENGLISH : g_language], 0);
	else
		LCD_DrawTextAligned(ALIGN_CENTER, 10, 3, g_batNamesDefault[g_menuSel][g_language > LANG_ENGLISH ? LANG_ENGLISH : g_language], 0);
}

#define WIZ_BAT_DRAW() \
	LCD_Clear(); \
	LCD_DrawText(0, 0, k_wizardSteps[g_wizardStep].title[g_language], 0); \
	LCD_DrawText(0, 3, "                           ", 0); \
	if (g_oemTrina == 1) \
		LCD_DrawTextAligned(ALIGN_CENTER, 10, 3, g_batNamesTrina[g_menuSel][g_language > LANG_ENGLISH ? LANG_ENGLISH : g_language], 0); \
	else if (g_productSN[0] == SERIAL_AZZURRO) \
		LCD_DrawTextAligned(ALIGN_CENTER, 10, 3, g_batNamesAzzurro[g_menuSel][g_language > LANG_ENGLISH ? LANG_ENGLISH : g_language], 0); \
	else \
		LCD_DrawTextAligned(ALIGN_CENTER, 10, 3, g_batNamesDefault[g_menuSel][g_language > LANG_ENGLISH ? LANG_ENGLISH : g_language], 0)

/* 0x2E130 - setup wizard battery type list: Down (next entry in the list order of the model) */
void Wizard_BatteryTypeDown(void)
{
	if (g_oemTrina == 1) {
		if (g_menuSel == BATTYPE_AMASS)
			g_menuSel = BATTYPE_PYLON;
		else if (g_menuSel == BATTYPE_PYLON)
			g_menuSel = BATTYPE_GENERAL;
		else if (g_menuSel == BATTYPE_DEFAULT)
			g_menuSel = BATTYPE_GENERAL;
		else
			g_menuSel = BATTYPE_AMASS;
	} else if (g_productSN[0] == SERIAL_AZZURRO) {
		if (g_menuSel == BATTYPE_AMASS)
			g_menuSel = BATTYPE_LG;
		else if (g_menuSel == BATTYPE_LG)
			g_menuSel = BATTYPE_PYLON;
		else if (g_menuSel == BATTYPE_PYLON)
			g_menuSel = BATTYPE_GENERAL;
		else if (g_menuSel == BATTYPE_GENERAL)
			g_menuSel = BATTYPE_DEFAULT;
		else if (g_menuSel == BATTYPE_DEFAULT)
			g_menuSel = BATTYPE_AMASS;
		else
			g_menuSel = BATTYPE_AMASS;
	} else {
		if (g_menuSel == BATTYPE_AMASS)
			g_menuSel = BATTYPE_LG;
		else if (g_menuSel == BATTYPE_LG)
			g_menuSel = BATTYPE_PYLON;
		else if (g_menuSel == BATTYPE_PYLON)
			g_menuSel = BATTYPE_ALPHA;
		else if (g_menuSel == BATTYPE_ALPHA)
			g_menuSel = BATTYPE_GENERAL;
		else if (g_menuSel == BATTYPE_GENERAL)
			g_menuSel = BATTYPE_DOWELL;
		else if (g_menuSel == BATTYPE_DOWELL)
			g_menuSel = BATTYPE_DEFAULT;
		else if (g_menuSel == BATTYPE_DEFAULT)
			g_menuSel = BATTYPE_AMASS;
		else
			g_menuSel = BATTYPE_AMASS;
	}
	WIZ_BAT_DRAW();
}

/* 0x2E390 - setup wizard battery type list: Up (previous entry) */
void Wizard_BatteryTypeUp(void)
{
	if (g_oemTrina == 1) {
		if (g_menuSel == BATTYPE_AMASS)
			g_menuSel = BATTYPE_DEFAULT;
		else if (g_menuSel == BATTYPE_PYLON)
			g_menuSel = BATTYPE_AMASS;
		else if (g_menuSel == BATTYPE_GENERAL)
			g_menuSel = BATTYPE_PYLON;
		else
			g_menuSel = BATTYPE_DEFAULT;
	} else if (g_productSN[0] == SERIAL_AZZURRO) {
		if (g_menuSel == BATTYPE_AMASS)
			g_menuSel = BATTYPE_DEFAULT;
		else if (g_menuSel == BATTYPE_LG)
			g_menuSel = BATTYPE_AMASS;
		else if (g_menuSel == BATTYPE_PYLON)
			g_menuSel = BATTYPE_LG;
		else if (g_menuSel == BATTYPE_GENERAL)
			g_menuSel = BATTYPE_PYLON;
		else if (g_menuSel == BATTYPE_DEFAULT)
			g_menuSel = BATTYPE_GENERAL;
		else
			g_menuSel = BATTYPE_DEFAULT;
	} else {
		if (g_menuSel == BATTYPE_AMASS)
			g_menuSel = BATTYPE_DEFAULT;
		else if (g_menuSel == BATTYPE_LG)
			g_menuSel = BATTYPE_AMASS;
		else if (g_menuSel == BATTYPE_PYLON)
			g_menuSel = BATTYPE_LG;
		else if (g_menuSel == BATTYPE_ALPHA)
			g_menuSel = BATTYPE_PYLON;
		else if (g_menuSel == BATTYPE_GENERAL)
			g_menuSel = BATTYPE_ALPHA;
		else if (g_menuSel == BATTYPE_DEFAULT)
			g_menuSel = BATTYPE_GENERAL;
		else
			g_menuSel = BATTYPE_DEFAULT;
	}
	WIZ_BAT_DRAW();
}

#define COUNTRY_LOCKED(c) ((c) >= COUNTRY_COUNT || COUNTRY_UNUSED(c))

/* 0x2D020 - OK on the country code editor: hidden codes become 0x83 (refused) unless SN 0x5A;
 * from the menu: save and confirm; inside the setup wizard (g_sysFlags.b2.inWizard): save and go to
 * the next step */
/* NO BIN MATCH, SAME EFFECT (Country_ApplyCode): for 'if (g_sysFlags.b2.inWizard == 0)' the original has cmp r0,#0 / bne, 5.06u7 emits cbnz (2 bytes shorter) */
void Country_ApplyCode(void)
{
	uint8_t row = 3;
	uint8_t c;
	if (NumEdit_Step(12, row + 1, NUMEDIT_OK, "") == 0) {
		c = (uint8_t)g_numEdit.value;
		if (g_productSN[0] != SERIAL_AZZURRO && COUNTRY_HIDDEN(c))
			c = COUNTRY_REFUSED;
		if (g_sysFlags.b2.inWizard == 0) {
			if (!COUNTRY_LOCKED(c)) {
				g_countryCode = c;
				CountryCode_Save();
				LogicIf_Default();
				Msg_SetOk();
			} else {
				LCD_Clear();
				LCD_DrawTextAligned(ALIGN_CENTER, 0, row, g_txtInvalidCountry[g_language], 0);
			}
			g_menuSel = 0;
			/* CE_MODIFIED: OK closes the message like Back (Sofar: OK did nothing) */
			g_menu[0].ok = g_menu[0].back = Menu_BackToSettings2;
			g_menu[0].down = g_menu[0].up = Menu_Nop;
		} else {
			if (!COUNTRY_LOCKED(c)) {
				g_countryCode = c;
				CountryCode_Save();
				LogicIf_Default();
				SetupWizard_Next();
			} else {
				LCD_Clear();
				LCD_DrawTextAligned(ALIGN_CENTER, 0, row, g_txtInvalidCountry[g_language], 0);
				g_menuSel = 0;
				g_menu[0].back = Wizard_CountryStep;
				g_menu[0].down = g_menu[0].up = g_menu[0].ok = Menu_Nop;
			}
		}
	}
}
