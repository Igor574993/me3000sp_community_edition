/* Battery parameter editor screens (Battery Parameter menu, user defined battery). */
#include <stdint.h>
#include "menu.h"
#include "me3k_enums.h"
#include "me3k/battery.h"
#include "me3k/ce.h"
#include "me3k/ui.h"
#include "me3k/dsplink.h"
#include "me3k/state_flags.h"
#include "me3k/bms.h"
#include "me3k/settings.h"
#include "me3k/util.h"

#define BAT_KEYS(i, back_, ok_) BAT_KEYS2(i, back_, ok_, BatAmps_Up, BatAmps_Down)
#define BAT_KEYS2(i, back_, ok_, up_, down_) \
	g_menu[i].back = back_; \
	g_menu[i].ok = ok_; \
	g_menu[i].up = up_; \
	g_menu[i].down = down_;

/* 0x2A750 - Max Discharge(A) 0..70.00 */
void Menu_BatMaxDischargeA(void)
{
	uint8_t row = 3;
	NAV_PUSH_SEL();
	g_menuLast = 3;
	g_menuSel = 0;
	BAT_KEYS(0, BatMaxDischargeA_Back, Bat_ApplyMaxDischargeA)
	BAT_KEYS(1, BatMaxDischargeA_Back, Bat_ApplyMaxDischargeA)
	BAT_KEYS(2, BatMaxDischargeA_Back, Bat_ApplyMaxDischargeA)
	BAT_KEYS(3, BatMaxDischargeA_Back, Bat_ApplyMaxDischargeA)
	LCD_Clear();
	g_numEdit.max = 7000;
	g_numEdit.min = 0;
	g_numEdit.dec = 2;
	g_numEdit.value = g_batteryTypeSetting.maxDischargeA;
	LCD_DrawText(0, 0, g_txtBatMaxDischargeA[g_language], 0);
	NumEdit_Step(10, row, NUMEDIT_OPEN, "A");
	CE_Bat_DrawLower(1);   /* CE_MODIFIED (added): the lower of this and the battery's limit counts (gcc/port/ce_menu.c) */
}

/* 0x2A99C - Max Charge(A) 0..65.00 */
void Menu_BatMaxChargeA(void)
{
	uint8_t row = 3;
	NAV_PUSH_SEL();
	g_menuLast = 3;
	g_menuSel = 0;
	BAT_KEYS2(0, BatMaxChargeA_Back, Bat_ApplyMaxChargeA, BatMaxChargeA_Up, BatMaxChargeA_Down)
	BAT_KEYS2(1, BatMaxChargeA_Back, Bat_ApplyMaxChargeA, BatMaxChargeA_Up, BatMaxChargeA_Down)
	BAT_KEYS2(2, BatMaxChargeA_Back, Bat_ApplyMaxChargeA, BatMaxChargeA_Up, BatMaxChargeA_Down)
	BAT_KEYS2(3, BatMaxChargeA_Back, Bat_ApplyMaxChargeA, BatMaxChargeA_Up, BatMaxChargeA_Down)
	LCD_Clear();
	g_numEdit.max = 6500;
	g_numEdit.min = 0;
	g_numEdit.dec = 2;
	g_numEdit.value = g_batteryTypeSetting.maxChargeA;
	LCD_DrawText(0, 0, g_txtBatMaxChargeA[0][g_language], 0);
	NumEdit_Step(10, row, NUMEDIT_OPEN, "A");
	CE_Bat_DrawLower(0);   /* CE_MODIFIED (added): the lower of this and the battery's limit counts (gcc/port/ce_menu.c) */
}

/* 0x2A874 - Over(V)Protection: at least the max charge voltage (47.0 V) .. 59.3 V */
void Menu_BatOverVProt(void)
{
	uint8_t row = 3;
	NAV_PUSH_SEL();
	g_menuLast = 2;
	g_menuSel = 0;
	BAT_KEYS2(0, BatOverVProt_Back, Bat_ApplyOverVProt, BatOverVProt_Up, BatOverVProt_Down)
	BAT_KEYS2(1, BatOverVProt_Back, Bat_ApplyOverVProt, BatOverVProt_Up, BatOverVProt_Down)
	BAT_KEYS2(2, BatOverVProt_Back, Bat_ApplyOverVProt, BatOverVProt_Up, BatOverVProt_Down)
	LCD_Clear();
	g_numEdit.max = 593;
	if (g_batteryTypeSetting.maxChargeV < 470)
		g_numEdit.min = 470;
	else
		g_numEdit.min = g_batteryTypeSetting.maxChargeV;
	g_numEdit.dec = 1;
	g_numEdit.value = g_batteryTypeSetting.overVProt;
	LCD_DrawText(0, 0, g_txtBatOverVProt[g_language], 0);
	NumEdit_Step(10, row, NUMEDIT_OPEN, "V");
	CE_Bat_DrawOverride(g_bms.overVProt);   /* CE_MODIFIED (added): PYLON, Dowell: the battery sets this itself (gcc/port/ce_menu.c) */
	CE_Prot_DrawHint();   /* CE_MODIFIED: where the per-cell limits are (gcc/port/ce_menu.c) */
}

/* 0x29EA8 - Battery Capacity 1..999 Ah */
void Menu_BatCapacity(void)
{
	uint8_t col, row;
	row = 3;
	NAV_PUSH_SEL();
	g_menuLast = 2;
	g_menuSel = 0;
	BAT_KEYS2(0, Menu_BackToSettingsList, Bat_ApplyCapacity, BatCapacity_Up, BatCapacity_Down)
	BAT_KEYS2(1, Menu_BackToSettingsList, Bat_ApplyCapacity, BatCapacity_Up, BatCapacity_Down)
	BAT_KEYS2(2, Menu_BackToSettingsList, Bat_ApplyCapacity, BatCapacity_Up, BatCapacity_Down)
	LCD_Clear();
	col = 10;
	g_numEdit.max = 999;
	g_numEdit.min = 1;
	g_numEdit.dec = 0;
	g_numEdit.value = g_batteryTypeSetting.capacity;
	LCD_DrawText(0, 0, g_txtBatCapacity[g_language], 0);
	NumEdit_Step(col, row, 4, "Ah");
}

/* 0x2B0CC - Empty Discharged(V) 42.50 .. min(54.00, full - 0.01) */
void Menu_BatEmptyV(void)
{
	uint8_t row = 3;
	NAV_PUSH_SEL();
	g_menuLast = 3;
	g_menuSel = 0;
	BAT_KEYS2(0, BatEmptyV_Back, Bat_ApplyEmptyV, BatEmptyV_Up, BatEmptyV_Down)
	BAT_KEYS2(1, BatEmptyV_Back, Bat_ApplyEmptyV, BatEmptyV_Up, BatEmptyV_Down)
	BAT_KEYS2(2, BatEmptyV_Back, Bat_ApplyEmptyV, BatEmptyV_Up, BatEmptyV_Down)
	BAT_KEYS2(3, BatEmptyV_Back, Bat_ApplyEmptyV, BatEmptyV_Up, BatEmptyV_Down)
	LCD_Clear();
	if (g_batteryTypeSetting.fullV - 1 > 5400)
		g_numEdit.max = 5400;
	else
		g_numEdit.max = g_batteryTypeSetting.fullV - 1;
	g_numEdit.min = 4250;
	g_numEdit.dec = 2;
	g_numEdit.value = g_batteryTypeSetting.emptyV;
	LCD_DrawText(0, 0, g_txtBatEmptyV[g_language], 0);
	NumEdit_Step(10, row, NUMEDIT_OPEN, "V");
}

/* 0x2B20C - Full Charged(V) max(47.01, empty + 0.01) .. 58.90 */
void Menu_BatFullV(void)
{
	uint8_t row = 3;
	NAV_PUSH_SEL();
	g_menuLast = 3;
	g_menuSel = 0;
	BAT_KEYS2(0, BatFullV_Back, Bat_ApplyFullV, BatFullV_Up, BatFullV_Down)
	BAT_KEYS2(1, BatFullV_Back, Bat_ApplyFullV, BatFullV_Up, BatFullV_Down)
	BAT_KEYS2(2, BatFullV_Back, Bat_ApplyFullV, BatFullV_Up, BatFullV_Down)
	BAT_KEYS2(3, BatFullV_Back, Bat_ApplyFullV, BatFullV_Up, BatFullV_Down)
	LCD_Clear();
	g_numEdit.max = 5890;
	if (g_batteryTypeSetting.emptyV + 1 < 4701)
		g_numEdit.min = 4701;
	else
		g_numEdit.min = g_batteryTypeSetting.emptyV + 1;
	g_numEdit.dec = 2;
	g_numEdit.value = g_batteryTypeSetting.fullV;
	LCD_DrawText(0, 0, g_txtBatVoltLimits[0][g_language], 0);
	NumEdit_Step(10, row, NUMEDIT_OPEN, "V");
}

/* 0x2AAC0 - Max Charge(V): max(46.0, min discharge + 0.1) .. min(58.9, over protection - 0.1) */
void Menu_BatMaxChargeV(void)
{
	uint8_t row = 3;
	NAV_PUSH_SEL();
	g_menuLast = 2;
	g_menuSel = 0;
	BAT_KEYS2(0, BatMaxChargeV_Back, Bat_ApplyMaxChargeV, BatMaxChargeV_Up, BatMaxChargeV_Down)
	BAT_KEYS2(1, BatMaxChargeV_Back, Bat_ApplyMaxChargeV, BatMaxChargeV_Up, BatMaxChargeV_Down)
	BAT_KEYS2(2, BatMaxChargeV_Back, Bat_ApplyMaxChargeV, BatMaxChargeV_Up, BatMaxChargeV_Down)
	LCD_Clear();
	if (g_batteryTypeSetting.overVProt - 1 > 589)
		g_numEdit.max = 589;
	else
		g_numEdit.max = g_batteryTypeSetting.overVProt - 1;
	if (g_batteryTypeSetting.minDischargeV + 1 < 460)
		g_numEdit.min = 460;
	else
		g_numEdit.min = g_batteryTypeSetting.minDischargeV + 1;
	g_numEdit.dec = 1;
	g_numEdit.value = g_batteryTypeSetting.maxChargeV;
	LCD_DrawText(0, 0, g_txtBatMaxChargeV[g_language], 0);
	NumEdit_Step(10, row, NUMEDIT_OPEN, "V");
	CE_Bat_DrawOverride(g_bms.maxChargeV);   /* CE_MODIFIED (added): PYLON, Dowell: the battery sets this itself (gcc/port/ce_menu.c) */
}

/* 0x2AC04 - Min Discharge(V): limits depend on the battery type */
void Menu_BatMinDischargeV(void)
{
	uint8_t row = 3;
	NAV_PUSH_SEL();
	g_menuLast = 2;
	g_menuSel = 0;
	BAT_KEYS2(0, BatMinDischargeV_Back, Bat_ApplyMinDischargeV, BatMinDischargeV_Up, BatMinDischargeV_Down)
	BAT_KEYS2(1, BatMinDischargeV_Back, Bat_ApplyMinDischargeV, BatMinDischargeV_Up, BatMinDischargeV_Down)
	BAT_KEYS2(2, BatMinDischargeV_Back, Bat_ApplyMinDischargeV, BatMinDischargeV_Up, BatMinDischargeV_Down)
	LCD_Clear();
	if (g_batteryTypeSetting.type == BATTYPE_AMASS || g_batteryTypeSetting.type == BATTYPE_PYLON || g_batteryTypeSetting.type == BATTYPE_ALPHA
		|| g_batteryTypeSetting.type == BATTYPE_LG || g_batteryTypeSetting.type == BATTYPE_GENERAL || g_batteryTypeSetting.type == BATTYPE_DOWELL)
	{
		if (g_batteryTypeSetting.maxChargeV - 1 > 520)
			g_numEdit.max = 520;
		else
			g_numEdit.max = g_batteryTypeSetting.maxChargeV - 1;
		if (g_batteryTypeSetting.lowVProt + 1 < 470)
			g_numEdit.min = 470;
		else
			g_numEdit.min = g_batteryTypeSetting.lowVProt + 1;
	}
	else
	{
		if (g_batteryTypeSetting.maxChargeV - 1 > 540)
			g_numEdit.max = 540;
		else
			g_numEdit.max = g_batteryTypeSetting.maxChargeV - 1;
		if (g_batteryTypeSetting.lowVProt + 1 <= 434)
			g_numEdit.min = 435;
		else
			g_numEdit.min = g_batteryTypeSetting.lowVProt + 1;
	}
	g_numEdit.dec = 1;
	g_numEdit.value = g_batteryTypeSetting.minDischargeV;
	LCD_DrawText(0, 0, g_txtBatMinDischargeV[g_language], 0);
	NumEdit_Step(10, row, NUMEDIT_OPEN, "V");
	if (g_batteryTypeSetting.type == BATTYPE_DOWELL)   /* CE_MODIFIED (added): Dowell sends this one too, PYLON does not */
		CE_Bat_DrawOverride(g_bms.minDischargeV);
}

/* 0x2ADB8 - Low(V)Protection: below the min discharge voltage (max 54.0 V) */
void Menu_BatLowVProt(void)
{
	uint8_t row = 3;
	NAV_PUSH_SEL();
	g_menuLast = 2;
	g_menuSel = 0;
	BAT_KEYS2(0, BatLowVProt_Back, Bat_ApplyLowVProt, BatLowVProt_Up, BatLowVProt_Down)
	BAT_KEYS2(1, BatLowVProt_Back, Bat_ApplyLowVProt, BatLowVProt_Up, BatLowVProt_Down)
	BAT_KEYS2(2, BatLowVProt_Back, Bat_ApplyLowVProt, BatLowVProt_Up, BatLowVProt_Down)
	LCD_Clear();
	if (g_batteryTypeSetting.type == BATTYPE_AMASS || g_batteryTypeSetting.type == BATTYPE_PYLON || g_batteryTypeSetting.type == BATTYPE_ALPHA
		|| g_batteryTypeSetting.type == BATTYPE_LG || g_batteryTypeSetting.type == BATTYPE_GENERAL || g_batteryTypeSetting.type == BATTYPE_DOWELL)
	{
		if (g_batteryTypeSetting.minDischargeV - 1 > 540)
			g_numEdit.max = 540;
		else
			g_numEdit.max = g_batteryTypeSetting.minDischargeV - 1;
		g_numEdit.min = 460;
	}
	else
	{
		if (g_batteryTypeSetting.minDischargeV - 1 > 540)
			g_numEdit.max = 540;
		else
			g_numEdit.max = g_batteryTypeSetting.minDischargeV - 1;
		g_numEdit.min = 425;
	}
	g_numEdit.dec = 1;
	g_numEdit.value = g_batteryTypeSetting.lowVProt;
	LCD_DrawText(0, 0, g_txtBatLowVProt[g_language], 0);
	NumEdit_Step(10, row, NUMEDIT_OPEN, "V");
}

/* 0x2A598 - Discharge Depth: EPS (off-grid) and on-grid, 0..90 % (type 1 unless Trina: 80 %, more with a lower
 * Force charge at SOC) */
void Menu_BatDischargeDepth(void)
{
	NAV_PUSH_SEL();
	g_menuLast = 2;
	g_menuSel = 0;
	BAT_KEYS2(0, BatDischargeDepth_Back, BatPctPair_Apply, BatDischargeDepth_Up, NumStep_Row2or6)
	BAT_KEYS2(1, BatDischargeDepth_Back, BatPctPair_Apply, BatDischargeDepth_Up, NumStep_Row2or6)
	BAT_KEYS2(2, BatDischargeDepth_Back, BatPctPair_Apply, BatDischargeDepth_Up, NumStep_Row2or6)
	LCD_Clear();
	/* CE_MODIFIED: PYLON (not Trina) 80..90, 95 - Force charge at SOC (original: 80); 90 for the others, as original */
	g_numEdit.max = CE_Depth_Limit(g_batteryTypeSetting.type);
	g_numEdit.min = 0;
	g_numEdit.dec = 0;
	/* CE_MODIFIED: closer together, the numbers at the right edge (original: rows 0..2 and 4..6, column 10): room for the hint */
	LCD_DrawText(0, 0, g_txtBatDischargeDepth[g_language], 0);
	LCD_DrawText(0, 2, "EPS", 0);
	LCD_DrawText(4, 2, g_txtBatDischargeDepth[g_language], 0);
	/* CE_MODIFIED: both values as "Save" will store them (original: g_bms, the stored ones: after "Success" without Save the
	 * screen showed the old value again, and OK then took that one) */
	g_numEdit.value = g_batteryTypeSetting.depthOffGrid;
	LCD_DrawText(0, DEPTH_ROW_EPS, "(off-grid)", 0);
	NumEdit_Step(DEPTH_COL, DEPTH_ROW_EPS, NUMEDIT_SHOW, "%");
	g_numEdit.value = g_batteryTypeSetting.depthOnGrid;
	LCD_DrawText(0, DEPTH_ROW_ON, "(on-grid)", 0);
	NumEdit_Step(DEPTH_COL, DEPTH_ROW_ON, NUMEDIT_OPEN, "%");
	if (g_batteryTypeSetting.type == BATTYPE_PYLON)
		CE_Force_DrawDepthHint(g_numEdit.max);   /* CE_MODIFIED (added): the stored depth above the maximum, or how to go deeper */
}

/* 0x30D20 - password, then the Battery Parameter screen */
void Menu_GoBatteryParam(void)
{
	SF_SET(b2, f1, 0);   /* CE_MODIFIED: SF_SET */
	g_pwdCancelScreen = Menu_Back;
	g_pwdOkScreen = Menu_BatteryParam;
	Menu_Password();
}

/* 0x30CB0 - Settings: OK on "Battery Parameter" */
void Menu_Settings_OkBattery(void)
{
	NAV_PUSH_SEL();
	NAV_PUSH_SCR(g_curScreen);
	g_menuSel = g_menuLast = 0;
	Msg_InputPassword();
	Menu_GoBatteryParam();
}

/* 0x2E350 - battery type selected: save it, keep the edited parameters, restart the BMS link */
void Bat_ApplySettings(void)
{
	*(uint16_t *)&g_bms = g_menuSel;
	BatType_Save();
	MemCopy(&g_batteryTypeSetting, &g_bms, sizeof(g_bms));
	BatType_CopyName();
	MemCopy(&g_bms, &g_batteryTypeSetting, sizeof(g_bms));
	Uart2_Setup();
	BmsCan_Init();
	SetupWizard_Next();
}

/* 0x2BCCC - OK on the battery type list: the line becomes the battery type (the list order
 * depends on Trina / SN 0x5A / standard), take its parameters, confirm */
void Menu_BatteryParam_Ok(void)
{
	uint8_t i;
	int kept;   /* CE_MODIFIED (added) */
	CE_BatType_Keep();   /* CE_MODIFIED (added): for Back on the message */
	g_batTypeApplied = 0;
	MemCopy(&g_batteryTypeSetting, &g_bms, sizeof(g_bms));
	if (g_oemTrina == 1) {
		if (g_menuSel == 0)
			g_batteryTypeSetting.type = BATTYPE_AMASS;
		else if (g_menuSel == 1)
			g_batteryTypeSetting.type = BATTYPE_PYLON;
		else if (g_menuSel == 2)
			g_batteryTypeSetting.type = BATTYPE_GENERAL;
		else
			g_batteryTypeSetting.type = BATTYPE_DEFAULT;
	} else if (g_productSN[0] == SERIAL_AZZURRO) {
		if (g_menuSel == 0)
			g_batteryTypeSetting.type = BATTYPE_AMASS;
		else if (g_menuSel == 1)
			g_batteryTypeSetting.type = BATTYPE_LG;
		else if (g_menuSel == 2)
			g_batteryTypeSetting.type = BATTYPE_PYLON;
		else if (g_menuSel == 3)
			g_batteryTypeSetting.type = BATTYPE_GENERAL;
		else if (g_menuSel == 4)
			g_batteryTypeSetting.type = BATTYPE_DOWELL;
		else
			g_batteryTypeSetting.type = BATTYPE_DEFAULT;
	} else {
		if (g_menuSel == 0)
			g_batteryTypeSetting.type = BATTYPE_AMASS;
		else if (g_menuSel == 1)
			g_batteryTypeSetting.type = BATTYPE_LG;
		else if (g_menuSel == 2)
			g_batteryTypeSetting.type = BATTYPE_PYLON;
		else if (g_menuSel == 3)
			g_batteryTypeSetting.type = BATTYPE_ALPHA;
		else if (g_menuSel == 4)
			g_batteryTypeSetting.type = BATTYPE_GENERAL;
		else if (g_menuSel == 5)
			g_batteryTypeSetting.type = BATTYPE_DOWELL;
		else
			g_batteryTypeSetting.type = BATTYPE_DEFAULT;
	}
	BatType_CopyName();
	kept = CE_Force_KeepDepth();   /* CE_MODIFIED (added): the stored type picked again keeps its Discharge Depth (gcc/port/ce_menu.c) */
	for (i = 0; i < BATTYPE_COUNT; i++) {
		/* CE_MODIFIED: Back undoes the pick: the type list again (Sofar: Back did nothing) */
		g_menu[i].back = CE_BatType_Undo;
		g_menu[i].down = Menu_Nop;
		g_menu[i].ok = Menu_SettingsList;
		g_menu[i].up = Menu_Nop;
	}
	CE_BatType_Message(kept);   /* CE_MODIFIED: what was loaded, and that nothing is stored yet (original: Msg_SetOk, "Success") */
	SF_SET(b2, f1, 1);   /* CE_MODIFIED: SF_SET */
}

/* 0x2F220 - Battery Parameter list: type, capacity (not for the BMS battery types 0..5),
 * discharge depth, brand (type 1 only), Save */
void Menu_BatteryParamList(void)
{
	uint8_t i, k, row, page, pages;

	LCD_Clear();
	i = 0;
	g_menu[i].ok = Menu_BatteryParam;
	g_menu[i++].text = g_txtBatParam[0][g_language];
	if (!(g_batteryTypeSetting.type == BATTYPE_AMASS || g_batteryTypeSetting.type == BATTYPE_PYLON || g_batteryTypeSetting.type == BATTYPE_ALPHA
		|| g_batteryTypeSetting.type == BATTYPE_LG || g_batteryTypeSetting.type == BATTYPE_GENERAL || g_batteryTypeSetting.type == BATTYPE_DOWELL)) {
		g_menu[i].ok = Menu_BatCapacity;
		g_menu[i++].text = g_txtBatParam[1][g_language];
	}
	g_menu[i].ok = Menu_BatDischargeDepth;
	g_menu[i++].text = g_txtBatParam[2][g_language];
	if (g_batteryTypeSetting.type == BATTYPE_PYLON) {
		g_menu[i].ok = Menu_BatBrand;
		g_menu[i++].text = g_txtBatVoltLimits[1][g_language];
	}
	g_menu[i].ok = BatParam_Apply;
	g_menu[i].text = g_txtSysInit[1][g_language];
	g_menuLast = i;
	for (i = 0; i <= g_menuLast; i++) {
		g_menu[i].back = SettingsList_Back;
		g_menu[i].down = g_menu[i].up = MenuList_UpDown;
	}
	page = g_menuSel / 9;
	pages = (g_menuLast + 1) / 9;
	k = page * 9;
	for (row = 0; row < (pages != page ? 9 : g_menuLast + 1 - pages * 9); row++, k++)
		Menu_DrawLine(k + 1, row, g_menu[k].text, g_menuSel == k ? 1 : 0);
}

#define C5A8 ((const char *(*)[10])g_txtBatLowVProt)   /* rows: Low(V)Protection, Min Discharge(V), Empty, Full, Brand */

/* 0x2ED84 - Battery Parameter list with the user-defined battery items (capacity, voltages,
 * currents; only for the types that need them) and ForceCharge for lead-acid / AZZURRO */
void Menu_BatteryParamListFull(void)
{
	uint8_t i, k, row, page, pages;

	LCD_Clear();
	i = 0;
	g_menu[i].ok = Menu_BatteryParam;
	g_menu[i++].text = g_txtBatParam[0][g_language];
	if (!(g_batteryTypeSetting.type == BATTYPE_AMASS || g_batteryTypeSetting.type == BATTYPE_PYLON || g_batteryTypeSetting.type == BATTYPE_ALPHA
		|| g_batteryTypeSetting.type == BATTYPE_LG || g_batteryTypeSetting.type == BATTYPE_GENERAL || g_batteryTypeSetting.type == BATTYPE_DOWELL)) {
		g_menu[i].ok = Menu_BatCapacity;
		g_menu[i++].text = g_txtBatParam[1][g_language];
	}
	g_menu[i].ok = Menu_BatDischargeDepth;
	g_menu[i++].text = g_txtBatParam[2][g_language];
	g_menu[i].ok = Menu_BatMaxChargeA;
	g_menu[i++].text = g_txtBatParam[3][g_language];
	if (!(g_batteryTypeSetting.type == BATTYPE_ALPHA || g_batteryTypeSetting.type == BATTYPE_GENERAL || g_batteryTypeSetting.type == BATTYPE_AMASS
		|| g_batteryTypeSetting.type == BATTYPE_LG)) {
		g_menu[i].ok = Menu_BatOverVProt;
		g_menu[i++].text = g_txtBatParam[4][g_language];
		g_menu[i].ok = Menu_BatMaxChargeV;
		g_menu[i++].text = g_txtBatParam[5][g_language];
	}
	g_menu[i].ok = Menu_BatMaxDischargeA;
	g_menu[i++].text = g_txtBatParam[6][g_language];
	if (!(g_batteryTypeSetting.type == BATTYPE_AMASS || g_batteryTypeSetting.type == BATTYPE_PYLON || g_batteryTypeSetting.type == BATTYPE_ALPHA
		|| g_batteryTypeSetting.type == BATTYPE_LG || g_batteryTypeSetting.type == BATTYPE_GENERAL || g_batteryTypeSetting.type == BATTYPE_DOWELL)) {
		g_menu[i].ok = Menu_BatLowVProt;
		g_menu[i++].text = C5A8[0][g_language];
	}
	if (!(g_batteryTypeSetting.type == BATTYPE_ALPHA || g_batteryTypeSetting.type == BATTYPE_GENERAL || g_batteryTypeSetting.type == BATTYPE_AMASS
		|| g_batteryTypeSetting.type == BATTYPE_LG)) {
		g_menu[i].ok = Menu_BatMinDischargeV;
		g_menu[i++].text = C5A8[1][g_language];
	}
	if (!(g_batteryTypeSetting.type == BATTYPE_AMASS || g_batteryTypeSetting.type == BATTYPE_PYLON || g_batteryTypeSetting.type == BATTYPE_ALPHA
		|| g_batteryTypeSetting.type == BATTYPE_LG || g_batteryTypeSetting.type == BATTYPE_GENERAL || g_batteryTypeSetting.type == BATTYPE_DOWELL)) {
		g_menu[i].ok = Menu_BatEmptyV;
		g_menu[i++].text = C5A8[2][g_language];
		g_menu[i].ok = Menu_BatFullV;
		g_menu[i++].text = C5A8[3][g_language];
	}
	if (g_batteryTypeSetting.type == BATTYPE_PYLON) {
		g_menu[i].ok = Menu_BatBrand;
		g_menu[i++].text = C5A8[4][g_language];
	}
	if (g_batteryTypeSetting.type == BATTYPE_AMASS || (g_productSN[0] == SERIAL_AZZURRO
		&& (g_batteryTypeSetting.type == BATTYPE_GENERAL || g_batteryTypeSetting.type == BATTYPE_PYLON))) {
		g_menu[i].text = g_txtForceCharge[0][g_language];
		g_menu[i++].ok = Menu_ForceChargeEn;
		g_menu[i].text = g_txtForceCharge[1][g_language];
		g_menu[i++].ok = Menu_ForceChargeTime;
	}
	g_menu[i].ok = BatParam_Apply;
	g_menu[i].text = g_txtSysInit[1][g_language];
	g_menuLast = i;
	for (i = 0; i <= g_menuLast; i++) {
		g_menu[i].down = g_menu[i].up = TextList_UpDownPage;
		g_menu[i].back = SettingsList_Back;
	}
	page = g_menuSel / 9;
	pages = (g_menuLast + 1) / 9;
	k = page * 9;
	for (row = 0; row < (pages != page ? 9 : g_menuLast + 1 - pages * 9); row++, k++)
		Menu_DrawLine(k + 1, row, g_menu[k].text, g_menuSel == k ? 1 : 0);
}

#define LANG2 (g_language > LANG_ENGLISH ? LANG_ENGLISH : g_language)

/* CE_MODIFIED: Back on the Battery Type list when it was opened from Enter Setting: leave without
 * a change, to the Battery Parameter line of Enter Setting. Undoes the selection that
 * Menu_BatteryParam pushed, then Menu_Back takes the line and screen pushed by
 * Menu_Settings_OkBattery. Sofar's firmware had no way out but picking a type. */
static void BatteryType_Cancel(void)
{
	NAV_POP_SEL();
	Menu_Back();
}

/* 0x29FCC - Battery Type list: the brands of the OEM variant (Trina: 4, AZZURRO: 6, others: 7),
 * cursor on the configured type (g_bms[0]); Back is locked while g_stateFlags +2 bit 1 is 0 */
void Menu_BatteryParam(void)
{
	uint8_t i, k, row, page, pages;

	do {
		g_navSel.sel[g_navSel.depth] = 0;
		if (g_navSel.depth < 9)
			g_navSel.depth++;
	} while (0);
	if (g_oemTrina == 1)
		g_menuLast = 3;
	else if (g_productSN[0] == SERIAL_AZZURRO)
		g_menuLast = 5;
	else
		g_menuLast = 6;
	g_menuSel = *(const uint8_t *)&g_bms.type;   /* its low byte; below: the type becomes its line */
	if (g_oemTrina == 1) {
		if (g_menuSel == BATTYPE_AMASS)
			g_menuSel = 0;
		else if (g_menuSel == BATTYPE_PYLON)
			g_menuSel = 1;
		else if (g_menuSel == BATTYPE_GENERAL)
			g_menuSel = 2;
		else if (g_menuSel == BATTYPE_DEFAULT)
			g_menuSel = 3;
	} else if (g_productSN[0] == SERIAL_AZZURRO) {
		if (g_menuSel == BATTYPE_AMASS)
			g_menuSel = 0;
		else if (g_menuSel == BATTYPE_LG)
			g_menuSel = 1;
		else if (g_menuSel == BATTYPE_PYLON)
			g_menuSel = 2;
		else if (g_menuSel == BATTYPE_GENERAL)
			g_menuSel = 3;
		else if (g_menuSel == BATTYPE_DOWELL)
			g_menuSel = 4;
		else if (g_menuSel == BATTYPE_DEFAULT)
			g_menuSel = 5;
	} else {
		if (g_menuSel == BATTYPE_AMASS)
			g_menuSel = 0;
		else if (g_menuSel == BATTYPE_LG)
			g_menuSel = 1;
		else if (g_menuSel == BATTYPE_PYLON)
			g_menuSel = 2;
		else if (g_menuSel == BATTYPE_ALPHA)
			g_menuSel = 3;
		else if (g_menuSel == BATTYPE_GENERAL)
			g_menuSel = 4;
		else if (g_menuSel == BATTYPE_DOWELL)
			g_menuSel = 5;
		else if (g_menuSel == BATTYPE_DEFAULT)
			g_menuSel = 6;
	}
	if (g_menuSel > g_menuLast)
		g_menuSel = g_menuLast;
	for (i = 0; i < g_menuLast + 1; i++) {
		if (!g_stateFlags.b2.f1)
			g_menu[i].back = BatteryType_Cancel;   /* CE_MODIFIED: was Menu_Nop (Back locked until a type was picked) */
		else
			g_menu[i].back = BatteryParam_Back;
		g_menu[i].ok = Menu_BatteryParam_Ok;
		g_menu[i].down = g_menu[i].up = TextList_UpDown;
		if (g_oemTrina == 1) {
			if (i == 0)
				g_menu[i].text = g_batNamesTrina[BATTYPE_AMASS][LANG2];
			else if (i == 1)
				g_menu[i].text = g_batNamesTrina[BATTYPE_PYLON][LANG2];
			else if (i == 2)
				g_menu[i].text = g_batNamesTrina[BATTYPE_GENERAL][LANG2];
			else
				g_menu[i].text = g_batNamesTrina[BATTYPE_DEFAULT][LANG2];
		} else if (g_productSN[0] == SERIAL_AZZURRO) {
			if (i == 0)
				g_menu[i].text = g_batNamesAzzurro[BATTYPE_AMASS][LANG2];
			else if (i == 1)
				g_menu[i].text = g_batNamesAzzurro[BATTYPE_LG][LANG2];
			else if (i == 2)
				g_menu[i].text = g_batNamesAzzurro[BATTYPE_PYLON][LANG2];
			else if (i == 3)
				g_menu[i].text = g_batNamesAzzurro[BATTYPE_GENERAL][LANG2];
			else if (i == 4)
				g_menu[i].text = g_batNamesAzzurro[BATTYPE_DOWELL][LANG2];
			else
				g_menu[i].text = g_batNamesAzzurro[BATTYPE_DEFAULT][LANG2];
		} else {
			if (i == 0)
				g_menu[i].text = g_batNamesDefault[BATTYPE_AMASS][LANG2];
			else if (i == 1)
				g_menu[i].text = g_batNamesDefault[BATTYPE_LG][LANG2];
			else if (i == 2)
				g_menu[i].text = g_batNamesDefault[BATTYPE_PYLON][LANG2];
			else if (i == 3)
				g_menu[i].text = g_batNamesDefault[BATTYPE_ALPHA][LANG2];
			else if (i == 4)
				g_menu[i].text = g_batNamesDefault[BATTYPE_GENERAL][LANG2];
			else if (i == 5)
				g_menu[i].text = g_batNamesDefault[BATTYPE_DOWELL][LANG2];
			else
				g_menu[i].text = g_batNamesDefault[BATTYPE_DEFAULT][LANG2];
		}
	}
	LCD_Clear();
	page = g_menuSel / 9;
	pages = (g_menuLast + 1) / 9;
	k = page * 9;
	for (row = 0; row < (pages != page ? 9 : g_menuLast + 1 - pages * 9); row++, k++)
		Menu_DrawLine(k + 1, row, g_menu[k].text, g_menuSel == k ? 1 : 0);
}
