/* Small menu handlers (Back from pages). */
#include <stdint.h>
#include "menu.h"
#include "me3k_enums.h"
#define u8 uint8_t

extern uint32_t g_uiPeriodicFn;   /* 0x2007C050 */
extern struct { u8 b[4]; struct { u8 f0 : 1; u8 clrEvents : 1; u8 eventPage : 1; u8 f3 : 1; u8 countryUnlock : 1; u8 f5 : 3; } b4; struct { u8 f0 : 3; u8 serviceHold : 1; u8 f4 : 4; } b5; struct { u8 sysInfoPwd : 1; u8 f1 : 7; } b6; } g_stateFlags;   /* 0x100014B0 */
extern void Menu_EventList(void), Menu_EpsModeCtrl(void);

/* 0x26230 - Back from an event page */
void EventPage_Back(void)
{
	g_uiPeriodicFn = 0;
	g_stateFlags.b4.eventPage = 0;
	NAV_POP_SEL();
	Menu_EventList();
}

/* 0x31298 */
void EpsMode_Back(void)
{
	NAV_POP();
	Menu_EpsModeCtrl();
}
/* 0x27A28: clone of EventPage_Back (tools/clonegen.py) */
void FaultRecord_Back(void)
{
	g_uiPeriodicFn = 0;
	g_stateFlags.b4.eventPage = 0;
	NAV_POP_SEL();
	Menu_EventList();
}

/* 0x31850: clone of EpsMode_Back (tools/clonegen.py) */
extern void Menu_EventList(void), maybe_Menu_BatteryParamListFull(void);
void ForceChargeEn_Back(void)
{
	NAV_POP();
	maybe_Menu_BatteryParamListFull();
}

extern void EventPage_Reopen(void);   /* 0x272AC */

/* 0x2F408 - open an event page */
void EventPage_Open(void)
{
	g_stateFlags.b4.eventPage = 1;
	g_sysFlags.inMenu = 0;
	g_sysFlags.inHome = 0;
	NAV_PUSH_SEL();
	g_menuSel = g_menuLast = 0;
	EventPage_Reopen();
	g_uiPeriodicFn = (uint32_t)EventPage_Reopen;
}

/* password gate that keeps the list position: Back -> Menu_Back, OK -> the screen */
#define PWD_GATE_KEEP(name, screen) \
void name(void) \
{ \
	NAV_PUSH_SEL(); \
	NAV_PUSH_SCR(g_curScreen); \
	Msg_InputPassword(); \
	g_pwdCancelScreen = Menu_Back; \
	g_pwdOkScreen = screen; \
	Menu_Password(); \
}

extern Fn_t g_pwdCancelScreen, g_pwdOkScreen;
extern void Msg_InputPassword(void), Menu_Password(void), Menu_LogicInterface(void);   /* 0x20B58 */

extern void Menu_CtpvScale(void);

/* 0x3146C, 0x32E1C */
PWD_GATE_KEEP(Settings_OkLogicIf, Menu_LogicInterface)
PWD_GATE_KEEP(Settings_OkCtpvScale, Menu_CtpvScale)
/* 0x2F9EC: clone of EventPage_Open (tools/clonegen.py) */
extern void EventPage_Refresh(void);   /* 0x272C0 */
void EventPage_Open2(void)
{
	g_stateFlags.b4.eventPage = 1;
	g_sysFlags.inMenu = 0;
	g_sysFlags.inHome = 0;
	NAV_PUSH_SEL();
	g_menuSel = g_menuLast = 0;
	EventPage_Refresh();
	g_uiPeriodicFn = (uint32_t)EventPage_Refresh;
}

extern const char *g_txtSuccess2[];   /* 0x2007DD68 "Success" */
extern void LCD_DrawTextAligned(u8 align, u8 col, u8 row, const char *s, u8 inv);

/* 0x260A0 - "Success" message */
void Msg_Success(void)
{
	u8 row = 3;
	LCD_Clear();
	LCD_DrawTextAligned(ALIGN_CENTER, 0, row, g_txtSuccess2[g_language], 0);
	g_stateFlags.b4.clrEvents = 1;
}

extern const char k_txtClearProd[];   /* 0x62224 "ClearProd" */
extern void ILink_Exchange(void), Energy_ClearAll(void), RunCounters_ClearAll(void), EnergyStats_ClearAll(void);   /* 0x1C658 0x3EDFC 0x1C3AC */
extern unsigned strlen(const char *s);
extern void EventCsv_Add(const char *s, u8 n), EventCount_Add(void), Msg_SetOk(void);

/* 0x260DC - clear production data ("ClearProd") */
void Menu_ClearProd(void)
{
	u8 n;
	g_sysFlags.b1_3 = 1;
	ILink_Exchange();
	Energy_ClearAll();
	RunCounters_ClearAll();
	EnergyStats_ClearAll();
	n = strlen(k_txtClearProd);
	EventCsv_Add(k_txtClearProd, n);
	EventCount_Add();
	Msg_SetOk();
}

extern int16_t g_ctCalib;
extern void CtCalib_Save(void);

/* 0x2612C - CT calibration editor OK */
void CtCalib_Ok(void)
{
	g_ctCalib = (int16_t)g_numEdit.value;
	CtCalib_Save();
	g_menuSel = 0;
	g_menu[0].ok = g_menu[0].back = Menu_Back;
	g_menu[0].up = g_menu[0].down = Menu_Nop;
	Msg_SetOk();
}
extern u8 g_eventListView;   /* 0x100003FD */
extern void EventList_Draw(void);

/* 0x27A08 - toggle g_eventListView and redraw */
void EventList_ToggleView(void)
{
	if (g_eventListView == 0)
		g_eventListView = 1;
	else
		g_eventListView = 0;
	EventList_Draw();
}

extern Fn_t g_pwdCancelScreen, g_pwdOkScreen;
extern void Menu_Password(void);

/* 0x285E8 - password screen Back: leave on the first digit, else re-enter */
#ifndef __CC_ARM
extern int CE_Pwd_BackLeaves(void);
#endif
void Password_Back(void)
{
#ifndef __CC_ARM
	/* Community Edition: with the remembered password on the screen, Back leaves */
	if (CE_Pwd_BackLeaves())
	{
		g_pwdCancelScreen();
		return;
	}
#endif
	if (g_menuSel == 0)
		g_pwdCancelScreen();
	else
		Menu_Password();
}

extern void TouEdit_DrawRows(void);

/* 0x29604 */
void TimingEdit_Back(void)
{
	g_menuSel--;
	TouEdit_DrawRows();
}

extern void WorkModePassive_Back(void), WorkMode_Set(u8 m);   /* 0x299CC */

/* 0x299D4 - work mode 3 selected */
void WorkMode_SelectPassive(void)
{
	g_menuSel = 0;
	g_menu[0].back = WorkModePassive_Back;
	g_menu[0].ok = Menu_Nop;
	g_menu[0].up = Menu_Nop;
	g_menu[0].down = Menu_Nop;
	LCD_Clear();
	WorkMode_Set(WORKMODE_PASSIVE);
	Msg_SetOk();
}

extern void Msg_InputPassword(void), Menu_SystemInfoPages(void), SystemInfo_Draw(void);   /* 0x26CB0 0x20B58 */

/* 0x26D30 - password, then SystemInfo_Draw */
void Menu_PasswordThen26b60(void)
{
	g_stateFlags.b6.sysInfoPwd = 1;
	g_sysFlags.inMenu = 0;
	Msg_InputPassword();
	g_pwdCancelScreen = Menu_SystemInfoPages;
	g_pwdOkScreen = SystemInfo_Draw;
	Menu_Password();
}
extern uint16_t g_countryUnlockMin;   /* 0x2007C0D8 */
extern void CountryUnlock_Save(void), CountryUnlock_Back(void);   /* 0x4DDCC 0x31634 */

/* 0x26FC8 */
void Menu_CountryUnlock(void)
{
	g_menuSel = g_menuLast = 0;
	g_stateFlags.b4.countryUnlock = 1;
	g_countryUnlockMin = 1440;
	CountryUnlock_Save();
	Msg_SetOk();
	g_menu[0].back = CountryUnlock_Back;
	g_menu[0].ok = Menu_Nop;
	g_menu[0].up = Menu_Nop;
	g_menu[0].down = Menu_Nop;
}
extern void Energy_DrawPage(u8 page);

/* 0x27020 - Up/Down between energy statistic pages */
void EnergyStat_UpDown(void)
{
	switch (g_key)
	{
	case KEY_UP:
		if (g_menuSel > 0)
			g_menuSel--;
		break;
	case KEY_DOWN:
		if (g_menuSel < g_menuLast)
			g_menuSel++;
		break;
	default:
		break;
	}
	LCD_Clear();
	Energy_DrawPage(g_menuSel);
}

extern void Home_Draw(void);

/* 0x2898C - Up/Down with wrap-around, then redraw Home_Draw */
void Menu_UpDownWrap(void)
{
	switch (g_key)
	{
	case KEY_UP:
		if (g_menuSel > 0)
			g_menuSel--;
		else
			g_menuSel = g_menuLast;
		break;
	case KEY_DOWN:
		if (g_menuSel < g_menuLast)
			g_menuSel++;
		else
			g_menuSel = 0;
		break;
	default:
		break;
	}
	LCD_Clear();
	Home_Draw();
}
extern struct { u8 b0; u8 count; } maybe_g_activeEvents;   /* 0x2007C358 */
extern void ActiveEvents_Collect(void), EventList_DrawActive(void);   /* 0x20824 0x1D688 */

/* 0x2627C - event list pages: 8 events per page */
void EventList_Pages(void)
{
	u8 i;
	ActiveEvents_Collect();
	g_menuLast = (maybe_g_activeEvents.count - 1) / 8;
	for (i = 0; i < g_menuLast + 1; i++)
	{
		g_menu[i].back = EventPage_Back;
		g_menu[i].ok = Menu_Nop;
		g_menu[i].down = g_menu[i].up = EventList_Pages;
	}
	switch (g_key)
	{
	case KEY_UP:
		if (g_menuSel > 0)
			g_menuSel--;
		break;
	case KEY_DOWN:
		if (g_menuSel < g_menuLast)
			g_menuSel++;
		break;
	default:
		break;
	}
	EventList_DrawActive();
}
extern u8 g_eventRecCount;   /* 0x100003FC */
extern void Records_CountValid(void), FaultRecord_Back(void);   /* 0x27A28 */

/* 0x27A74 - fault record pages: 8 per page; OK toggles the view (EventList_ToggleView) */
void FaultRecord_Pages(void)
{
	u8 i;
	Records_CountValid();
	g_menuLast = (g_eventRecCount - 1) / 8;
	for (i = 0; i < g_menuLast + 1; i++)
	{
		g_menu[i].back = FaultRecord_Back;
		g_menu[i].ok = EventList_ToggleView;
		g_menu[i].down = g_menu[i].up = FaultRecord_Pages;
	}
	switch (g_key)
	{
	case KEY_UP:
		if (g_menuSel > 0)
			g_menuSel--;
		break;
	case KEY_DOWN:
		if (g_menuSel < g_menuLast)
			g_menuSel++;
		break;
	default:
		break;
	}
	EventList_Draw();
}
extern uint32_t g_menuTimeout;   /* 0x2007C0FC */
extern u8 g_accessLevel;
extern int NumEdit_Step(u8 col, u8 row, u8 mode, const char *unit);
extern void Screen_Home(void);

/* 0x2A568 - Back from CT Direction */
void CtDir_Back(void)
{
	g_menuTimeout = 6000;
	g_uiPeriodicFn = 0;
	g_sysFlags.inMenu = 0;
	Menu_Back();
}

/* 0x2B904 - Up/Down on the country number (Set Country) */
void CountryNum_UpDown(void)
{
	u8 row = 3;
	switch (g_key)
	{
	case KEY_UP:
		NumEdit_Step(12, row + 1, 0, "");
		break;
	case KEY_DOWN:
		NumEdit_Step(12, row + 1, 1, "");
		break;
	default:
		break;
	}
}

/* 0x2E954 */
void Wizard_Finish(void)
{
	g_sysFlags.f2_3 = 0;
	Screen_Home();
}

extern void maybe_Menu_BatteryParamListFull(void), Menu_BatteryParamList(void);

/* 0x2F1FC - settings list by access level */
void Menu_SettingsList(void)
{
	g_menuSel = 0;
	if (g_accessLevel == ACCESS_LEVEL2)
		maybe_Menu_BatteryParamListFull();
	else
		Menu_BatteryParamList();
}

extern void Menu_Update(void);

/* 0x2FB50 - password, then the Update menu */
void Menu_PasswordUpdate(void)
{
	g_menuSel = g_menuLast = 0;
	Msg_InputPassword();
	g_pwdCancelScreen = Menu_Back;
	g_pwdOkScreen = Menu_Update;
	Menu_Password();
}
/* 0x2D3E8 - open the event list pages */
void EventList_Open(void)
{
	u8 i;
	ActiveEvents_Collect();
	g_menuLast = (maybe_g_activeEvents.count - 1) / 8;
	for (i = 0; i < g_menuLast + 1; i++)
	{
		g_menu[i].back = EventPage_Back;
		g_menu[i].ok = Menu_Nop;
		g_menu[i].down = g_menu[i].up = EventList_Pages;
	}
	EventList_DrawActive();
}

extern void Language_Back(void), Language_Save(void);   /* 0x33A0C */

/* 0x2D180 - language selected (unknown index -> English) */
void Language_Ok(void)
{
	if (g_menuSel < 10)
		g_language = g_menuSel;
	else
		g_language = 1;
	g_menuSel = 0;
	g_menu[g_menuSel].ok = g_menu[g_menuSel].back = Language_Back;
	g_menu[g_menuSel].down = g_menu[g_menuSel].up = Menu_Nop;
	Language_Save();
	Msg_SetOk();
}
extern u8 g_logicIf;
extern void LogicIf_Save(void), LogicIf_Back(void), Menu_StartParams(void);   /* 0x314EC */

/* 0x311C0 - Logic Interface OK: 0x55 = enabled, 0xAA = disabled */
void LogicIf_Ok(void)
{
	if (g_numEdit.value)
		g_logicIf = SETTING_ON;
	else
		g_logicIf = SETTING_OFF;
	LogicIf_Save();
	Msg_SetOk();
	g_menu[0].back = LogicIf_Back;
	g_menu[0].ok = Menu_Nop;
	g_menu[0].up = Menu_Nop;
	g_menu[0].down = Menu_Nop;
}

/* 0x33020 */
void StartParams_Open(void)
{
	g_sysFlags.inMenu = 0;
	g_menuSel = 0;
	Menu_StartParams();
}
extern void ClearEvents_Back(void), Msg_Success(void);   /* 0x31104 */

/* 0x310A8 */
void Menu_ClearEvents(void)
{
	NAV_PUSH_SEL();
	g_menuSel = g_menuLast = 0;
	g_menu[0].back = ClearEvents_Back;
	g_menu[0].ok = Msg_Success;
	g_menu[0].down = g_menu[0].up = Menu_Nop;
}

extern void Menu_Settings(void), Menu_PccLockFlagClear(void);

/* 0x317E0 - Back from Work Mode */
void WorkMode_Back(void)
{
	NAV_POP_SEL();
	g_sysFlags.inWorkMode = 0;
	Menu_Settings();
}

/* 0x3280C - password, then PCC lock flag clear */
void Menu_PasswordPccUnlock(void)
{
	g_menuSel = g_menuLast = 0;
	g_stateFlags.b5.serviceHold = 1;
	Msg_InputPassword();
	g_pwdCancelScreen = Menu_Back;
	g_pwdOkScreen = Menu_PccLockFlagClear;
	Menu_Password();
}

/* 0x30D54 - Back in the settings list: jump to the last line first, then leave */
void SettingsList_Back(void)
{
	if (g_menuSel != g_menuLast)
	{
		g_menuSel = g_menuLast;
		if (g_accessLevel == ACCESS_USER)
			Menu_BatteryParamList();
		else
			maybe_Menu_BatteryParamListFull();
		return;
	}
	NAV_POP_SEL();
	Menu_Settings();
}
extern const char *g_txtInputPassword[];   /* 0x2007DCF0 */
extern void Menu_CtDirection(void);

/* 0x31008 - message, then password for CT Direction */
void Menu_PasswordCtDir(void)
{
	NAV_PUSH_SEL();
	NAV_PUSH_SCR(g_curScreen);
	LCD_Clear();
	LCD_DrawTextAligned(ALIGN_CENTER, 0, 3, g_txtInputPassword[g_language], 0);
	g_pwdCancelScreen = Menu_Back;
	g_pwdOkScreen = Menu_CtDirection;
	Menu_Password();
}

extern u8 g_storageMode, g_epsMode;
extern const char *g_txtSetDisable[];   /* 0x2007DDB8 "Set Disable!" */
extern void EpsMode_Save(void), EpsMode_Back(void);   /* 0x31298 */
extern u8 LCD_DrawText(u8 col, u8 row, const char *s, u8 inv);

/* 0x31218 - EPS Mode Control OK (not in storage mode 3) */
void EpsMode_Ok(void)
{
	g_menuSel = g_menuLast = 0;
	if (g_storageMode == WORKMODE_PASSIVE)
	{
		LCD_Clear();
		LCD_DrawText(0, 3, g_txtSetDisable[g_language], 0);
	}
	else
	{
		g_epsMode = g_numEdit.value ? SETTING_ON : SETTING_OFF;
		EpsMode_Save();
		Msg_SetOk();
	}
	g_menu[0].back = EpsMode_Back;
	g_menu[0].ok = Menu_Nop;
	g_menu[0].up = Menu_Nop;
	g_menu[0].down = Menu_Nop;
}
extern void maybe_SystemInfo_Page(u8 key), Menu_Main(void);

/* 0x342B0 - Up/Down forwarded to maybe_SystemInfo_Page (2 = up, 1 = down) */
void Menu_UpDownForward(void)
{
	switch (g_key)
	{
	case KEY_UP:
		maybe_SystemInfo_Page(2);
		break;
	case KEY_DOWN:
		maybe_SystemInfo_Page(1);
		break;
	default:
		break;
	}
}

/* 0x34260 - Back to the main menu */
void Menu_BackToMain(void)
{
	g_sysFlags.inMenu = 0;
	g_uiPeriodicFn = 0;
	NAV_POP_SEL();
	LCD_Clear();
	Menu_Main();
}
extern struct { uint32_t f0; uint32_t f4; } g_runTime69;   /* 0x2007C0C8 */
extern const char *g_txtSetCountry[];   /* 0x2007D020 "Set Country" */
extern void Menu_BackToSettings2(void), Menu_SetCountry(void);   /* 0x338B8 */

/* 0x33718 - Set Country (only in the first 24 h of operation, or when unlocked) */
void Menu_SetCountryLocked(void)
{
	u8 row = 3;
	NAV_PUSH_SEL();
	g_menuLast = 0;
	LCD_Clear();
	if (g_runTime69.f4 < 24 || g_stateFlags.b4.countryUnlock)
	{
		LCD_DrawText(0, 0, g_txtSetCountry[g_language], 0);
		g_menu[0].back = Menu_BackToSettings2;
		g_menu[0].ok = Menu_SetCountry;
		g_menu[0].up = Menu_Nop;
		g_menu[0].down = Menu_Nop;
		g_menu[0].ok();
	}
	else
	{
		LCD_DrawText(0, row, g_txtSetDisable[g_language], 0);
		g_menu[0].back = Menu_BackToSettings2;
		g_menu[0].ok = Menu_Nop;
		g_menu[0].up = Menu_Nop;
		g_menu[0].down = Menu_Nop;
	}
}
/* 0x2D460 - list screen of g_eventRecCount entries, 8 per page (Records_CountValid fills it,
 * EventList_Draw draws it) */
extern u8 g_eventRecCount;   /* 0x100003FC */
extern void Records_CountValid(void), EventList_Draw(void);
extern void EventList_ToggleView(void), FaultRecord_Back(void), FaultRecord_Pages(void);   /* 0x27A28 */

void EventList_Open2(void)
{
	u8 i;
	Records_CountValid();
	g_menuLast = (g_eventRecCount - 1) / 8;
	for (i = 0; i < g_menuLast + 1; i++)
	{
		g_menu[i].back = FaultRecord_Back;
		g_menu[i].ok = EventList_ToggleView;
		g_menu[i].down = g_menu[i].up = FaultRecord_Pages;
	}
	EventList_Draw();
}
