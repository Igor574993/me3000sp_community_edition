/* Small menu handlers (Back from pages). */
#include <stdint.h>
#include <string.h>
#include "menu.h"
#include "me3k_enums.h"
#include "me3k/ce.h"
#include "me3k/dsplink.h"
#include "me3k/energy.h"
#include "me3k/events.h"
#include "me3k/lcd.h"
#include "me3k/settings.h"
#include "me3k/ui.h"
#include "me3k/state_flags.h"
#include "me3k/clock.h"

/* 0x26230 - Back from an event page */
void EventPage_Back(void)
{
	g_uiPeriodicFn = 0;
	SF_SET(b4, eventPage, 0);   /* CE_MODIFIED: SF_SET */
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
	SF_SET(b4, eventPage, 0);   /* CE_MODIFIED: SF_SET */
	NAV_POP_SEL();
	Menu_EventList();
}

/* 0x31850: clone of EpsMode_Back (tools/clonegen.py) */
void ForceChargeEn_Back(void)
{
	NAV_POP();
	Menu_BatteryParamListFull();
}

/* 0x2F408 - open an event page */
void EventPage_Open(void)
{
	SF_SET(b4, eventPage, 1);   /* CE_MODIFIED: SF_SET */
	SYSF_B2_SET(SYSF_B2_LIVE_SCREEN, 0);   /* CE_MODIFIED: locked */
	SYSF_B0_SET(SYSF_B0_IN_HOME, 0);   /* CE_MODIFIED: locked */
	NAV_PUSH_SEL();
	g_menuSel = g_menuLast = 0;
	EventPage_Reopen();
	*(uint32_t *)&g_uiPeriodicFn = (uint32_t)EventPage_Reopen;   /* stored as the integer it was built with */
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

/* 0x3146C, 0x32E1C */
PWD_GATE_KEEP(Settings_OkLogicIf, Menu_LogicInterface)
PWD_GATE_KEEP(Settings_OkCtpvScale, Menu_CtpvScale)
/* 0x2F9EC: clone of EventPage_Open (tools/clonegen.py) */
void EventPage_Open2(void)
{
	SF_SET(b4, eventPage, 1);   /* CE_MODIFIED: SF_SET */
	SYSF_B2_SET(SYSF_B2_LIVE_SCREEN, 0);   /* CE_MODIFIED: locked */
	SYSF_B0_SET(SYSF_B0_IN_HOME, 0);   /* CE_MODIFIED: locked */
	NAV_PUSH_SEL();
	g_menuSel = g_menuLast = 0;
	EventPage_Refresh();
	*(uint32_t *)&g_uiPeriodicFn = (uint32_t)EventPage_Refresh;   /* stored as the integer it was built with */
}

/* 0x260A0 - "Success" message */
void Msg_Success(void)
{
	uint8_t row = 3;
	LCD_Clear();
	LCD_DrawTextAligned(ALIGN_CENTER, 0, row, g_txtSuccess2[g_language], 0);
	SF_SET(b4, clrEvents, 1);   /* CE_MODIFIED: SF_SET */
	/* CE_MODIFIED: a second OK closes the message like Back (Sofar: it cleared again and drew "Success" again) */
	g_menu[0].ok = ClearEvents_Back;
}

/* 0x260DC - clear production data ("ClearProd") */
void Menu_ClearProd(void)
{
	uint8_t n;
	SYSF_B1_SET(SYSF_B1_DSP_NEW_DAY, 1);   /* CE_MODIFIED: locked */
	ILink_Exchange();
	Energy_ClearAll();
	RunCounters_ClearAll();
	LastDateStamp_SetNow();   /* CE_MODIFIED: RunCounters_ClearAll leaves the default (2014): the next start took it for a new year and moved the yearly history */
	EnergyStats_ClearAll();
	n = strlen(k_txtClearProd);
	EventCsv_Add(k_txtClearProd, n);
	ClrProdLog_Add();
	Msg_SetOk();
	/* CE_MODIFIED: OK closes the message like Back (Sofar: OK kept the password screen's Menu_Nop) */
	g_menu[0].ok = g_menu[0].back;
}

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

/* 0x27A08 - toggle g_eventListView and redraw */
void EventList_ToggleView(void)
{
	if (g_eventListView == 0)
		g_eventListView = 1;
	else
		g_eventListView = 0;
	EventList_Draw();
}

/* 0x285E8 - password screen Back: leave on the first digit, else re-enter */
void Password_Back(void)
{
	/* CE_MODIFIED: with the remembered password on the screen, Back leaves; whoever leaves takes "factory
	 * passwords only" with it (sysInfoPwd; also cleared by Menu_PasswordCheck and by the menu time-out) */
	if (CE_Pwd_BackLeaves() || g_menuSel == 0)
	{
		SF_SET(b6, sysInfoPwd, 0);
		g_pwdCancelScreen();
	}
	else
		Menu_Password();
}

/* 0x29604 */
void TimingEdit_Back(void)
{
	g_menuSel--;
	TouEdit_DrawRows();
}

/* 0x299D4 - work mode 3 selected */
void WorkMode_SelectPassive(void)
{
	g_menuSel = 0;
	/* CE_MODIFIED: OK closes the message like Back (Sofar: OK did nothing) */
	g_menu[0].back = WorkModePassive_Back;
	g_menu[0].ok = WorkModePassive_Back;
	g_menu[0].up = Menu_Nop;
	g_menu[0].down = Menu_Nop;
	LCD_Clear();
	WorkMode_Set(WORKMODE_PASSIVE);
	Msg_SetOk();
}

/* 0x26D30 - password, then SystemInfo_Draw */
void Menu_PasswordThen26b60(void)
{
	SF_SET(b6, sysInfoPwd, 1);   /* CE_MODIFIED: SF_SET */
	SYSF_B2_SET(SYSF_B2_LIVE_SCREEN, 0);   /* CE_MODIFIED: locked */
	Msg_InputPassword();
	g_pwdCancelScreen = Menu_SystemInfoPages;
	g_pwdOkScreen = SystemInfo_Draw;
	Menu_Password();
}

/* 0x26FC8 */
void Menu_CountryUnlock(void)
{
	g_menuSel = g_menuLast = 0;
	SF_SET(b4, countryUnlock, 1);   /* CE_MODIFIED: SF_SET */
	g_countryUnlockMin = 1440;
	CountryUnlock_Save();
	Msg_SetOk();
	/* CE_MODIFIED: OK closes the message like Back (Sofar: OK did nothing) */
	g_menu[0].back = CountryUnlock_Back;
	g_menu[0].ok = CountryUnlock_Back;
	g_menu[0].up = Menu_Nop;
	g_menu[0].down = Menu_Nop;
}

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

/* 0x2627C - event list pages: 8 events per page */
void EventList_Pages(void)
{
	uint8_t i;
	ActiveEvents_Collect();
	g_menuLast = (g_activeEvents.count - 1) / EVENTS_PER_PAGE;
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

/* 0x27A74 - fault record pages: 8 per page; OK toggles the view (EventList_ToggleView) */
void FaultRecord_Pages(void)
{
	uint8_t i;
	Records_CountValid();
	g_menuLast = (g_eventRecCount - 1) / EVENTS_PER_PAGE;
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

/* 0x2A568 - Back from CT Direction */
void CtDir_Back(void)
{
	g_menuTimeout = MENU_TICKS;
	g_uiPeriodicFn = 0;
	SYSF_B2_SET(SYSF_B2_LIVE_SCREEN, 0);   /* CE_MODIFIED: locked */
	Menu_Back();
}

/* 0x2B904 - Up/Down on the country number (Set Country) */
void CountryNum_UpDown(void)
{
	uint8_t row = 3;
	switch (g_key)
	{
	case KEY_UP:
		NumEdit_Step(12, row + 1, NUMEDIT_UP, "");
		break;
	case KEY_DOWN:
		NumEdit_Step(12, row + 1, NUMEDIT_DOWN, "");
		break;
	default:
		break;
	}
}

/* 0x2E954 */
void Wizard_Finish(void)
{
	SYSF_B2_SET(SYSF_B2_IN_WIZARD, 0);   /* CE_MODIFIED: locked */
	Screen_Home();
}

/* 0x2F1FC - settings list by access level */
void Menu_SettingsList(void)
{
	g_menuSel = 0;
	if (g_accessLevel == ACCESS_LEVEL2)
		Menu_BatteryParamListFull();
	else
		Menu_BatteryParamList();
}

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
	uint8_t i;
	ActiveEvents_Collect();
	g_menuLast = (g_activeEvents.count - 1) / EVENTS_PER_PAGE;
	for (i = 0; i < g_menuLast + 1; i++)
	{
		g_menu[i].back = EventPage_Back;
		g_menu[i].ok = Menu_Nop;
		g_menu[i].down = g_menu[i].up = EventList_Pages;
	}
	EventList_DrawActive();
}

/* 0x2D180 - language selected (unknown index -> English) */
void Language_Ok(void)
{
	if (g_menuSel < LANG_COUNT)
		g_language = g_menuSel;
	else
		g_language = LANG_ENGLISH;
	g_menuSel = 0;
	g_menu[g_menuSel].ok = g_menu[g_menuSel].back = Language_Back;
	g_menu[g_menuSel].down = g_menu[g_menuSel].up = Menu_Nop;
	Language_Save();
	Msg_SetOk();
}

/* 0x311C0 - Logic Interface OK: 0x55 = enabled, 0xAA = disabled */
void LogicIf_Ok(void)
{
	if (g_numEdit.value)
		g_logicIf = SETTING_ON;
	else
		g_logicIf = SETTING_OFF;
	LogicIf_Save();
	Msg_SetOk();
	/* CE_MODIFIED: OK closes the message like Back (Sofar: OK did nothing) */
	g_menu[0].back = LogicIf_Back;
	g_menu[0].ok = LogicIf_Back;
	g_menu[0].up = Menu_Nop;
	g_menu[0].down = Menu_Nop;
}

/* 0x33020 */
void StartParams_Open(void)
{
	SYSF_B2_SET(SYSF_B2_LIVE_SCREEN, 0);   /* CE_MODIFIED: locked */
	g_menuSel = 0;
	Menu_StartParams();
}

/* 0x310A8 */
void Menu_ClearEvents(void)
{
	NAV_PUSH_SEL();
	g_menuSel = g_menuLast = 0;
	g_menu[0].back = ClearEvents_Back;
	g_menu[0].ok = Msg_Success;
	/* CE_MODIFIED: say what OK does (Sofar drew nothing: the list stayed on the screen with Up and
	 * Down dead, as if frozen, and the next OK cleared the events unannounced) */
	LCD_Clear();
	LCD_DrawTextAligned(ALIGN_CENTER, 0, 2, "Clear all events?", 0);
	LCD_DrawTextAligned(ALIGN_CENTER, 0, 5, "OK: clear", 0);
	LCD_DrawTextAligned(ALIGN_CENTER, 0, 6, "Back: cancel", 0);
	g_menu[0].down = g_menu[0].up = Menu_Nop;
}

/* 0x317E0 - Back from Work Mode */
void WorkMode_Back(void)
{
	NAV_POP_SEL();
	SYSF_B3_SET(SYSF_B3_IN_WORK_MODE, 0);   /* CE_MODIFIED: locked */
	Menu_Settings();
}

/* 0x3280C - password, then PCC lock flag clear */
void Menu_PasswordPccUnlock(void)
{
	g_menuSel = g_menuLast = 0;
	/* CE_MODIFIED: "factory passwords only" by sysInfoPwd. The original set serviceHold for it, which also stops
	 * the DSP exchange (no limits, no protections), and nothing but the main menu cleared it again. */
	SF_SET(b6, sysInfoPwd, 1);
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
			Menu_BatteryParamListFull();
		return;
	}
	NAV_POP_SEL();
	Menu_Settings();
}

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

/* 0x31218 - EPS Mode Control OK (not in storage mode 3) */
void EpsMode_Ok(void)
{
	g_menuSel = g_menuLast = 0;
	if (g_storageMode == WORKMODE_PASSIVE)
	{
		LCD_Clear();
		LCD_DrawText(0, 3, g_txtSetDisable[0][g_language], 0);
	}
	else
	{
		g_epsMode = g_numEdit.value ? SETTING_ON : SETTING_OFF;
		EpsMode_Save();
		Msg_SetOk();
	}
	/* CE_MODIFIED: OK closes the message like Back (Sofar: OK did nothing) */
	g_menu[0].back = EpsMode_Back;
	g_menu[0].ok = EpsMode_Back;
	g_menu[0].up = Menu_Nop;
	g_menu[0].down = Menu_Nop;
}

/* 0x342B0 - Up/Down forwarded to SystemInfo_Page (2 = up, 1 = down) */
void Menu_UpDownForward(void)
{
	switch (g_key)
	{
	case KEY_UP:
		SystemInfo_Page(SYSINFO_PREV);
		break;
	case KEY_DOWN:
		SystemInfo_Page(SYSINFO_NEXT);
		break;
	default:
		break;
	}
}

/* 0x34260 - Back to the main menu */
void Menu_BackToMain(void)
{
	SYSF_B2_SET(SYSF_B2_LIVE_SCREEN, 0);   /* CE_MODIFIED: locked */
	g_uiPeriodicFn = 0;
	NAV_POP_SEL();
	LCD_Clear();
	Menu_Main();
}

/* 0x33718 - Set Country (only in the first 24 h of operation, or when unlocked) */
void Menu_SetCountryLocked(void)
{
	uint8_t row = 3;
	NAV_PUSH_SEL();
	g_menuLast = 0;
	LCD_Clear();
	if (g_chargeTime.hours < 24 || g_stateFlags.b4.countryUnlock)
	{
		LCD_DrawText(0, 0, g_txtSetCountry[0][g_language], 0);
		g_menu[0].back = Menu_BackToSettings2;
		g_menu[0].ok = Menu_SetCountry;
		g_menu[0].up = Menu_Nop;
		g_menu[0].down = Menu_Nop;
		g_menu[0].ok();
	}
	else
	{
		LCD_DrawText(0, row, g_txtSetDisable[0][g_language], 0);
		g_menu[0].back = Menu_BackToSettings2;
		g_menu[0].ok = Menu_Nop;
		g_menu[0].up = Menu_Nop;
		g_menu[0].down = Menu_Nop;
	}
}
/* 0x2D460 - list screen of g_eventRecCount entries, 8 per page (Records_CountValid fills it,
 * EventList_Draw draws it) */

void EventList_Open2(void)
{
	uint8_t i;
	Records_CountValid();
	g_menuLast = (g_eventRecCount - 1) / EVENTS_PER_PAGE;
	for (i = 0; i < g_menuLast + 1; i++)
	{
		g_menu[i].back = FaultRecord_Back;
		g_menu[i].ok = EventList_ToggleView;
		g_menu[i].down = g_menu[i].up = FaultRecord_Pages;
	}
	EventList_Draw();
}
