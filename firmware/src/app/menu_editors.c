/* Setting editor screens built from the shared editor macros (menu.h). */
#include "menu.h"
#include "me3k_enums.h"
#include "me3k/energy.h"
#include "me3k/modbus.h"
#include "me3k/settings.h"
#include "me3k/ui.h"
#include "me3k/events.h"
#define g_txtMiscPairs ((const char *(*)[2])g_txtMisc)   /* the table (me3k/ui.h: [n][10]) as [n][2] pairs */

MENU_OPTION_SCREEN(Menu_AntiRefluxCtrl, AntiReflux_ApplyEnable, g_optLimitBit, g_antiRefluxEn ? 1 : 0, g_txtAntiRefluxCtrl)
MENU_EDIT_SCREEN(Menu_RefluxPower, AntiReflux_ApplyPower, "W", 0, 3100, g_antiRefluxPower, g_txtRefluxPower)
MENU_OPTION_SCREEN(Menu_HardAntiRefluxCtrl, AntiReflux_ApplyHardEnable, g_optLimitBit, g_hardRefluxEn ? 1 : 0, g_txtHardAntiRefluxCtrl)
MENU_EDIT_SCREEN(Menu_HardRefluxPower, AntiReflux_ApplyHardPower, "W", 0, 3100, g_hardRefluxPower, g_txtHardRefluxPower)

#define OPTION_KEYS() \
	g_menuSel = g_menuLast = 0; \
	LCD_Clear(); \
	g_menu[0].back = Menu_Back; \
	g_menu[0].ok = NumEdit_OkOption; \
	g_menu[0].up = g_menu[0].down = NumEdit_UpDownOption;

/* 0x2FB8C - Meter Control on/off */
void Menu_MeterCtrl(void)
{
	OPTION_KEYS()
	g_numEdit.max = 1;
	g_numEdit.min = 0;
	g_numEdit.dec = 0;
	g_numEdit.value = g_meterCtrl == SETTING_ON ? 1 : 0;
	g_numEdit.options = (const char *)g_optLimitBit[g_language];
	g_numEdit.col = 8;
	g_numEdit.row = 4;
	g_numEdit.apply = MeterCtrl_Apply;
	LCD_DrawText(0, 0, g_txtMeterCtrl[g_language], 0);
	NumEdit_StepOption(g_numEdit.col, g_numEdit.row, NUMEDIT_OPEN, g_numEdit.options);
}

/* 0x2F484 - Logic interface on/off */
void Menu_LogicInterface(void)
{
	g_menuSel = g_menuLast = 0;
	LCD_Clear();
	g_menu[0].back = Menu_Back;
	g_menu[0].ok = NumEdit_OkOption;
	g_menu[0].down = g_menu[0].up = NumEdit_UpDownOption;
	g_numEdit.apply = LogicIf_Ok;
	g_numEdit.col = 8;
	g_numEdit.row = 4;
	g_numEdit.options = (const char *)g_optLimitBit[g_language];
	g_numEdit.max = 1;
	g_numEdit.min = 0;
	g_numEdit.dec = 0;
	g_numEdit.value = g_logicIf == SETTING_ON ? 1 : 0;
	LCD_DrawText(0, 0, g_txtLogicIf[g_language], 0);
	NumEdit_StepOption(g_numEdit.col, g_numEdit.row, NUMEDIT_OPEN, g_numEdit.options);
}

/* 0x2F530 - EPS mode on/off */
void Menu_EpsModeCtrl(void)
{
	uint8_t i;
	SYSF_B2_SET(SYSF_B2_LIVE_SCREEN, 0);   /* CE_MODIFIED: locked */
	NAV_PUSH_SEL();
	NAV_PUSH_SCR(g_curScreen);
	g_menuLast = 1;
	g_menuSel = 0;
	LCD_Clear();
	for (i = 0; i <= g_menuLast; i++)
	{
		g_menu[i].back = Menu_Back;
		g_menu[i].ok = NumEdit_OkOption;
		g_menu[i].down = g_menu[i].up = NumEdit_UpDownOption;
	}
	g_numEdit.max = 1;
	g_numEdit.min = 0;
	g_numEdit.dec = 0;
	g_numEdit.value = g_epsMode == SETTING_ON ? 1 : 0;
	g_numEdit.options = (const char *)g_optLimitBit[g_language];
	g_numEdit.col = 8;
	g_numEdit.row = 4;
	g_numEdit.apply = EpsMode_Ok;
	LCD_DrawText(0, 0, g_txtEpsMode[0][g_language], 0);
	NumEdit_StepOption(g_numEdit.col, g_numEdit.row, NUMEDIT_OPEN, g_numEdit.options);
}

#define EDIT_KEYS() \
	g_menuSel = g_menuLast = 0; \
	g_menu[0].back = Menu_Back; \
	g_menu[0].ok = NumEdit_Ok; \
	g_menu[0].down = g_menu[0].up = NumEdit_UpDown;

/* 0x30DB8 - CT Calibration -300..300 W */
void Menu_CtCalibration(void)
{
	EDIT_KEYS()
	g_numEdit.apply = CtCalib_Ok;
	g_numEdit.col = 8;
	g_numEdit.row = 4;
	g_numEdit.unit = "W";
	g_numEdit.max = 300;
	g_numEdit.min = -300;
	g_numEdit.dec = 0;
	g_numEdit.value = g_ctCalib;
	LCD_DrawText(0, 0, "CT Calibration", 0);
	NumEdit_Step(g_numEdit.col, g_numEdit.row, NUMEDIT_OPEN, g_numEdit.unit);
}

/* 0x32D84 - CTpv Scale Factor 1.00..5.00 */
void Menu_CtpvScale(void)
{
	EDIT_KEYS()
	g_numEdit.min = 100;
	g_numEdit.max = 500;
	g_numEdit.col = 10;
	g_numEdit.row = 3;
	g_numEdit.unit = "";
	g_numEdit.apply = Ctpv_ApplyScale;
	g_numEdit.dec = 2;
	g_numEdit.value = g_ctpvScale;
	LCD_DrawText(0, 0, g_txtCtpvScale[0][g_language], 0);
	NumEdit_Step(g_numEdit.col, g_numEdit.row, NUMEDIT_OPEN, g_numEdit.unit);
}

/* 0x3133C - Set EPS Changeover Time 1..600 s */
void Menu_EpsChangeoverTime(void)
{
	uint8_t i;
	uint8_t row = 3;
	g_menuLast = 2;
	g_menuSel = 0;
	for (i = 0; i <= g_menuLast; i++)
	{
		g_menu[i].back = EpsChangeover_Back;
		g_menu[i].ok = EpsChangeover_Apply;
		g_menu[i].up = EpsChangeover_Up;
		g_menu[i].down = EpsChangeover_Down;
	}
	LCD_Clear();
	if (g_epsChangeoverTime > 600)
		g_epsChangeoverTime = 599;
	g_numEdit.max = 600;
	g_numEdit.min = 1;
	g_numEdit.dec = 0;
	g_numEdit.value = g_epsChangeoverTime;
	LCD_DrawText(0, 0, g_txtEps[0][g_language], 0);
	NumEdit_Step(12, row + 1, NUMEDIT_OPEN, "s");
}

/* 0x31AC0 - Set ForceCharge Enable on/off */
void Menu_ForceChargeEn(void)
{
	NAV_PUSH_SEL();
	NAV_PUSH_SCR(g_curScreen);
	g_menuSel = g_menuLast = 0;
	LCD_Clear();
	g_menu[0].back = ForceChargeEn_Back;
	g_menu[0].ok = NumEdit_OkOption;
	g_menu[0].down = g_menu[0].up = NumEdit_UpDownOption;
	g_numEdit.apply = ForceCharge_ApplyEnable;
	g_numEdit.col = 8;
	g_numEdit.row = 4;
	g_numEdit.options = (const char *)g_optLimitBit[g_language];
	g_numEdit.max = 1;
	g_numEdit.min = 0;
	g_numEdit.dec = 0;
	g_numEdit.value = g_forceChargeEn == SETTING_ON ? 1 : 0;
	LCD_DrawText(0, 0, g_txtForceCharge[0][g_language], 0);
	NumEdit_StepOption(g_numEdit.col, g_numEdit.row, NUMEDIT_OPEN, g_numEdit.options);
}

/* 0x30EDC - CT Direction: option editor and the CT A/B/C power lines */
void Menu_CtDirection(void)
{
	g_menuSel = g_menuLast = 0;
	g_menu[0].back = CtDir_Back;
	g_menu[0].ok = NumEdit_OkOption;
	g_menu[0].down = g_menu[0].up = NumEdit_UpDownOption;
	g_numEdit.min = 0;
	g_numEdit.max = 1;
	g_numEdit.col = 8;
	g_numEdit.row = 8;
	g_numEdit.options = (const char *)g_txtMiscPairs[g_language > LANG_ENGLISH ? LANG_ENGLISH : g_language];
	g_numEdit.apply = CtDir_Apply;
	g_numEdit.value = g_ctDirection;
	LCD_Clear();
	LCD_DrawText(0, 0, g_txtCtDirection[g_language], 0);
	LCD_DrawText(3, 1, "CTA", 0);
	LCD_DrawText(3, 2, " PF", 0);
	LCD_DrawText(3, 3, "CTB", 0);
	LCD_DrawText(3, 4, " PF", 0);
	LCD_DrawText(3, 5, "CTC", 0);
	LCD_DrawText(3, 6, " PF", 0);
	NumEdit_StepOption(g_numEdit.col, g_numEdit.row, NUMEDIT_OPEN, g_numEdit.options);
	*(uint32_t *)&g_uiPeriodicFn = (uint32_t)CtDirPage_Refresh;   /* stored as the integer it was built with */
	SYSF_B2_SET(SYSF_B2_LIVE_SCREEN, 1);   /* CE_MODIFIED: locked */
	g_menuTimeout = 0;
}