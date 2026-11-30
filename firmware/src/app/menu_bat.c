/* Battery parameter editor screens (Battery Parameter menu, user defined battery). */
#include <stdint.h>
#include "menu.h"
#include "me3k_enums.h"

#define u8  uint8_t
#define u16 uint16_t

typedef struct {
	u16 type;                /* +0x00 */
	u16 capacity;            /* +0x02 Ah */
	u16 _04;
	u16 maxChargeV;          /* +0x06 x0.1 V */
	u16 maxChargeA;          /* +0x08 x0.01 A */
	u16 overVProt;           /* +0x0A x0.1 V */
	u16 minDischargeV;       /* +0x0C x0.1 V */
	u16 maxDischargeA;       /* +0x0E x0.01 A */
	u16 lowVProt;            /* +0x10 x0.1 V */
	u16 depthOffGrid;        /* +0x12 % */
	u16 depthOnGrid;         /* +0x14 % */
	u16 emptyV;              /* +0x16 x0.01 V */
	u16 fullV;               /* +0x18 x0.01 V */
} BatSet_t;
extern BatSet_t g_batteryTypeSetting;
extern void BatAmps_Up(void), BatAmps_Down(void);   /* 0x27C00 0x27BE8 */

#define BAT_KEYS(i, back_, ok_) BAT_KEYS2(i, back_, ok_, BatAmps_Up, BatAmps_Down)
#define BAT_KEYS2(i, back_, ok_, up_, down_) \
	g_menu[i].back = back_; \
	g_menu[i].ok = ok_; \
	g_menu[i].up = up_; \
	g_menu[i].down = down_;

extern const char *g_txtBatMaxDischargeA[];   /* 0x2007C580 "Max Discharge(A)" */
extern void BatMaxDischargeA_Back(void), Bat_ApplyMaxDischargeA(void);   /* 0x2A844 */

/* 0x2A750 - Max Discharge(A) 0..70.00 */
void Menu_BatMaxDischargeA(void)
{
	u8 row = 3;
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
	NumEdit_Step(10, row, 4, "A");
}
extern const char *g_txtBatMaxChargeA[], *g_txtBatOverVProt[];   /* 0x2007C530 0x2007C508 "Max Charge(A)", "Over(V)Protection" */
extern void BatMaxChargeA_Back(void), Bat_ApplyMaxChargeA(void), BatMaxChargeA_Up(void), BatMaxChargeA_Down(void);   /* 0x27C60 0x27C48 0x2AA90 */
extern void BatOverVProt_Back(void), Bat_ApplyOverVProt(void), BatOverVProt_Up(void), BatOverVProt_Down(void);   /* 0x27C30 0x27C18 0x2A96C */

/* 0x2A99C - Max Charge(A) 0..65.00 */
void Menu_BatMaxChargeA(void)
{
	u8 row = 3;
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
	LCD_DrawText(0, 0, g_txtBatMaxChargeA[g_language], 0);
	NumEdit_Step(10, row, 4, "A");
}

#ifndef __CC_ARM
extern void CE_Prot_DrawHint(void);
#endif
/* 0x2A874 - Over(V)Protection: at least the max charge voltage (47.0 V) .. 59.3 V */
void Menu_BatOverVProt(void)
{
	u8 row = 3;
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
	NumEdit_Step(10, row, 4, "V");
#ifndef __CC_ARM
	CE_Prot_DrawHint();   /* Community Edition: where the per-cell limits are (gcc/port/ce_menu.c) */
#endif
}
extern const char *g_txtBatCapacity[];   /* 0x2007C4B8 "Battery Capacity" */
extern void Menu_BackToSettingsList(void), Bat_ApplyCapacity(void), BatCapacity_Up(void), BatCapacity_Down(void);   /* 0x25F94 0x25F7C */

/* 0x29EA8 - Battery Capacity 1..999 Ah */
void Menu_BatCapacity(void)
{
	u8 col, row;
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
extern const char *g_txtBatEmptyV[], *g_txtBatVoltLimits[];   /* 0x2007C5F8 0x2007C620 "Empty Discharged(V)", "Full Charged(V)" */
extern void BatEmptyV_Back(void), Bat_ApplyEmptyV(void), BatEmptyV_Up(void), BatEmptyV_Down(void);   /* 0x2D4F0 0x2D4D8 0x2B1DC */
extern void BatFullV_Back(void), Bat_ApplyFullV(void), BatFullV_Up(void), BatFullV_Down(void);   /* 0x2D520 0x2D508 0x2B31C */

/* 0x2B0CC - Empty Discharged(V) 42.50 .. min(54.00, full - 0.01) */
void Menu_BatEmptyV(void)
{
	u8 row = 3;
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
	NumEdit_Step(10, row, 4, "V");
}

/* 0x2B20C - Full Charged(V) max(47.01, empty + 0.01) .. 58.90 */
void Menu_BatFullV(void)
{
	u8 row = 3;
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
	LCD_DrawText(0, 0, g_txtBatVoltLimits[g_language], 0);
	NumEdit_Step(10, row, 4, "V");
}
extern const char *g_txtBatMaxChargeV[];   /* 0x2007C558 "Max Charge(V)" */
extern void BatMaxChargeV_Back(void), Bat_ApplyMaxChargeV(void), BatMaxChargeV_Up(void), BatMaxChargeV_Down(void);   /* 0x27C90 0x27C78 0x2ABD4 */

/* 0x2AAC0 - Max Charge(V): max(46.0, min discharge + 0.1) .. min(58.9, over protection - 0.1) */
void Menu_BatMaxChargeV(void)
{
	u8 row = 3;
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
	NumEdit_Step(10, row, 4, "V");
}
extern const char *g_txtBatMinDischargeV[];   /* 0x2007C5D0 "Min Discharge(V)" */
extern void BatMinDischargeV_Back(void), Bat_ApplyMinDischargeV(void), BatMinDischargeV_Up(void), BatMinDischargeV_Down(void);   /* 0x27D70 0x27D58 0x2AD88 */

/* 0x2AC04 - Min Discharge(V): limits depend on the battery type */
void Menu_BatMinDischargeV(void)
{
	u8 row = 3;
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
	NumEdit_Step(10, row, 4, "V");
}
extern const char *g_txtBatLowVProt[];   /* 0x2007C5A8 "Low(V)Protection" */
extern void BatLowVProt_Back(void), Bat_ApplyLowVProt(void), BatLowVProt_Up(void), BatLowVProt_Down(void);   /* 0x27DA0 0x27D88 0x2AF0C */

/* 0x2ADB8 - Low(V)Protection: below the min discharge voltage (max 54.0 V) */
void Menu_BatLowVProt(void)
{
	u8 row = 3;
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
	NumEdit_Step(10, row, 4, "V");
}
extern const char *g_txtBatDischargeDepth[];   /* 0x2007C4E0 "Discharge Depth" */
extern u8 g_oemTrina;
extern struct { u8 b0[0x12]; u16 depthOffGrid; u16 depthOnGrid; } g_bms;
extern void BatDischargeDepth_Back(void), maybe_BatPctPair_Apply(void), BatDischargeDepth_Up(void), NumStep_Row2or6(void);   /* 0x26B30 0x2A70C */

/* 0x2A598 - Discharge Depth: EPS (off-grid) and on-grid, 0..90 % (80 % for type 1 unless Trina) */
void Menu_BatDischargeDepth(void)
{
	u8 row = 2;
	NAV_PUSH_SEL();
	g_menuLast = 2;
	g_menuSel = 0;
	BAT_KEYS2(0, BatDischargeDepth_Back, maybe_BatPctPair_Apply, BatDischargeDepth_Up, NumStep_Row2or6)
	BAT_KEYS2(1, BatDischargeDepth_Back, maybe_BatPctPair_Apply, BatDischargeDepth_Up, NumStep_Row2or6)
	BAT_KEYS2(2, BatDischargeDepth_Back, maybe_BatPctPair_Apply, BatDischargeDepth_Up, NumStep_Row2or6)
	LCD_Clear();
	g_numEdit.max = 90;
	if (g_batteryTypeSetting.type == BATTYPE_PYLON)
	{
		if (g_oemTrina == 1)
			g_numEdit.max = 90;
		else
			g_numEdit.max = 80;
	}
	g_numEdit.min = 0;
	g_numEdit.dec = 0;
	LCD_DrawText(0, 0, g_txtBatDischargeDepth[g_language], 0);
	LCD_DrawText(0, row + 2, "EPS", 0);
	LCD_DrawText(4, row + 2, g_txtBatDischargeDepth[g_language], 0);
	g_numEdit.value = g_bms.depthOffGrid;
	LCD_DrawText(0, row + 3, "(off-grid)", 0);
	NumEdit_Step(10, row + 4, 6, "%");
	g_numEdit.value = g_bms.depthOnGrid;
	LCD_DrawText(0, row - 1, "(on-grid)", 0);
	NumEdit_Step(10, row, 4, "%");
}
extern struct { u8 b0[2]; struct { u8 f0 : 1; u8 f1 : 1; u8 f2 : 6; } b2; } g_stateFlags;   /* 0x100014B0 */
extern Fn_t g_pwdCancelScreen, g_pwdOkScreen;
extern void Menu_Password(void), Menu_BatteryParam(void), Msg_InputPassword(void);   /* 0x20B58 */

/* 0x30D20 - password, then the Battery Parameter screen */
void Menu_GoBatteryParam(void)
{
	g_stateFlags.b2.f1 = 0;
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

extern void BatType_Save(void), MemCopy(void *dst, const void *src, u16 n), BatType_CopyName(void);
extern void Uart2_Setup(void), BmsCan_Init(void), likely_SetupWizard_Next(void);

/* 0x2E350 - battery type selected: save it, keep the edited parameters, restart the BMS link */
void Bat_ApplySettings(void)
{
	*(u16 *)&g_bms = g_menuSel;
	BatType_Save();
	MemCopy(&g_batteryTypeSetting, &g_bms, 0x44);
	BatType_CopyName();
	MemCopy(&g_bms, &g_batteryTypeSetting, 0x44);
	Uart2_Setup();
	BmsCan_Init();
	likely_SetupWizard_Next();
}

extern u8 g_unk_2007c21f;
extern u8 g_productSN;
extern void Msg_SetOk(void), Menu_SettingsList(void);

/* 0x2BCCC - OK on the battery type list: the line becomes the battery type (the list order
 * depends on Trina / SN 0x5A / standard), take its parameters, confirm */
void Menu_BatteryParam_Ok(void)
{
	u8 i;
	g_unk_2007c21f = 0;
	MemCopy(&g_batteryTypeSetting, &g_bms, 0x44);
	if (g_oemTrina == 1) {
		if (g_menuSel == 0)
			g_batteryTypeSetting.type = BATTYPE_AMASS;
		else if (g_menuSel == 1)
			g_batteryTypeSetting.type = BATTYPE_PYLON;
		else if (g_menuSel == 2)
			g_batteryTypeSetting.type = BATTYPE_GENERAL;
		else
			g_batteryTypeSetting.type = BATTYPE_DEFAULT;
	} else if (g_productSN == 0x5A) {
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
	for (i = 0; i < 7; i++) {
		g_menu[i].back = Menu_Nop;
		g_menu[i].down = Menu_Nop;
		g_menu[i].ok = Menu_SettingsList;
		g_menu[i].up = Menu_Nop;
	}
	Msg_SetOk();
	g_stateFlags.b2.f1 = 1;
}

extern const char *g_txtBatParam[][10];   /* 0x2007C490: "Battery Type", "Battery Capacity", "Discharge Depth" */
extern const char *g_txtSysInit[][10];
extern void BatParam_Apply(void), SettingsList_Back(void), maybe_MenuList_UpDown(void), Menu_BatBrand(void);
extern void Menu_DrawLine(u8 n, u8 row, const char *text, u8 sel);

/* 0x2F220 - Battery Parameter list: type, capacity (not for the BMS battery types 0..5),
 * discharge depth, brand (type 1 only), Save */
void Menu_BatteryParamList(void)
{
	u8 i, k, row, page, pages;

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
		g_menu[i++].text = ((const char *(*)[10])g_txtBatVoltLimits)[1][g_language];
	}
	g_menu[i].ok = BatParam_Apply;
	g_menu[i].text = g_txtSysInit[1][g_language];
	g_menuLast = i;
	for (i = 0; i <= g_menuLast; i++) {
		g_menu[i].back = SettingsList_Back;
		g_menu[i].down = g_menu[i].up = maybe_MenuList_UpDown;
	}
	page = g_menuSel / 9;
	pages = (g_menuLast + 1) / 9;
	k = page * 9;
	for (row = 0; row < (pages != page ? 9 : g_menuLast + 1 - pages * 9); row++, k++)
		Menu_DrawLine(k + 1, row, g_menu[k].text, g_menuSel == k ? 1 : 0);
}

#define C5A8 ((const char *(*)[10])g_txtBatLowVProt)   /* rows: Low(V)Protection, Min Discharge(V), Empty, Full, Brand */
extern const char *g_txtForceCharge[][10];  /* 0x2007CD00 ForceCharge Enable / Time */
extern void Menu_BatDischargeDepth(void), Menu_BatMaxChargeA(void), Menu_BatOverVProt(void);
extern void Menu_BatMaxChargeV(void), Menu_BatMaxDischargeA(void), Menu_BatLowVProt(void);
extern void Menu_BatMinDischargeV(void), Menu_BatEmptyV(void), Menu_BatFullV(void), Menu_BatCapacity(void);
extern void Menu_ForceChargeEn(void), Menu_ForceChargeTime(void), TextList_UpDownPage(void);

/* 0x2ED84 - Battery Parameter list with the user-defined battery items (capacity, voltages,
 * currents; only for the types that need them) and ForceCharge for lead-acid / AZZURRO */
void maybe_Menu_BatteryParamListFull(void)
{
	u8 i, k, row, page, pages;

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
	if (g_batteryTypeSetting.type == BATTYPE_AMASS || (g_productSN == 'Z'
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

extern const char *g_batNamesTrina[][2], *g_batNamesAzzurro[][2], *g_batNamesDefault[][2];   /* 0x2007C440 0x2007C3D0 0x2007C408 battery names (en, 2nd language) */
extern void TextList_UpDown(void), BatteryParam_Back(void);   /* 0x2A524 */
#define LANG2 (g_language > 1 ? 1 : g_language)

/* 0x29FCC - Battery Type list: the brands of the OEM variant (Trina: 4, AZZURRO: 6, others: 7),
 * cursor on the configured type (g_bms[0]); Back is locked while g_stateFlags +2 bit 1 is 0 */
void Menu_BatteryParam(void)
{
	u8 i, k, row, page, pages;

	do {
		g_navSel.sel[g_navSel.depth] = 0;
		if (g_navSel.depth < 9)
			g_navSel.depth++;
	} while (0);
	if (g_oemTrina == 1)
		g_menuLast = 3;
	else if (g_productSN == 'Z')
		g_menuLast = 5;
	else
		g_menuLast = 6;
	g_menuSel = g_bms.b0[0];
	if (g_oemTrina == 1) {
		if (g_menuSel == 0)
			g_menuSel = 0;
		else if (g_menuSel == 1)
			g_menuSel = 1;
		else if (g_menuSel == 4)
			g_menuSel = 2;
		else if (g_menuSel == 6)
			g_menuSel = 3;
	} else if (g_productSN == 'Z') {
		if (g_menuSel == 0)
			g_menuSel = 0;
		else if (g_menuSel == 2)
			g_menuSel = 1;
		else if (g_menuSel == 1)
			g_menuSel = 2;
		else if (g_menuSel == 4)
			g_menuSel = 3;
		else if (g_menuSel == 5)
			g_menuSel = 4;
		else if (g_menuSel == 6)
			g_menuSel = 5;
	} else {
		if (g_menuSel == 0)
			g_menuSel = 0;
		else if (g_menuSel == 2)
			g_menuSel = 1;
		else if (g_menuSel == 1)
			g_menuSel = 2;
		else if (g_menuSel == 3)
			g_menuSel = 3;
		else if (g_menuSel == 4)
			g_menuSel = 4;
		else if (g_menuSel == 5)
			g_menuSel = 5;
		else if (g_menuSel == 6)
			g_menuSel = 6;
	}
	if (g_menuSel > g_menuLast)
		g_menuSel = g_menuLast;
	for (i = 0; i < g_menuLast + 1; i++) {
		if (!g_stateFlags.b2.f1)
			g_menu[i].back = Menu_Nop;
		else
			g_menu[i].back = BatteryParam_Back;
		g_menu[i].ok = Menu_BatteryParam_Ok;
		g_menu[i].down = g_menu[i].up = TextList_UpDown;
		if (g_oemTrina == 1) {
			if (i == 0)
				g_menu[i].text = g_batNamesTrina[0][LANG2];
			else if (i == 1)
				g_menu[i].text = g_batNamesTrina[1][LANG2];
			else if (i == 2)
				g_menu[i].text = g_batNamesTrina[4][LANG2];
			else
				g_menu[i].text = g_batNamesTrina[6][LANG2];
		} else if (g_productSN == 'Z') {
			if (i == 0)
				g_menu[i].text = g_batNamesAzzurro[0][LANG2];
			else if (i == 1)
				g_menu[i].text = g_batNamesAzzurro[2][LANG2];
			else if (i == 2)
				g_menu[i].text = g_batNamesAzzurro[1][LANG2];
			else if (i == 3)
				g_menu[i].text = g_batNamesAzzurro[4][LANG2];
			else if (i == 4)
				g_menu[i].text = g_batNamesAzzurro[5][LANG2];
			else
				g_menu[i].text = g_batNamesAzzurro[6][LANG2];
		} else {
			if (i == 0)
				g_menu[i].text = g_batNamesDefault[0][LANG2];
			else if (i == 1)
				g_menu[i].text = g_batNamesDefault[2][LANG2];
			else if (i == 2)
				g_menu[i].text = g_batNamesDefault[1][LANG2];
			else if (i == 3)
				g_menu[i].text = g_batNamesDefault[3][LANG2];
			else if (i == 4)
				g_menu[i].text = g_batNamesDefault[4][LANG2];
			else if (i == 5)
				g_menu[i].text = g_batNamesDefault[5][LANG2];
			else
				g_menu[i].text = g_batNamesDefault[6][LANG2];
		}
	}
	LCD_Clear();
	page = g_menuSel / 9;
	pages = (g_menuLast + 1) / 9;
	k = page * 9;
	for (row = 0; row < (pages != page ? 9 : g_menuLast + 1 - pages * 9); row++, k++)
		Menu_DrawLine(k + 1, row, g_menu[k].text, g_menuSel == k ? 1 : 0);
}
