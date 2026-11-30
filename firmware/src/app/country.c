/* Country (safety standard) selection. */
#include <stdint.h>
#include "menu.h"
#include "me3k_enums.h"

#define u8 uint8_t

extern u8 g_countryCode, g_wizardStep;   /* 0x2007C247 */
extern const struct { void (*fn)(void); const char *name[11]; } k_wizardSteps[];   /* setup wizard steps */
extern const struct { int code; const char *name; } k_countries[];   /* 0x637BC */
extern const char *g_txtInvalidCountry[];   /* 0x2007D868 */
extern u8 LCD_DrawText(u8 col, u8 row, const char *s, u8 inv);
extern void LCD_DrawTextAligned(u8 align, u8 col, u8 row, const char *s, u8 inv);
extern void LCD_TextCentered(u8 row, const char *s);
extern void CountryCode_Save(void), likely_SetupWizard_Next(void);
extern void Wizard_DateStep(void), Country_ListOk(void), Country_ListDown(void), Country_ListUp(void);   /* 0x2E994 */

/* 0x2E5A0 - country list (0..0x81) */
void Menu_CountryList(void)
{
	u8 i;
	g_menuLast = 0x81;
	g_menuSel = 0;
	for (i = 0; i < 64; i++)
	{
		g_menu[i].back = Wizard_DateStep;
		g_menu[i].ok = Country_ListOk;
		g_menu[i].up = Country_ListDown;
		g_menu[i].down = Country_ListUp;
	}
	LCD_Clear();
	LCD_DrawText(0, 0, k_wizardSteps[g_wizardStep].name[g_language], 0);
	LCD_TextCentered(3, k_countries[g_menuSel].name);
}

/* 0x2E774 - country selected; some codes are not allowed here */
void Country_ListOk(void)
{
	u8 row = 3;
	g_countryCode = g_menuSel;
	if (g_countryCode != 0x22 && g_countryCode != 0x23 && g_countryCode != 0x24 && g_countryCode != 0x25
		&& g_countryCode != 0x26 && g_countryCode != 0x28 && g_countryCode != 0x29 && g_countryCode != 0x2A
		&& g_countryCode != 0x2C && g_countryCode != 0x2E && g_countryCode != 0x2F && g_countryCode != 0x30)
	{
		CountryCode_Save();
		likely_SetupWizard_Next();
	}
	else
	{
		LCD_Clear();
		LCD_DrawTextAligned(ALIGN_CENTER, 0, row, g_txtInvalidCountry[g_language], 0);
	}
}
extern u8 g_productSN;

#define COUNTRY_HIDDEN(c) ((c) == 1 || (c) == 0x0F || (c) == 0x17 || (c) == 0x20)
#define COUNTRY_DRAW() \
	LCD_Clear(); \
	LCD_DrawText(0, 0, k_wizardSteps[g_wizardStep].name[g_language], 0); \
	LCD_TextCentered(3, k_countries[g_menuSel].name)

/* 0x2E650 - country list Up: skip the hidden codes (unless 0x5A) and the 50..99 / 110..127 gaps */
void Country_ListUp(void)
{
	if (g_menuSel == 0)
	{
		g_menuSel = g_menuLast;
		if (g_productSN != 0x5A && COUNTRY_HIDDEN(g_menuSel))
			g_menuSel--;
	}
	else
	{
		g_menuSel--;
		if (g_productSN != 0x5A && COUNTRY_HIDDEN(g_menuSel))
			g_menuSel--;
		if (g_menuSel >= 50 && g_menuSel <= 99)
		{
			g_menuSel -= 50;
			if (g_menuSel == 0)
				g_menuSel = g_menuLast;
		}
		if (g_menuSel >= 110 && g_menuSel <= 127)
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
		if (g_productSN != 0x5A && COUNTRY_HIDDEN(g_menuSel))
		{
			g_menuSel++;
			if (g_menuSel > g_menuLast)
				g_menuSel = 0;
		}
		if (g_menuSel >= 50 && g_menuSel <= 99)
		{
			g_menuSel += 50;
			if (g_menuSel > g_menuLast)
				g_menuSel = 0;
		}
		if (g_menuSel >= 110 && g_menuSel <= 127)
		{
			g_menuSel += 110;
			if (g_menuSel > g_menuLast)
				g_menuSel = 0;
		}
	}
	COUNTRY_DRAW();
}
extern struct { uint16_t type; uint16_t h[8]; uint16_t x12; uint16_t x14; } g_bms;
extern struct { uint16_t h[0x22]; } g_batteryTypeSetting;
extern const char *g_txtSysInit[][10];
extern u8 g_wizardDone;   /* 0x2007C0F8 */
extern void MemCopy(void *dst, const void *src, uint16_t n);
extern u8 BatSet_SendToDsp(void);
extern void Msg_SetOk(void), Msg_SetDisabled(void), CountryValid_Save(void), Ee_Save33(void);
extern void SoftDelay(uint16_t n);
extern void Wizard_Finish(void);   /* 0x2E954 */

/* 0x52DB4 - setup wizard: next step (k_wizardSteps[n].fn; 13 steps, 3 for battery types 0..5);
 * after the last one show "Wait...", take the battery settings and send them (3 tries) */
void likely_SetupWizard_Next(void)
{
	u8 tries;
	u8 r;
	u8 steps = 13;
	tries = 3;
	if (g_bms.type == BATTYPE_AMASS || g_bms.type == BATTYPE_PYLON || g_bms.type == BATTYPE_ALPHA || g_bms.type == BATTYPE_LG || g_bms.type == BATTYPE_GENERAL
		|| g_bms.type == BATTYPE_DOWELL)
		steps = 3;
	if (++g_wizardStep >= steps) {
		LCD_Clear();
		LCD_DrawTextAligned(ALIGN_CENTER, 0, 3, g_txtSysInit[3][g_language], 0);
		g_bms.x14 = g_bms.x12;
		MemCopy(&g_batteryTypeSetting, &g_bms, 0x44);
		while (tries) {
			r = BatSet_SendToDsp();
			if (r == 0) {
				Msg_SetOk();
				CountryValid_Save();
				g_wizardDone = 0x55;
				Ee_Save33();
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

extern u8 g_oemTrina;
extern const char *g_batNamesTrina[][2], *g_batNamesAzzurro[][2], *g_batNamesDefault[][2];   /* 0x2007C440 0x2007C3D0 0x2007C408 battery names (en, 2nd language) */
extern void Wizard_CountryStep(void), Bat_ApplySettings(void), maybe_Wizard_BatteryTypeUp(void), maybe_Wizard_BatteryTypeDown(void);   /* 0x2D560 */

/* 0x2DFD4 - setup wizard: battery type list (Trina / SN 0x5A / standard name tables) */
void maybe_Wizard_BatteryType(void)
{
	u8 i;
	g_menuLast = 7;
	g_menuSel = 1;
	g_menu[0].back = Wizard_CountryStep;
	g_menu[0].ok = Bat_ApplySettings;
	g_menu[0].up = maybe_Wizard_BatteryTypeUp;
	g_menu[0].down = maybe_Wizard_BatteryTypeDown;
	for (i = 1; i < g_menuLast; i++) {
		g_menu[i].back = Wizard_CountryStep;
		g_menu[i].ok = Bat_ApplySettings;
		g_menu[i].up = maybe_Wizard_BatteryTypeUp;
		g_menu[i].down = maybe_Wizard_BatteryTypeDown;
	}
	LCD_Clear();
	LCD_DrawText(0, 0, k_wizardSteps[g_wizardStep].name[g_language], 0);
	if (g_oemTrina == 1)
		LCD_DrawTextAligned(ALIGN_CENTER, 10, 3, g_batNamesTrina[g_menuSel][g_language > 1 ? 1 : g_language], 0);
	else if (g_productSN == 0x5A)
		LCD_DrawTextAligned(ALIGN_CENTER, 10, 3, g_batNamesAzzurro[g_menuSel][g_language > 1 ? 1 : g_language], 0);
	else
		LCD_DrawTextAligned(ALIGN_CENTER, 10, 3, g_batNamesDefault[g_menuSel][g_language > 1 ? 1 : g_language], 0);
}


#define WIZ_BAT_DRAW() \
	LCD_Clear(); \
	LCD_DrawText(0, 0, k_wizardSteps[g_wizardStep].name[g_language], 0); \
	LCD_DrawText(0, 3, "                           ", 0); \
	if (g_oemTrina == 1) \
		LCD_DrawTextAligned(ALIGN_CENTER, 10, 3, g_batNamesTrina[g_menuSel][g_language > 1 ? 1 : g_language], 0); \
	else if (g_productSN == 0x5A) \
		LCD_DrawTextAligned(ALIGN_CENTER, 10, 3, g_batNamesAzzurro[g_menuSel][g_language > 1 ? 1 : g_language], 0); \
	else \
		LCD_DrawTextAligned(ALIGN_CENTER, 10, 3, g_batNamesDefault[g_menuSel][g_language > 1 ? 1 : g_language], 0)

/* 0x2E130 - setup wizard battery type list: Down (next entry in the list order of the model) */
void maybe_Wizard_BatteryTypeDown(void)
{
	if (g_oemTrina == 1) {
		if (g_menuSel == 0)
			g_menuSel = 1;
		else if (g_menuSel == 1)
			g_menuSel = 4;
		else if (g_menuSel == 6)
			g_menuSel = 4;
		else
			g_menuSel = 0;
	} else if (g_productSN == 0x5A) {
		if (g_menuSel == 0)
			g_menuSel = 2;
		else if (g_menuSel == 2)
			g_menuSel = 1;
		else if (g_menuSel == 1)
			g_menuSel = 4;
		else if (g_menuSel == 4)
			g_menuSel = 6;
		else if (g_menuSel == 6)
			g_menuSel = 0;
		else
			g_menuSel = 0;
	} else {
		if (g_menuSel == 0)
			g_menuSel = 2;
		else if (g_menuSel == 2)
			g_menuSel = 1;
		else if (g_menuSel == 1)
			g_menuSel = 3;
		else if (g_menuSel == 3)
			g_menuSel = 4;
		else if (g_menuSel == 4)
			g_menuSel = 5;
		else if (g_menuSel == 5)
			g_menuSel = 6;
		else if (g_menuSel == 6)
			g_menuSel = 0;
		else
			g_menuSel = 0;
	}
	WIZ_BAT_DRAW();
}

/* 0x2E390 - setup wizard battery type list: Up (previous entry) */
void maybe_Wizard_BatteryTypeUp(void)
{
	if (g_oemTrina == 1) {
		if (g_menuSel == 0)
			g_menuSel = 6;
		else if (g_menuSel == 1)
			g_menuSel = 0;
		else if (g_menuSel == 4)
			g_menuSel = 1;
		else
			g_menuSel = 6;
	} else if (g_productSN == 0x5A) {
		if (g_menuSel == 0)
			g_menuSel = 6;
		else if (g_menuSel == 2)
			g_menuSel = 0;
		else if (g_menuSel == 1)
			g_menuSel = 2;
		else if (g_menuSel == 4)
			g_menuSel = 1;
		else if (g_menuSel == 6)
			g_menuSel = 4;
		else
			g_menuSel = 6;
	} else {
		if (g_menuSel == 0)
			g_menuSel = 6;
		else if (g_menuSel == 2)
			g_menuSel = 0;
		else if (g_menuSel == 1)
			g_menuSel = 2;
		else if (g_menuSel == 3)
			g_menuSel = 1;
		else if (g_menuSel == 4)
			g_menuSel = 3;
		else if (g_menuSel == 6)
			g_menuSel = 4;
		else
			g_menuSel = 6;
	}
	WIZ_BAT_DRAW();
}

extern void LogicIf_Default(void), Menu_BackToSettings2(void), Wizard_CountryStep(void), Msg_SetOk(void);   /* 0x2D560 0x338B8 */

#define COUNTRY_LOCKED(c) ((c) >= 0x82 || (c) == 0x22 || (c) == 0x23 || (c) == 0x24 || (c) == 0x25 \
	|| (c) == 0x26 || (c) == 0x28 || (c) == 0x29 || (c) == 0x2A || (c) == 0x2C || (c) == 0x2E \
	|| (c) == 0x2F || (c) == 0x30)

/* 0x2D020 - OK on the country code editor: hidden codes become 0x83 (refused) unless SN 0x5A;
 * from the menu: save and confirm; inside the setup wizard (f2_3): save and go to the next step */
/* NO BIN MATCH, SAME EFFECT (Country_ApplyCode): for 'if (g_sysFlags.f2_3 == 0)' the original has cmp r0,#0 / bne, 5.06u7 emits cbnz (2 bytes shorter) */
void Country_ApplyCode(void)
{
	u8 row = 3;
	u8 c;
	if (NumEdit_Step(12, row + 1, 2, "") == 0) {
		c = (u8)g_numEdit.value;
		if (g_productSN != 0x5A && COUNTRY_HIDDEN(c))
			c = 0x83;
		if (g_sysFlags.f2_3 == 0) {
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
			g_menu[0].back = Menu_BackToSettings2;
			g_menu[0].down = g_menu[0].up = g_menu[0].ok = Menu_Nop;
		} else {
			if (!COUNTRY_LOCKED(c)) {
				g_countryCode = c;
				CountryCode_Save();
				LogicIf_Default();
				likely_SetupWizard_Next();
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
