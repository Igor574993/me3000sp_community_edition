/* Setting editor screens built from the shared editor macros (menu.h). */
#include "menu.h"
#include "me3k_enums.h"

#define u8  uint8_t

extern u8  g_antiRefluxEn, g_hardRefluxEn;
extern uint16_t g_antiRefluxPower, g_hardRefluxPower;
extern const char *g_optLimitBit[][2];
extern const char *g_txtAntiRefluxCtrl[], *g_txtHardAntiRefluxCtrl[];
extern const char *g_txtRefluxPower[], *g_txtHardRefluxPower[];
extern void AntiReflux_ApplyEnable(void), AntiReflux_ApplyHardEnable(void);
extern void AntiReflux_ApplyPower(void), AntiReflux_ApplyHardPower(void);

MENU_OPTION_SCREEN(Menu_AntiRefluxCtrl, AntiReflux_ApplyEnable, g_optLimitBit, g_antiRefluxEn ? 1 : 0, g_txtAntiRefluxCtrl)
MENU_EDIT_SCREEN(Menu_RefluxPower, AntiReflux_ApplyPower, "W", 0, 3100, g_antiRefluxPower, g_txtRefluxPower)
MENU_OPTION_SCREEN(Menu_HardAntiRefluxCtrl, AntiReflux_ApplyHardEnable, g_optLimitBit, g_hardRefluxEn ? 1 : 0, g_txtHardAntiRefluxCtrl)
MENU_EDIT_SCREEN(Menu_HardRefluxPower, AntiReflux_ApplyHardPower, "W", 0, 3100, g_hardRefluxPower, g_txtHardRefluxPower)

extern u8 g_meterCtrl, g_logicIf;
extern const char *g_txtMeterCtrl[], *g_txtLogicIf[];   /* 0x2007D278 0x2007D110 "Meter Control", "Logic interface" */
extern void MeterCtrl_Apply(void), LogicIf_Ok(void);   /* 0x2C630 */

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
	NumEdit_StepOption(g_numEdit.col, g_numEdit.row, 4, g_numEdit.options);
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
	NumEdit_StepOption(g_numEdit.col, g_numEdit.row, 4, g_numEdit.options);
}
extern u8 g_epsMode;
extern const char *g_txtEpsMode[];   /* 0x2007DB10 EPS mode title */
extern void EpsMode_Ok(void);

/* 0x2F530 - EPS mode on/off */
void Menu_EpsModeCtrl(void)
{
	u8 i;
	g_sysFlags.inMenu = 0;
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
	LCD_DrawText(0, 0, g_txtEpsMode[g_language], 0);
	NumEdit_StepOption(g_numEdit.col, g_numEdit.row, 4, g_numEdit.options);
}
extern int16_t g_ctCalib;
extern uint16_t g_ctpvScale;
extern const char *g_txtCtpvScale[];   /* 0x2007D1B0 "CTpv Scale Factor" */
extern void CtCalib_Ok(void), Ctpv_ApplyScale(void);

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
	NumEdit_Step(g_numEdit.col, g_numEdit.row, 4, g_numEdit.unit);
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
	LCD_DrawText(0, 0, g_txtCtpvScale[g_language], 0);
	NumEdit_Step(g_numEdit.col, g_numEdit.row, 4, g_numEdit.unit);
}
extern uint16_t g_epsChangeoverTime;
extern const char *g_txtEps[];   /* 0x2007DB38 "Set EPS Changeover Time" */
extern void EpsChangeover_Back(void), EpsChangeover_Apply(void), EpsChangeover_Up(void), EpsChangeover_Down(void);   /* 0x26FB0 0x26F98 0x3140C */

/* 0x3133C - Set EPS Changeover Time 1..600 s */
void Menu_EpsChangeoverTime(void)
{
	u8 i;
	u8 row = 3;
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
	LCD_DrawText(0, 0, g_txtEps[g_language], 0);
	NumEdit_Step(12, row + 1, 4, "s");
}
extern u8 g_forceChargeEn;
extern const char *g_txtForceCharge[];   /* 0x2007CD00 "Set ForceCharge Enable" */
extern void ForceChargeEn_Back(void), ForceCharge_ApplyEnable(void);   /* 0x31850 */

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
	LCD_DrawText(0, 0, g_txtForceCharge[g_language], 0);
	NumEdit_StepOption(g_numEdit.col, g_numEdit.row, 4, g_numEdit.options);
}
extern u8 g_ctDirection;
extern const char *g_unk_2007ca08[][2];   /* CT direction options */
extern const char *g_txtCtDirection[];      /* 0x2007D1D8 "CT Direction" */
extern uint32_t g_uiPeriodicFn, g_menuTimeout;   /* 0x2007C050 0x2007C0FC */
extern void CtDir_Back(void), CtDir_Apply(void), maybe_PowerPage_DrawStandby(void);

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
	g_numEdit.options = (const char *)g_unk_2007ca08[g_language > 1 ? 1 : g_language];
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
	NumEdit_StepOption(g_numEdit.col, g_numEdit.row, 4, g_numEdit.options);
	g_uiPeriodicFn = (uint32_t)maybe_PowerPage_DrawStandby;
	g_sysFlags.inMenu = 1;
	g_menuTimeout = 0;
}