/* PCC Limit Scheme Config editor screens (0x3216C..0x324FF, partly). */
#include <stdio.h>
#include "menu.h"
#include "me3k_enums.h"
#include "me3k/energy.h"
#include "me3k/lcd.h"
#include "me3k/ui.h"
#include "me3k/settings.h"

/* numeric editor screen: push nav state, install the editor keys, draw the title and the value */
#define PCC_EDIT_SCREEN(name, fn_, unit_, hi, field, title) \
void name(void) \
{ \
	uint8_t row; \
	NAV_PUSH_SEL(); \
	NAV_PUSH_SCR(g_curScreen); \
	row = 3; \
	g_menuLast = 0; \
	g_menuSel = 0; \
	LCD_Clear(); \
	g_menu[0].back = NumEdit_Back; \
	g_menu[0].ok = NumEdit_Ok; \
	g_menu[0].down = g_menu[0].up = NumEdit_UpDown; \
	g_numEdit.apply = fn_; \
	g_numEdit.col = 8; \
	g_numEdit.row = row + 1; \
	g_numEdit.unit = unit_; \
	g_numEdit.max = (hi); \
	g_numEdit.min = 1; \
	g_numEdit.dec = 0; \
	g_numEdit.value = g_pccCfg.field; \
	LCD_DrawText(0, 0, title[g_language], 0); \
	NumEdit_Step(g_numEdit.col, g_numEdit.row, NUMEDIT_OPEN, g_numEdit.unit); \
}

PCC_EDIT_SCREEN(Menu_PccImportLimit, Pcc_ApplyImportLimit, "(%)", 100, importLimit, g_txtPccImport)
PCC_EDIT_SCREEN(Menu_PccLimitTime, Pcc_ApplyLimitTime, "(s)", 255, limitTime, g_txtPccLimitTime)
PCC_EDIT_SCREEN(Menu_PccExportLimit, Pcc_ApplyExportLimit, "(%)", 100, exportLimit, g_txtPccExport)
PCC_EDIT_SCREEN(Menu_PccProtectTime, Pcc_ApplyProtectTime, "(s)", 255, protectTime, g_txtPccProtectTime)


/* on/off option screen */
#define PCC_OPTION_SCREEN(name, fn_, opts, valexpr, title) \
void name(void) \
{ \
	uint8_t row; \
	NAV_PUSH_SEL(); \
	NAV_PUSH_SCR(g_curScreen); \
	row = 3; \
	g_menuLast = 0; \
	g_menuSel = 0; \
	LCD_Clear(); \
	g_menu[0].back = Menu_Back; \
	g_menu[0].ok = NumEdit_OkOption; \
	g_menu[0].down = g_menu[0].up = NumEdit_UpDownOption; \
	g_numEdit.apply = fn_; \
	g_numEdit.col = 8; \
	g_numEdit.row = row + 1; \
	g_numEdit.options = (const char *)opts[g_language]; \
	g_numEdit.max = 1; \
	g_numEdit.min = 0; \
	g_numEdit.dec = 0; \
	g_numEdit.value = valexpr; \
	LCD_DrawText(0, 0, title[g_language], 0); \
	NumEdit_StepOption(g_numEdit.col, g_numEdit.row, NUMEDIT_OPEN, g_numEdit.options); \
}

PCC_OPTION_SCREEN(Menu_PccDeviceType, Pcc_ApplyDeviceType, g_optDeviceType, g_pccCfg.deviceType == 1 ? 1 : 0, g_txtPccDeviceType)
PCC_OPTION_SCREEN(Menu_PccLimitBit, Pcc_ApplyLimitBit, g_optLimitBit, g_pccCfg.flags.byte & PCCFL_LIMIT_ON, g_txtPccLimitBit)
PCC_OPTION_SCREEN(Menu_PccLockEnable, Pcc_ApplyLockEnable, g_optLockEnable, g_pccCfg.flags.lockEn, g_txtPccLockEnable)
PCC_OPTION_SCREEN(Menu_PccResetFlag, Pcc_ApplyResetFlag, g_optResetFlag, (g_pccCfg.resetReq == 1 ? 1 : 0) & 1, g_txtPccResetFlag)


/* Lock flag bit cleared (the caller pushed the navigation state) */
void Menu_PccLockFlagClear(void)
{
	uint8_t row = 3;

	g_menuLast = 0;
	g_menuSel = 0;
	LCD_Clear();
	g_menu[0].back = Menu_Back;
	g_menu[0].ok = NumEdit_OkOption;
	g_menu[0].down = g_menu[0].up = NumEdit_UpDownOption;
	g_numEdit.apply = Pcc_ApplyLockFlagClear;
	g_numEdit.col = 8;
	g_numEdit.row = row + 1;
	g_numEdit.options = (const char *)g_optLockFlagClear[g_language];
	g_numEdit.max = 1;
	g_numEdit.min = 0;
	g_numEdit.dec = 0;
	g_numEdit.value = g_pccCfg.lockClearReq == 1 ? 1 : 0;
	LCD_DrawText(0, 0, g_txtPccLockFlagClear[g_language], 0);
	NumEdit_StepOption(g_numEdit.col, g_numEdit.row, NUMEDIT_OPEN, g_numEdit.options);
}

/* ---- Menu_Pcc (0x31BC0): "PCC Limit Scheme Config" list ---- */

void Menu_Pcc(void)
{
	uint8_t i, k, row, page, pages;

	LCD_Clear();
	i = 0;
	g_menu[i].text = g_txtPccItemsA[0][g_language];
	g_menu[i++].ok = Menu_PccLimitBit;
	g_menu[i].text = g_txtPccItemsA[1][g_language];
	g_menu[i++].ok = Menu_PccDeviceType;
	g_menu[i].text = g_txtPccItemsA[2][g_language];
	g_menu[i++].ok = Menu_PccExportLimit;
	g_menu[i].text = g_txtPccItemsA[3][g_language];
	g_menu[i++].ok = Menu_PccImportLimit;
	g_menu[i].text = g_txtPccItemsA[4][g_language];
	g_menu[i++].ok = Menu_PccLimitTime;
	g_menu[i].text = g_txtPccItemsA[5][g_language];
	g_menu[i++].ok = Menu_PccProtectTime;
	g_menu[i].text = g_txtPccItemsA[6][g_language];
	g_menu[i++].ok = Menu_PccLockEnable;
	g_menu[i].text = g_txtPccItemsB[0][g_language];
	g_menu[i++].ok = Menu_PccResetFlag;
	g_menu[i].text = g_txtPccItemsB[1][g_language];
	g_menu[i++].ok = Menu_OpenSub;
	g_menu[i].text = g_txtPccItemsB[2][g_language];
	g_menu[i++].ok = Menu_PccStatus;
	g_menuLast = i - 1;
	g_curScreen = Menu_Pcc;
	for (i = 0; i <= g_menuLast; i++) {
		g_menu[i].back = Menu_Back;
		g_menu[i].up = TextList_UpDownClear;
		g_menu[i].down = TextList_UpDownClear;
	}
	page = g_menuSel / MENU_ROWS;
	pages = (g_menuLast + 1) / MENU_ROWS;
	k = page * MENU_ROWS;
	for (row = 0; row < (pages != page ? MENU_ROWS : g_menuLast + 1 - pages * MENU_ROWS); row++, k++)
		Menu_DrawLine(k + 1, row, g_menu[k].text, g_menuSel == k ? 1 : 0);
}

/* 0x2FF94 - list Up/Down key handler: move the selection, clear the screen when it crosses
 * line 3, redraw the 9-line page */
void MenuList_UpDown(void)
{
	uint8_t k, row = 3, page, pages;

	switch (g_key) {
	case KEY_UP:
		if (g_menuSel > 0)
			g_menuSel--;
		CE_WRAP_TO_LAST
		break;
	case KEY_DOWN:
		if (g_menuSel < g_menuLast)
			g_menuSel++;
		CE_WRAP_TO_FIRST
		break;
	default:
		break;
	}
	if (g_menuSel < 3)
		g_menuListPage = 0;
	else
		g_menuListPage = 1;
	if (g_menuListPage != g_menuListPageShown)
		LCD_Clear();
	g_menuListPageShown = g_menuListPage;
	page = g_menuSel / MENU_ROWS;
	pages = (g_menuLast + 1) / MENU_ROWS;
	k = page * MENU_ROWS;
	for (row = 0; row < (pages != page ? MENU_ROWS : g_menuLast + 1 - pages * MENU_ROWS); row++, k++)
		Menu_DrawLine(k + 1, row, g_menu[k].text, g_menuSel == k ? 1 : 0);
}

/* 0x338E8 - language list (10 entries, the current one selected) */
void Menu_Language(void)
{
	uint8_t i, k, row, page, pages;

	NAV_PUSH_SEL();
	g_menuLast = LANG_COUNT - 1;
	g_menuSel = g_language > g_menuLast ? g_menuLast : g_language;
	for (i = 0; i < g_menuLast + 1; i++) {
		g_menu[i].back = Language_Back;
		g_menu[i].ok = Language_Ok;
		g_menu[i].down = g_menu[i].up = LanguageList_UpDown;
	}
	g_menu[g_menuLast].down = g_menu[0].up = Menu_Nop;
	LCD_Clear();
	page = 0;
	pages = (g_menuLast + 1) / MENU_ROWS;
	k = page * MENU_ROWS;
	for (row = 0; row < (pages != page ? MENU_ROWS : g_menuLast + 1 - pages * MENU_ROWS); row++, k++)
		Menu_DrawLine(k + 1, row, g_txtLanguages[k], g_menuSel == k ? 1 : 0);
}


/* 0x31EC0 - PCC status query: state, fault bits, lock flag, remaining resets */
void Menu_PccStatus(void)
{
	char buf[28] = {0};

	NAV_PUSH_SEL();
	NAV_PUSH_SCR(g_curScreen);
	g_menuSel = g_menuLast = 0;
	LCD_Clear();
	g_menu[0].back = Menu_Back;
	g_menu[0].ok = Menu_Back;
	g_menu[0].up = Menu_Nop;
	g_menu[0].down = Menu_Nop;
	LCD_DrawText(0, 0, ((const char *(*)[10])g_txtPccLockFlagClear)[1][g_language], 0);
	if (g_pccCfg.state == PCCSTATE_NORMAL) {
		LCD_DrawTextAligned(ALIGN_CENTER, 0, 3, "Normal state", 0);
	} else if (g_pccCfg.state == PCCSTATE_CRITICAL) {
		LCD_DrawTextAligned(ALIGN_CENTER, 0, 3, "Critical state", 0);
	} else if (g_pccCfg.state == PCCSTATE_LOW_POWER) {
		LCD_DrawTextAligned(ALIGN_CENTER, 0, 3, "Low power state", 0);
	} else if (g_pccCfg.state == PCCSTATE_FAULT) {
		LCD_DrawTextAligned(ALIGN_CENTER, 0, 3, "Fault state", 0);
		if (g_pccCfg.faultBits & 1)
			LCD_DrawTextAligned(ALIGN_CENTER, 0, 4, "Communication fault", 0);
		else if ((g_pccCfg.faultBits & 2) == 2)
			LCD_DrawTextAligned(ALIGN_CENTER, 0, 4, "Internal fault", 0);
		else
			LCD_DrawTextAligned(ALIGN_CENTER, 0, 4, "External fault", 0);
	} else {
		LCD_DrawTextAligned(ALIGN_CENTER, 0, 3, "Status error", 0);
	}
	if (g_pccCfg.flags.byte & PCCFL_LOCKED)
		LCD_DrawTextAligned(ALIGN_CENTER, 0, 5, "Lock Status", 0);
	else
		LCD_DrawTextAligned(ALIGN_CENTER, 0, 5, "               ", 0);
	if (g_pccCfg.resetCount < 4 && g_pccCfg.deviceType == 0) {
		sprintf(buf, "Resettable number:%d", 3 - g_pccCfg.resetCount);
		LCD_DrawTextAligned(ALIGN_CENTER, 0, 6, buf, 0);
	} else {
		LCD_DrawTextAligned(ALIGN_CENTER, 0, 6, "No  reset  times\t  ", 0);
	}
}
