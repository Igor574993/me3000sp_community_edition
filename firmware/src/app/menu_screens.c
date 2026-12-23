/* Menu screens (installers): fill g_menu for the screen's lines and draw it. docs\menu.md. */
#include "menu.h"
#include "me3k_enums.h"
#include "me3k/autotest.h"
#include "me3k/battery.h"
#include "me3k/ce.h"
#include "me3k/dsplink.h"
#include "me3k/energy.h"
#include "me3k/events.h"
#include "me3k/lcd.h"
#include "me3k/settings.h"
#include "me3k/system.h"
#include "me3k/ui.h"
#include "me3k/util.h"
#include "me3k/state_flags.h"
#include "me3k/os.h"

/* Set Communication */
void Menu_Communication(void)
{
	uint8_t i;

	g_menuLast = 4;
	for (i = 0; i <= g_menuLast; i++) {
		g_menu[i].text = g_txtComm[i][g_language];
		g_menu[i].back = Communication_Back;
		g_menu[i].up = CommMenu_UpDown;
		g_menu[i].down = CommMenu_UpDown;
	}
	g_menu[0].ok = Menu_CommAddr;
	g_menu[1].ok = Menu_CommBaud;
	g_menu[2].ok = Menu_CommDataBits;
	g_menu[3].ok = Menu_CommParity;
	g_menu[4].ok = Menu_CommStopBits;
	LCD_Clear();
	CommMenu_UpDown();
}

/* System Information: 3 pages drawn by SystemInfo_Page */
void Menu_SystemInfo(void)
{
	g_menuLast = 2;
	g_menuSel = 0;
	LCD_Clear();
	g_menu[0].back = Menu_BackToMain;
	g_menu[0].ok = Menu_Nop;
	g_menu[0].down = g_menu[0].up = Menu_UpDownForward;
	g_menu[1].back = Menu_BackToMain;
	g_menu[1].ok = Menu_Nop;
	g_menu[1].down = g_menu[1].up = Menu_UpDownForward;
	g_menu[2].back = Menu_BackToMain;
	g_menu[2].ok = Menu_Nop;
	g_menu[2].up = Menu_UpDownForward;
	g_menu[2].down = Menu_Nop;
	BatParams_FromDsp(0);
	SystemInfo_Page(SYSINFO_FIRST);
	g_uiPeriodicFn = SystemInfo_Refresh;
	SYSF_B2_SET(SYSF_B2_LIVE_SCREEN, 1);   /* CE_MODIFIED: locked */
}

/* password prompt: 4 digits at text columns 11..14, row 4 */
void Menu_Password(void)
{
	uint8_t row = 4;
	uint8_t i, j;

	g_menuLast = 3;
	g_menuSel = 0;
	for (i = 0; i <= g_menuLast; i++) {
		g_menu[i].back = Password_Back;
		g_menu[i].ok = Menu_PasswordCheck;
		g_menu[i].up = Password_DigitUp;
		g_menu[i].down = Password_DigitDown;
	}
	for (j = 0; j < 4; j++)
		g_pwdShown[j] = GLYPH_STAR;
	for (i = 0; i < 4; i++)
		g_pwdDigits[i] = DIGIT_BLANK;
	CE_Pwd_Prefill();   /* CE_MODIFIED: show the remembered password (gcc/port/ce_menu.c) */
	for (j = 0; j < 4; j++) {
		if (j == g_menuSel)
			LCD_PutGlyphInv(j + 11, row, g_pwdShown[j]);
		else
			LCD_PutGlyph(j + 11, row, g_pwdShown[j]);
	}
}

/* password digit Down: blank (10) -> 0, else count down 9..0 with wrap; redraw */
void Password_DigitDown(void)
{
	uint8_t row = 4;
	uint8_t j;

	CE_Pwd_EditKey();   /* CE_MODIFIED: a remembered password on the screen is dropped first */
	if (g_pwdDigits[g_menuSel] == DIGIT_BLANK)
		g_pwdDigits[g_menuSel] = 0;
	else if (g_pwdDigits[g_menuSel] > 0)
		g_pwdDigits[g_menuSel]--;
	else
		g_pwdDigits[g_menuSel] = 9;
	g_pwdShown[g_menuSel] = g_pwdDigits[g_menuSel];
	for (j = 0; j < 4; j++) {
		if (j == g_menuSel)
			LCD_PutGlyphInv(j + 11, row, g_pwdShown[j]);
		else
			LCD_PutGlyph(j + 11, row, g_pwdShown[j]);
	}
}

/* password digit Up: blank (10) -> 0, else count up 0..9 with wrap; redraw */
void Password_DigitUp(void)
{
	uint8_t row = 4;
	uint8_t j;

	CE_Pwd_EditKey();   /* CE_MODIFIED: a remembered password on the screen is dropped first */
	if (g_pwdDigits[g_menuSel] == DIGIT_BLANK)
		g_pwdDigits[g_menuSel] = 0;
	else if (g_pwdDigits[g_menuSel] < 9)
		g_pwdDigits[g_menuSel]++;
	else
		g_pwdDigits[g_menuSel] = 0;
	g_pwdShown[g_menuSel] = g_pwdDigits[g_menuSel];
	for (j = 0; j < 4; j++) {
		if (j == g_menuSel)
			LCD_PutGlyphInv(j + 11, row, g_pwdShown[j]);
		else
			LCD_PutGlyph(j + 11, row, g_pwdShown[j]);
	}
}
/* Energy Statistic: 5 pages (Today .. Lifetime), Down = next page */
void Menu_EnergyStat(void)
{
	uint8_t i;

	g_menuLast = 4;
	SYSF_B2_SET(SYSF_B2_LIVE_SCREEN, 0);   /* CE_MODIFIED: locked */
	g_menu[0].back = Menu_EnergyStat_Back;
	g_menu[0].up = g_menu[0].ok = Menu_Nop;
	g_menu[0].down = EnergyStat_UpDown;
	for (i = 1; i < 4; i++) {
		g_menu[i].back = Menu_EnergyStat_Back;
		g_menu[i].ok = Menu_Nop;
		g_menu[i].up = EnergyStat_UpDown;
		g_menu[i].down = EnergyStat_UpDown;
	}
	g_menu[4].back = Menu_EnergyStat_Back;
	g_menu[4].ok = Menu_Nop;
	g_menu[4].up = EnergyStat_UpDown;
	g_menu[4].down = Menu_Nop;
	LCD_Clear();
	Energy_DrawPage(g_menuSel);
	SYSF_B2_SET(SYSF_B2_ENERGY_PAGE, 1);   /* CE_MODIFIED: locked */
}

/* uC/OS-II critical section through the SVC handler: 2 = enter, 3 = exit */

/* home screen (energy-flow picture); Back -> Menu_Main via Home_Back */
void Screen_Home(void)
{
	if (!(g_stateFlags.b2.byte & 1))
		return;
	SYSF_B2_SET(SYSF_B2_LIVE_SCREEN, 1);   /* CE_MODIFIED: locked */
	SYSF_B0_SET(SYSF_B0_IN_HOME, 1);   /* CE_MODIFIED: locked */
	OS_ENTER_CRITICAL();
	g_uiPeriodicFn = 0;
	OS_EXIT_CRITICAL();
	g_menuLast = HOMEPAGE_CT;
	g_menuSel = HOMEPAGE_FLOW;
	g_homeSel = 1;
	g_menu[0].back = Home_Back;
	g_menu[0].ok = Menu_Nop;
	g_menu[0].down = g_menu[0].up = Menu_UpDownWrap;
	g_menu[1].back = Home_Back;
	g_menu[1].ok = Menu_Nop;
	g_menu[1].down = g_menu[1].up = Menu_UpDownWrap;
	g_menu[2].back = Menu_Main;
	g_menu[2].ok = Menu_Nop;
	g_menu[2].down = g_menu[2].up = Menu_UpDownWrap;
	SF_SET(b2, blink, 1);   /* CE_MODIFIED: SF_SET */
	LCD_Clear();
	Home_Draw();
}

/* draw a list of up to 9 lines per page from a text-table array */
#define MENU_DRAW_LIST(txt) \
	page = g_menuSel / MENU_ROWS; \
	last = (g_menuLast + 1) / MENU_ROWS; \
	i = page * MENU_ROWS; \
	for (row = 0; row < (last != page ? MENU_ROWS : g_menuLast + 1 - last * MENU_ROWS); row++, i++) \
		Menu_DrawLine(i + 1, row, txt[i][g_language], g_menuSel == i ? 1 : 0)

/* CE_MODIFIED: the work modes through CE_WorkModeName: Sofar's g_txtWorkMode has 5 rows, Run Once
 * is the 6th (original: MENU_DRAW_LIST(g_txtWorkMode)) */
#define MENU_DRAW_WORKMODES() \
	page = g_menuSel / MENU_ROWS; \
	last = (g_menuLast + 1) / MENU_ROWS; \
	i = page * MENU_ROWS; \
	for (row = 0; row < (last != page ? MENU_ROWS : g_menuLast + 1 - last * MENU_ROWS); row++, i++) \
		Menu_DrawLine(i + 1, row, CE_WorkModeName(i), g_menuSel == i ? 1 : 0)

/* Event List: Current EventList / history */
void Menu_EventList(void)
{
	uint8_t i, row, page, last;

	g_menuLast = 1;
	SYSF_B2_SET(SYSF_B2_LIVE_SCREEN, 0);   /* CE_MODIFIED: locked */
	g_menu[0].back = Menu_EventList_Back;
	g_menu[0].ok = EventList_Ok;
	g_menu[0].up = Menu_Nop;
	g_menu[0].down = EventListMenu_UpDown;
	g_menu[1].back = Menu_EventList_Back;
	g_menu[1].ok = EventList_Ok2;
	g_menu[1].up = EventListMenu_UpDown;
	g_menu[1].down = Menu_Nop;
	LCD_Clear();
	MENU_DRAW_LIST(g_txtEventMenu);
}

/* Auto Test list */
void Menu_AutoTest(void)
{
	uint8_t i, row, page, last;

	SYSF_B2_SET(SYSF_B2_LIVE_SCREEN, 0);   /* CE_MODIFIED: locked */
	g_menuLast = 4;
	LCD_Clear();
	g_menu[0].back = AutoTestMenu_Back;
	g_menu[0].ok = AutoTest_Begin;
	g_menu[0].down = g_menu[0].up = AutoTestMenu_UpDown;
	g_menu[1].back = AutoTestMenu_Back;
	g_menu[1].ok = AutoTest_Begin2;
	g_menu[1].down = g_menu[1].up = AutoTestMenu_UpDown;
	g_menu[2].back = AutoTestMenu_Back;
	g_menu[2].ok = Menu_PfTime;
	g_menu[2].down = g_menu[2].up = AutoTestMenu_UpDown;
	g_menu[3].back = AutoTestMenu_Back;
	g_menu[3].ok = Menu_QvTime;
	g_menu[3].down = g_menu[3].up = AutoTestMenu_UpDown;
	g_menu[4].back = AutoTestMenu_Back;
	g_menu[4].ok = Menu_Control81S1;
	g_menu[4].down = g_menu[4].up = AutoTestMenu_UpDown;
	MENU_DRAW_LIST(g_txtAutoTest);
}

/* Work Mode Set: Auto / Time-of-use / Timing / Passive / Peak Shaving, cursor on the current mode */
void Menu_WorkMode(void)
{
	uint8_t i, row, page, last;

	g_menuLast = WORKMODE_RUN_ONCE;   /* CE_MODIFIED: 6th line Run Once (original: 4) */
	SYSF_B3_SET(SYSF_B3_IN_WORK_MODE, 1);   /* CE_MODIFIED: locked */
	g_menuSel = g_storageMode;
	LCD_Clear();
	g_menu[WORKMODE_AUTO].back = WorkMode_Back;
	g_menu[WORKMODE_AUTO].ok = WorkMode_ApplyAuto;
	g_menu[WORKMODE_AUTO].up = Menu_Nop;
	g_menu[WORKMODE_AUTO].down = WorkModeMenu_UpDown;
	g_menu[WORKMODE_TIME_OF_USE].back = WorkMode_Back;
	g_menu[WORKMODE_TIME_OF_USE].ok = TouEdit_Open;
	g_menu[WORKMODE_TIME_OF_USE].down = g_menu[WORKMODE_TIME_OF_USE].up = WorkModeMenu_UpDown;
	g_menu[WORKMODE_TIMING].back = WorkMode_Back;
	g_menu[WORKMODE_TIMING].ok = CE_TimingMenu_Open;   /* CE_MODIFIED: overview and window editor (gcc/port/ce_menu.c); original: TimingEdit_Open */
	g_menu[WORKMODE_TIMING].down = g_menu[WORKMODE_TIMING].up = WorkModeMenu_UpDown;
	g_menu[WORKMODE_PASSIVE].back = WorkMode_Back;
	g_menu[WORKMODE_PASSIVE].ok = WorkMode_SelectPassive;
	g_menu[WORKMODE_PASSIVE].down = g_menu[WORKMODE_PASSIVE].up = WorkModeMenu_UpDown;
	g_menu[WORKMODE_PEAK_SHAVING].back = WorkMode_Back;
	g_menu[WORKMODE_PEAK_SHAVING].ok = Menu_PeakShaveThresh;
	g_menu[WORKMODE_PEAK_SHAVING].down = g_menu[WORKMODE_PEAK_SHAVING].up = WorkModeMenu_UpDown;   /* CE_MODIFIED: Run Once follows (original: down Menu_Nop) */
	g_menu[WORKMODE_RUN_ONCE].back = WorkMode_Back;         /* CE_MODIFIED: Run Once (gcc/port/ce_menu.c) */
	g_menu[WORKMODE_RUN_ONCE].ok = CE_RunOnceMenu_Open;
	g_menu[WORKMODE_RUN_ONCE].up = WorkModeMenu_UpDown;
	g_menu[WORKMODE_RUN_ONCE].down = Menu_Nop;
	g_curScreen = Menu_WorkMode;
	MENU_DRAW_WORKMODES();
}

/* ---- Menu_Settings (0x301BC): "Enter Setting" list ---- */

#define SET_ITEM(t, okfn) \
	g_menu[i].text = (t); \
	g_menu[i].back = Menu_BackToMain2; \
	g_menu[i].ok = okfn; \
	g_menu[i].up = Menu_ListUpDown; \
	g_menu[i++].down = Menu_ListUpDown

void Menu_Settings(void)
{
	uint8_t i, k, row, page, pages;

	SYSF_B2_SET(SYSF_B2_LIVE_SCREEN, 0);   /* CE_MODIFIED: locked */
	LCD_Clear();
	i = 0;
	g_menu[i].text = g_txtSettings[0][g_language];
	g_menu[i].back = Menu_BackToMain2;
	g_menu[i].ok = Menu_Settings_OkBattery;
	g_menu[i].up = Menu_ListUpDown;   /* CE_MODIFIED: Up on the first line wraps to the last (original: Menu_Nop) */
	g_menu[i++].down = Menu_ListUpDown;
	SET_ITEM(g_txtSettings[11][g_language], Settings_OkWorkMode);     /* Work Mode Set; CE_MODIFIED: second, after the battery parameters (original: after Logic interface / Auto Test, the 11th or 12th line) */
	SET_ITEM(g_txtSettings[1][g_language], Settings_OkClearEnergy);      /* Clear Energy Data */
	SET_ITEM(g_txtSettings[2][g_language], Menu_ClearEvents);      /* Clear Events */
	SET_ITEM(g_txtSettings[3][g_language], Menu_SetCountryLocked);      /* Set Country */
	SET_ITEM(g_txtSettings[4][g_language], Settings_OkCommunication);      /* Set Communication */
	SET_ITEM(g_txtSettings[5][g_language], Settings_OkSetCountry);      /* Function To Set Country */
	SET_ITEM(g_txtSettings[6][g_language], Menu_Language);      /* Set Language */
	SET_ITEM(g_txtSettings[7][g_language], Menu_SetTime);      /* Set Time */
	SET_ITEM(g_txtSettings[8][g_language], Settings_OkEpsMode);      /* Set EPS Mode */
	SET_ITEM(g_txtSettings[9][g_language], Settings_OkLogicIf);      /* Logic interface */
	if (COUNTRY_IS_ITALY(g_countryCode)) {
		SET_ITEM(g_txtSettings[10][g_language], Menu_Settings_OkAutoTest);   /* Auto Test (Italy) */
	}
	SET_ITEM(g_txtSettings[13][g_language], Settings_OkCtpvScale);     /* CTpv Scale Factor */
	SET_ITEM(g_txtSettings[14][g_language], Menu_PasswordCtDir);     /* CT Direction */
	SET_ITEM(g_txtSettings[12][g_language], Settings_OkSafetyParams);     /* Safety Param. Settings */
	SET_ITEM(g_txtSettings[16][g_language], Settings_OkCtCalib);     /* CT Calibration */
	if (g_countryCode == COUNTRY_AUSTRALIA || g_countryCode == COUNTRY_NEW_ZEALAND) {
		g_menu[i].text = "Anti Reflux";
		g_menu[i].back = Menu_BackToMain2;
		g_menu[i].ok = Menu_AntiRefluxFromTop;
		g_menu[i].up = Menu_ListUpDown;
		g_menu[i++].down = Menu_ListUpDown;   /* CE_MODIFIED: was Menu_Nop, so Down stopped here and the
		                                       * next line (PCC Limit Scheme Config) could not be reached;
		                                       * Sofar fixed this in V3.64 */
	} else {
		SET_ITEM(g_txtSettings[18][g_language], Settings_OkMeterCtrl);     /* Meter Control */
	}
	SET_ITEM(g_txtSettings[17][g_language], Settings_OkPcc);     /* PCC Limit Scheme Config */
	g_menuLast = i - 1;
	g_curScreen = Menu_Settings;
	/* CE_MODIFIED (bug of the original fixed): the list is drawn here without
	 * noting which page is on the screen. Menu_ListUpDown then compares with the page of an
	 * earlier visit and does not clear the screen on a page change, so line 9 of the first page
	 * stays visible under the eight lines of the second one. */
	g_listPageShown = g_menuSel < MENU_ROWS ? 0 : 1;
	page = g_menuSel / MENU_ROWS;
	pages = (g_menuLast + 1) / MENU_ROWS;
	k = page * MENU_ROWS;
	for (row = 0; row < (pages != page ? MENU_ROWS : g_menuLast + 1 - pages * MENU_ROWS); row++, k++)
		Menu_DrawLine(k + 1, row, g_menu[k].text, g_menuSel == k ? 1 : 0);
}

/* 0x2755C - Up/Down in the Event List menu */
void EventListMenu_UpDown(void)
{
	uint8_t i, row, page, last;

	switch (g_key)
	{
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
	MENU_DRAW_LIST(g_txtEventMenu);
}
/* password gate before an installer screen: Back -> Menu_Back, OK -> the screen */
#define PWD_GATE(name, screen) \
void name(void) \
{ \
	NAV_PUSH_SEL(); \
	NAV_PUSH_SCR(g_curScreen); \
	g_menuSel = g_menuLast = 0; \
	Msg_InputPassword(); \
	g_pwdCancelScreen = Menu_Back; \
	g_pwdOkScreen = screen; \
	Menu_Password(); \
}

/* 0x2FC38, 0x30E50, 0x31134, 0x3151C, 0x315A8 */
PWD_GATE(Settings_OkMeterCtrl, Menu_MeterCtrl)
PWD_GATE(Settings_OkCtCalib, Menu_CtCalibration)
PWD_GATE(Settings_OkClearEnergy, Menu_ClearProd)
PWD_GATE(Settings_OkSafetyParams, StartParams_Open)
PWD_GATE(Settings_OkSetCountry, Menu_CountryUnlock)

/* 0x27B30 - load the insulation test parameters from /Insulation.txt and send them (DSP 0x38) */
void Insulation_LoadAndSend(void)
{
	uint8_t i;
	uint8_t r;
	uint8_t buf[0x20];
	for (i = 0; i <= g_menuLast; i++)
	{
		/* CE_MODIFIED: OK closes the message like Back (Sofar: OK did nothing) */
		g_menu[i].back = Menu_StartParams;
		g_menu[i].ok = Menu_StartParams;
		g_menu[i].up = g_menu[i].down = Menu_Nop;
	}
	MemFill(buf, 0, 0x20);
	if (Log_ReadFields4(buf, k_pathInsulation, 4) == 0)
	{
		if (Words_AnyAbove1(buf))
		{
			Msg_SetDisabled();
			return;
		}
		r = DspParam_Write(DSPPARAM_INSULATION, buf);
		if (r == 1)
		{
			Msg_SetDisabled();
			return;
		}
	}
	else
	{
		Msg_SetDisabled();
		return;
	}
	Msg_SetOk();
}
/* 0x28C6C: clone of Insulation_LoadAndSend (tools/clonegen.py) */
void SafetyStart_LoadAndSend(void)
{
	uint8_t i;
	uint8_t r;
	uint8_t buf[0x20];
	for (i = 0; i <= g_menuLast; i++)
	{
		/* CE_MODIFIED: OK closes the message like Back (Sofar: OK did nothing) */
		g_menu[i].back = Menu_StartParams;
		g_menu[i].ok = Menu_StartParams;
		g_menu[i].up = g_menu[i].down = Menu_Nop;
	}
	MemFill(buf, 0, 0x20);
	if (Log_ReadFields4(buf, k_pathSafetyStart, 0x8) == 0)
	{
		if (SafetyStart_Check(buf))
		{
			Msg_SetDisabled();
			return;
		}
		r = DspParam_Write(DSPPARAM_START, buf);
		if (r == 1)
		{
			Msg_SetDisabled();
			return;
		}
	}
	else
	{
		Msg_SetDisabled();
		return;
	}
	Msg_SetOk();
}

/* 0x28D08: clone of Insulation_LoadAndSend (tools/clonegen.py) */
void SafetyFreq_LoadAndSend(void)
{
	uint8_t i;
	uint8_t r;
	uint8_t buf[0x20];
	for (i = 0; i <= g_menuLast; i++)
	{
		/* CE_MODIFIED: OK closes the message like Back (Sofar: OK did nothing) */
		g_menu[i].back = Menu_StartParams;
		g_menu[i].ok = Menu_StartParams;
		g_menu[i].up = g_menu[i].down = Menu_Nop;
	}
	MemFill(buf, 0, 0x20);
	if (Log_ReadFields4(buf, k_pathSafetyFreq, 0x9) == 0)
	{
		if (SafetyFreq_Check(buf))
		{
			Msg_SetDisabled();
			return;
		}
		r = DspParam_Write(DSPPARAM_FREQ, buf);
		if (r == 1)
		{
			Msg_SetDisabled();
			return;
		}
	}
	else
	{
		Msg_SetDisabled();
		return;
	}
	Msg_SetOk();
}

/* 0x28DA4: clone of Insulation_LoadAndSend (tools/clonegen.py) */
void SafetyVolt_LoadAndSend(void)
{
	uint8_t i;
	uint8_t r;
	uint8_t buf[0x20];
	for (i = 0; i <= g_menuLast; i++)
	{
		/* CE_MODIFIED: OK closes the message like Back (Sofar: OK did nothing) */
		g_menu[i].back = Menu_StartParams;
		g_menu[i].ok = Menu_StartParams;
		g_menu[i].up = g_menu[i].down = Menu_Nop;
	}
	MemFill(buf, 0, 0x20);
	if (Log_ReadFields4(buf, k_pathSafetyVolt, 0xa) == 0)
	{
		if (SafetyVolt_Check(buf))
		{
			Msg_SetDisabled();
			return;
		}
		r = DspParam_Write(DSPPARAM_VOLT, buf);
		if (r == 1)
		{
			Msg_SetDisabled();
			return;
		}
	}
	else
	{
		Msg_SetDisabled();
		return;
	}
	Msg_SetOk();
}

/* 0x290A0: clone of EventListMenu_UpDown (tools/clonegen.py) */
void WorkModeMenu_UpDown(void)
{
	uint8_t i, row, page, last;

	switch (g_key)
	{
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
	MENU_DRAW_WORKMODES();
}

/* 0x2F670: clone of EventListMenu_UpDown (tools/clonegen.py) */
void TwoLineMenu_UpDown(void)
{
	uint8_t i, row, page, last;

	switch (g_key)
	{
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
	MENU_DRAW_LIST(g_txtEpsMode);
}

/* 0x342DC: clone of EventListMenu_UpDown (tools/clonegen.py) */
void AutoTestMenu_UpDown(void)
{
	uint8_t i, row, page, last;

	switch (g_key)
	{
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
	MENU_DRAW_LIST(g_txtAutoTest);
}

/* 0x343AC: clone of EventListMenu_UpDown (tools/clonegen.py) */
void MainMenu_UpDown(void)
{
	/* CE_MODIFIED: six lines, Up/Down wrap around (gcc/port/ce_menu.c). The original moved
	 * g_menuSel by one without wrapping (Up on the first and Down on the last line did
	 * nothing) and redrew the list with MENU_DRAW_LIST(g_txtMainMenu). */
	CE_MainMenu_UpDown();
}

/* 0x29F88 - Back to the installer or the user settings list */
void Menu_BackToSettingsList(void)
{
	NAV_POP_SEL();
	if (g_accessLevel == ACCESS_USER)
		Menu_BatteryParamList();
	else
		Menu_BatteryParamListFull();
}

/* 0x26170 - one code down in the country list (the Down key; the name is swapped, as found) */
void CountryList_Up(void)
{
	uint8_t row = 3;
	NumEdit_StepCodes(12, row + 1, NUMEDIT_DOWN, "");
	LCD_DrawText(0, row, "                           ", 0);
	LCD_DrawTextAligned(ALIGN_CENTER, 0, row, g_txtCountries[g_numEdit.value], 0);
}

/* 0x2A524: clone of Menu_BackToSettingsList (tools/clonegen.py) */
void BatteryParam_Back(void)
{
	NAV_POP_SEL();
	if (g_accessLevel == ACCESS_USER)
		Menu_BatteryParamList();
	else
		Menu_BatteryParamListFull();
}

/* 0x2A70C: clone of Menu_BackToSettingsList (tools/clonegen.py) */
void BatDischargeDepth_Back(void)
{
	NAV_POP_SEL();
	if (g_accessLevel == ACCESS_USER)
		Menu_BatteryParamList();
	else
		Menu_BatteryParamListFull();
}

/* 0x2B088: clone of Menu_BackToSettingsList (tools/clonegen.py) */
void BatBrand_Back(void)
{
	NAV_POP_SEL();
	if (g_accessLevel == ACCESS_USER)
		Menu_BatteryParamList();
	else
		Menu_BatteryParamListFull();
}

/* 0x261D0 - one code up in the country list (the Up key; the name is swapped, as found) */
void CountryList_Down(void)
{
	uint8_t row = 3;
	NumEdit_StepCodes(12, row + 1, NUMEDIT_UP, "");
	LCD_DrawText(0, row, "                           ", 0);
	LCD_DrawTextAligned(ALIGN_CENTER, 0, row, g_txtCountries[g_numEdit.value], 0);
}

/* 0x337D8 - Set Country: list of country names 0..0x81 */
void Menu_SetCountry(void)
{
	uint8_t i, row;
	row = 3;
	g_menuLast = 1;
	g_menuSel = 0;
	for (i = 0; i <= g_menuLast; i++)
	{
		g_menu[i].back = Menu_BackToSettings2;
		g_menu[i].ok = Country_ApplyCode;
		g_menu[i].up = CountryList_Down;
		g_menu[i].down = CountryList_Up;
	}
	g_numEdit.max = COUNTRY_LAST;
	g_numEdit.min = 0;
	g_numEdit.dec = 0;
	g_numEdit.value = g_countryCode;
	NumEdit_Step(12, row + 1, NUMEDIT_OPEN, "");
	LCD_DrawText(0, row, "                           ", 0);
	LCD_DrawTextAligned(ALIGN_CENTER, 0, row, g_txtCountries[g_numEdit.value], 0);
}

/* 0x2EBA8 - Control 81.S1: Enable / Disable */
void Menu_Control81S1(void)
{
	uint8_t i, row, page, last;
	NAV_PUSH_SEL();
	g_menuLast = 1;
	g_menuSel = 0;
	g_ctrl81S1 = CTRL81_ENABLE;
	g_menu[0].back = Control81S1_Back;
	g_menu[0].ok = Control81S1_Apply;
	g_menu[0].up = Menu_Nop;
	g_menu[0].down = Ctrl81S1_UpDown;
	g_menu[1].back = Control81S1_Back;
	g_menu[1].ok = Control81S1_Apply;
	g_menu[1].up = Ctrl81S1_UpDown;
	g_menu[1].down = Menu_Nop;
	LCD_Clear();
	MENU_DRAW_LIST(g_txt81S1);
}
/* 0x2ECB0 - Up/Down in Control 81.S1: 0 = enable (0x0F), 1 = disable (0x0A) */
void Ctrl81S1_UpDown(void)
{
	uint8_t i, row, page, last;
	switch (g_key)
	{
	case KEY_UP:
		if (g_menuSel == 1)
		{
			g_menuSel = 0;
			g_ctrl81S1 = CTRL81_ENABLE;
		}
		else                              /* CE_MODIFIED: wrap around (the original has no else: the key did nothing here) */
		{
			g_menuSel = 1;
			g_ctrl81S1 = CTRL81_DISABLE;
		}
		break;
	case KEY_DOWN:
		if (g_menuSel == 0)
		{
			g_menuSel = 1;
			g_ctrl81S1 = CTRL81_DISABLE;
		}
		else                              /* CE_MODIFIED: wrap around */
		{
			g_menuSel = 0;
			g_ctrl81S1 = CTRL81_ENABLE;
		}
		break;
	default:
		break;
	}
	LCD_Clear();
	MENU_DRAW_LIST(g_txt81S1);
}

/* 0x340D8 - Up/Down in a g_menu[].text list (clears the screen when the page changes) */
void Menu_ListUpDown(void)
{
	uint8_t k, row, page, pages;
	switch (g_key)
	{
	case KEY_UP:
		if (g_menuSel > 0)
			g_menuSel--;
		else
			g_menuSel = g_menuLast;   /* CE_MODIFIED: wrap around (the original has no else) */
		break;
	case KEY_DOWN:
		if (g_menuSel < g_menuLast)
			g_menuSel++;
		else
			g_menuSel = 0;         /* CE_MODIFIED: wrap around */
		break;
	default:
		break;
	}
	if (g_menuSel < MENU_ROWS)
		g_listPage = 0;
	else
		g_listPage = 1;
	if (g_listPage != g_listPageShown)
		LCD_Clear();
	g_listPageShown = g_listPage;
	page = g_menuSel / MENU_ROWS;
	pages = (g_menuLast + 1) / MENU_ROWS;
	k = page * MENU_ROWS;
	for (row = 0; row < (pages != page ? MENU_ROWS : g_menuLast + 1 - pages * MENU_ROWS); row++, k++)
		Menu_DrawLine(k + 1, row, g_menu[k].text, g_menuSel == k ? 1 : 0);
}

#define DIGIT_KEYS(back_, ok_, up_, down_) \
	for (i = 0; i <= g_menuLast; i++) \
	{ \
		g_menu[i].back = back_; \
		g_menu[i].ok = ok_; \
		g_menu[i].up = up_; \
		g_menu[i].down = down_; \
	}

/* 0x32E9C - QV Time Setting: two digits "dd s" */
void Menu_QvTime(void)
{
	uint8_t i;
	NAV_PUSH_SEL();
	g_menuLast = 1;
	g_menuSel = 0;
	DIGIT_KEYS(QvTime_Back, QvTime_Apply, QvTime_DigitUp, QvTime_DigitDown)
	LCD_Clear();
	g_qvTimeGlyphs[0] = GLYPH_STAR;
	g_qvTimeGlyphs[1] = GLYPH_STAR;
	g_digitEdit2[0] = DIGIT_BLANK;
	g_digitEdit2[1] = DIGIT_BLANK;
	LCD_PutGlyph(0, 2, GLYPH_S);
	LCD_PutGlyph(1, 2, GLYPH_LOWER_E);
	LCD_PutGlyph(2, 2, GLYPH_LOWER_T);
	LCD_PutGlyph(3, 2, GLYPH_COLON);
	LCD_PutGlyph(4, 2, GLYPH_BLANK);
	LCD_PutGlyph(5, 2, g_qvTimeGlyphs[0]);
	LCD_PutGlyph(6, 2, g_qvTimeGlyphs[1]);
	LCD_PutGlyph(7, 2, GLYPH_BLANK);
	LCD_PutGlyph(8, 2, GLYPH_LOWER_S);
	LCD_PutGlyph(9, 2, GLYPH_BLANK);
	LCD_PutGlyph(10, 2, GLYPH_BLANK);
	LCD_PutGlyph(11, 2, GLYPH_BLANK);
	LCD_PutGlyph(12, 2, GLYPH_BLANK);
	LCD_PutGlyph(13, 2, GLYPH_BLANK);
	LCD_PutGlyph(14, 2, GLYPH_BLANK);
	LCD_PutGlyph(15, 2, GLYPH_BLANK);
}

/* 0x32BF4 - PF Time Setting: four digits "d.ddd s" */
void Menu_PfTime(void)
{
	uint8_t i;
	NAV_PUSH_SEL();
	g_menuLast = 3;
	g_menuSel = 0;
	DIGIT_KEYS(PfTime_Back, PfTime_Apply, PfTime_DigitUp, PfTime_DigitDown)
	LCD_Clear();
	g_pfTimeGlyphs[0] = GLYPH_STAR;
	g_pfTimeGlyphs[1] = GLYPH_STAR;
	g_pfTimeGlyphs[2] = GLYPH_STAR;
	g_pfTimeGlyphs[3] = GLYPH_STAR;
	g_digitEdit[0] = DIGIT_BLANK;
	g_digitEdit[1] = DIGIT_BLANK;
	g_digitEdit[2] = DIGIT_BLANK;
	g_digitEdit[3] = DIGIT_BLANK;
	LCD_PutGlyph(0, 2, GLYPH_S);
	LCD_PutGlyph(1, 2, GLYPH_LOWER_E);
	LCD_PutGlyph(2, 2, GLYPH_LOWER_T);
	LCD_PutGlyph(3, 2, GLYPH_COLON);
	LCD_PutGlyph(4, 2, GLYPH_BLANK);
	LCD_PutGlyph(5, 2, g_pfTimeGlyphs[0]);
	LCD_PutGlyph(6, 2, GLYPH_DOT);
	LCD_PutGlyph(7, 2, g_pfTimeGlyphs[1]);
	LCD_PutGlyph(8, 2, g_pfTimeGlyphs[2]);
	LCD_PutGlyph(9, 2, g_pfTimeGlyphs[3]);
	LCD_PutGlyph(10, 2, GLYPH_LOWER_S);
	LCD_PutGlyph(11, 2, GLYPH_BLANK);
	LCD_PutGlyph(12, 2, GLYPH_BLANK);
	LCD_PutGlyph(13, 2, GLYPH_BLANK);
	LCD_PutGlyph(14, 2, GLYPH_BLANK);
	LCD_PutGlyph(15, 2, GLYPH_BLANK);
}

/* 0x28FE0 - Up/Down in a g_menu[].text list (no page-change clear) */
void TextList_UpDown(void)
{
	uint8_t k, row, page, pages;
	switch (g_key)
	{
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
	page = g_menuSel / MENU_ROWS;
	pages = (g_menuLast + 1) / MENU_ROWS;
	k = page * MENU_ROWS;
	for (row = 0; row < (pages != page ? MENU_ROWS : g_menuLast + 1 - pages * MENU_ROWS); row++, k++)
		Menu_DrawLine(k + 1, row, g_menu[k].text, g_menuSel == k ? 1 : 0);
}

/* 0x30908 - push the screen, then Menu_AntiReflux from the first line */
void Menu_AntiRefluxFromTop(void)
{
	NAV_PUSH_SEL();
	NAV_PUSH_SCR(g_curScreen);
	g_menuSel = 0;
	Menu_AntiReflux();
}
/* 0x31E5C: clone of Menu_AntiRefluxFromTop (tools/clonegen.py) */
void Settings_OkPcc(void)
{
	NAV_PUSH_SEL();
	NAV_PUSH_SCR(g_curScreen);
	g_menuSel = 0;
	Menu_Pcc();
}

/* 0x34018: clone of TextList_UpDown (tools/clonegen.py) */
void CommMenu_UpDown(void)
{
	uint8_t k, row, page, pages;
	switch (g_key)
	{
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
	page = g_menuSel / MENU_ROWS;
	pages = (g_menuLast + 1) / MENU_ROWS;
	k = page * MENU_ROWS;
	for (row = 0; row < (pages != page ? MENU_ROWS : g_menuLast + 1 - pages * MENU_ROWS); row++, k++)
		Menu_DrawLine(k + 1, row, g_menu[k].text, g_menuSel == k ? 1 : 0);
}

/* 0x2791C - Up/Down in a g_menu[].text list, clearing the screen at a page edge */
void TextList_UpDownClear(void)
{
	uint8_t k, row, page, pages;
	switch (g_key)
	{
	case KEY_UP:
		if (g_menuSel > 0)
		{
			if (g_menuSel % MENU_ROWS == 0)
				LCD_Clear();
			g_menuSel--;
		}
		CE_WRAP_TO_LAST
		break;
	case KEY_DOWN:
		if (g_menuSel < g_menuLast)
		{
			if (g_menuSel % MENU_ROWS == MENU_ROWS - 1)
				LCD_Clear();
			g_menuSel++;
		}
		CE_WRAP_TO_FIRST
		break;
	default:
		break;
	}
	page = g_menuSel / MENU_ROWS;
	pages = (g_menuLast + 1) / MENU_ROWS;
	k = page * MENU_ROWS;
	for (row = 0; row < (pages != page ? MENU_ROWS : g_menuLast + 1 - pages * MENU_ROWS); row++, k++)
		Menu_DrawLine(k + 1, row, g_menu[k].text, g_menuSel == k ? 1 : 0);
}

/* 0x27440 - Update menu: Update(PCS) / Update(BMS) */
void Menu_Update(void)
{
	uint8_t j, i, row, page, last;
	g_menuLast = 1;
	g_menuSel = 0;
	LCD_Clear();
	g_menu[0].text = g_txtUpdate[0][g_language];
	g_menu[0].ok = CE_Update_Start;   /* CE_MODIFIED: may ask first whether the DSP update is needed (gcc/port/ce_menu.c); original: ArmUpdate_Start */
	g_menu[1].text = g_txtUpdate[1][g_language];
	g_menu[1].ok = Menu_StartBmsUpdate;
	g_curScreen = Menu_Update;
	for (j = 0; j <= g_menuLast; j++)
	{
		g_menu[j].back = Menu_Back;
		g_menu[j].down = g_menu[j].up = TextList_UpDownClear;
	}
	MENU_DRAW_LIST(g_txtUpdate);
	/* CE_MODIFIED: "PCS" (power conversion system) is the inverter itself; say so. Only
	 * where the English text is shown (languages 1 and 4..9 share it); Chinese, Italian and
	 * German keep the vendor's text. The list handlers redraw from g_menu[].text. */
	if (g_txtUpdate[0][g_language] == g_txtUpdate[0][1])
	{
		g_menu[0].text = "Update(This Inverter)";
		Menu_DrawLine(1, 0, g_menu[0].text, g_menuSel == 0 ? 1 : 0);
	}
}

/* 0x29CF0 - Anti-reflux menu */
void Menu_AntiReflux(void)
{
	uint8_t i, k, row, page, pages;
	LCD_Clear();
	i = 0;
	g_menu[i].text = g_txtAntiReflux[4][g_language];
	g_menu[i++].ok = Settings_OkMeterCtrl;
	g_menu[i].text = g_txtAntiReflux[0][g_language];
	g_menu[i++].ok = Menu_AntiRefluxCtrl;
	g_menu[i].text = g_txtAntiReflux[1][g_language];
	g_menu[i++].ok = Menu_RefluxPower;
	g_menu[i].text = g_txtAntiReflux[2][g_language];
	g_menu[i++].ok = Menu_HardAntiRefluxCtrl;
	g_menu[i].text = g_txtAntiReflux[3][g_language];
	g_menu[i++].ok = Menu_HardRefluxPower;
	g_menuLast = i - 1;
	g_curScreen = Menu_AntiReflux;
	for (i = 0; i <= g_menuLast; i++)
	{
		g_menu[i].back = Menu_Back;
		g_menu[i].down = g_menu[i].up = TextList_UpDownClear;
	}
	page = g_menuSel / MENU_ROWS;
	pages = (g_menuLast + 1) / MENU_ROWS;
	k = page * MENU_ROWS;
	for (row = 0; row < (pages != page ? MENU_ROWS : g_menuLast + 1 - pages * MENU_ROWS); row++, k++)
		Menu_DrawLine(k + 1, row, g_menu[k].text, g_menuSel == k ? 1 : 0);
}

/* 0x2E9A8 - language list Up/Down */
void LanguageList_UpDown(void)
{
	uint8_t k, row, page, pages;
	switch (g_key)
	{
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
	LCD_Clear();
	page = g_menuSel / MENU_ROWS;
	pages = (g_menuLast + 1) / MENU_ROWS;
	k = page * MENU_ROWS;
	for (row = 0; row < (pages != page ? MENU_ROWS : g_menuLast + 1 - pages * MENU_ROWS); row++, k++)
		Menu_DrawLine(k + 1, row, g_txtLanguages[k], g_menuSel == k ? 1 : 0);
}

/* 0x2FA68 - glyphs "20yy-mm-dd hh:mm" of record idx */
void Record_DrawTime(uint8_t idx)
{
	g_dateGlyphs[0] = 2;
	g_dateGlyphs[1] = 0;
	g_dateGlyphs[2] = g_eventRecs[EventRec_Offset(idx) + 1] >> 4;
	g_dateGlyphs[3] = g_eventRecs[EventRec_Offset(idx) + 1] & 0x0F;
	g_dateGlyphs[4] = GLYPH_MINUS;
	g_dateGlyphs[5] = g_eventRecs[EventRec_Offset(idx) + 2] >> 4;
	g_dateGlyphs[6] = g_eventRecs[EventRec_Offset(idx) + 2] & 0x0F;
	g_dateGlyphs[7] = GLYPH_MINUS;
	g_dateGlyphs[8] = g_eventRecs[EventRec_Offset(idx) + 3] >> 4;
	g_dateGlyphs[9] = g_eventRecs[EventRec_Offset(idx) + 3] & 0x0F;
	g_dateGlyphs[10] = GLYPH_BLANK;
	g_dateGlyphs[11] = g_eventRecs[EventRec_Offset(idx) + 5] >> 4;
	g_dateGlyphs[12] = g_eventRecs[EventRec_Offset(idx) + 5] & 0x0F;
	g_dateGlyphs[13] = GLYPH_COLON;
	g_dateGlyphs[14] = g_eventRecs[EventRec_Offset(idx) + 6] >> 4;
	g_dateGlyphs[15] = g_eventRecs[EventRec_Offset(idx) + 6] & 0x0F;
}

/* 0x2FCC4 - start parameters menu */
void Menu_StartParams(void)
{
	uint8_t i, row, page, last;
	g_menuLast = 2;
	g_menu[0].back = StartParams_Back;
	g_menu[0].ok = SafetyStart_LoadAndSend;
	g_menu[0].up = Menu_Nop;
	g_menu[0].down = StartParams_UpDown;
	g_menu[1].back = StartParams_Back;
	g_menu[1].ok = SafetyVolt_LoadAndSend;
	g_menu[1].up = StartParams_UpDown;
	g_menu[1].down = StartParams_UpDown;
	g_menu[2].back = StartParams_Back;
	g_menu[2].ok = SafetyFreq_LoadAndSend;
	g_menu[2].up = StartParams_UpDown;
	g_menu[2].down = StartParams_UpDown;
	g_menu[3].back = StartParams_Back;
	g_menu[3].ok = Insulation_LoadAndSend;
	g_menu[3].up = StartParams_UpDown;
	g_menu[3].down = Menu_Nop;
	LCD_Clear();
	MENU_DRAW_LIST(g_txtStartParams);
}

/* 0x2FDC8 - start parameters menu Up/Down */
void StartParams_UpDown(void)
{
	uint8_t i, row, page, last;
	switch (g_key)
	{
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
	LCD_Clear();
	MENU_DRAW_LIST(g_txtStartParams);
}

/* 0x2FE9C - Up/Down in a g_menu[].text list (clears the screen when the page changes) */
void TextList_UpDownPage(void)
{
	uint8_t k, row = 3, page, pages;
	switch (g_key)
	{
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
	if (g_menuSel < MENU_ROWS)
		g_textListPage = 0;
	else
		g_textListPage = 1;
	if (g_textListPage != g_textListPageShown)
		LCD_Clear();
	g_textListPageShown = g_textListPage;
	page = g_menuSel / MENU_ROWS;
	pages = (g_menuLast + 1) / MENU_ROWS;
	k = page * MENU_ROWS;
	for (row = 0; row < (pages != page ? MENU_ROWS : g_menuLast + 1 - pages * MENU_ROWS); row++, k++)
		Menu_DrawLine(k + 1, row, g_menu[k].text, g_menuSel == k ? 1 : 0);
}

/* 0x300D8 - two-line settings menu */
void Menu_TwoLineSettings(void)
{
	uint8_t i, row, page, last;
	g_menuLast = 1;
	g_menu[0].back = TwoLineSettings_Back;
	g_menu[0].ok = EpsModeCtrl_Open;
	g_menu[0].up = Menu_Nop;
	g_menu[0].down = TwoLineMenu_UpDown;
	g_menu[1].back = TwoLineSettings_Back;
	g_menu[1].ok = TwoLineSettings_OkEpsChangeover;
	g_menu[1].up = TwoLineMenu_UpDown;
	g_menu[1].down = Menu_Nop;
	g_curScreen = Menu_TwoLineSettings;
	LCD_Clear();
	MENU_DRAW_LIST(g_txtEpsMode);
}

/* 0x28770 - QV Time digit Down: blank (10) -> 0, else count down to 0 (no wrap); redraw */
void QvTime_DigitDown(void)
{
	if (g_digitEdit2[g_menuSel] == DIGIT_BLANK)
		g_digitEdit2[g_menuSel] = 0;
	else if (g_digitEdit2[g_menuSel] > 0)
		g_digitEdit2[g_menuSel]--;
	g_qvTimeGlyphs[g_menuSel] = g_digitEdit2[g_menuSel];
	LCD_PutGlyph(0, 2, GLYPH_S);
	LCD_PutGlyph(1, 2, GLYPH_LOWER_E);
	LCD_PutGlyph(2, 2, GLYPH_LOWER_T);
	LCD_PutGlyph(3, 2, GLYPH_COLON);
	LCD_PutGlyph(4, 2, GLYPH_BLANK);
	LCD_PutGlyph(5, 2, g_qvTimeGlyphs[0]);
	LCD_PutGlyph(6, 2, g_qvTimeGlyphs[1]);
	LCD_PutGlyph(7, 2, GLYPH_BLANK);
	LCD_PutGlyph(8, 2, GLYPH_LOWER_S);
	LCD_PutGlyph(9, 2, GLYPH_BLANK);
	LCD_PutGlyph(10, 2, GLYPH_BLANK);
	LCD_PutGlyph(11, 2, GLYPH_BLANK);
	LCD_PutGlyph(12, 2, GLYPH_BLANK);
	LCD_PutGlyph(13, 2, GLYPH_BLANK);
	LCD_PutGlyph(14, 2, GLYPH_BLANK);
	LCD_PutGlyph(15, 2, GLYPH_BLANK);
}

#define PF_TIME_DRAW() \
	LCD_PutGlyph(0, 2, GLYPH_S); \
	LCD_PutGlyph(1, 2, GLYPH_LOWER_E); \
	LCD_PutGlyph(2, 2, GLYPH_LOWER_T); \
	LCD_PutGlyph(3, 2, GLYPH_COLON); \
	LCD_PutGlyph(4, 2, GLYPH_BLANK); \
	LCD_PutGlyph(5, 2, g_pfTimeGlyphs[0]); \
	LCD_PutGlyph(6, 2, GLYPH_DOT); \
	LCD_PutGlyph(7, 2, g_pfTimeGlyphs[1]); \
	LCD_PutGlyph(8, 2, g_pfTimeGlyphs[2]); \
	LCD_PutGlyph(9, 2, g_pfTimeGlyphs[3]); \
	LCD_PutGlyph(10, 2, GLYPH_LOWER_S); \
	LCD_PutGlyph(11, 2, GLYPH_BLANK); \
	LCD_PutGlyph(12, 2, GLYPH_BLANK); \
	LCD_PutGlyph(13, 2, GLYPH_BLANK); \
	LCD_PutGlyph(14, 2, GLYPH_BLANK); \
	LCD_PutGlyph(15, 2, GLYPH_BLANK)

#define QV_TIME_DRAW() \
	LCD_PutGlyph(0, 2, GLYPH_S); \
	LCD_PutGlyph(1, 2, GLYPH_LOWER_E); \
	LCD_PutGlyph(2, 2, GLYPH_LOWER_T); \
	LCD_PutGlyph(3, 2, GLYPH_COLON); \
	LCD_PutGlyph(4, 2, GLYPH_BLANK); \
	LCD_PutGlyph(5, 2, g_qvTimeGlyphs[0]); \
	LCD_PutGlyph(6, 2, g_qvTimeGlyphs[1]); \
	LCD_PutGlyph(7, 2, GLYPH_BLANK); \
	LCD_PutGlyph(8, 2, GLYPH_LOWER_S); \
	LCD_PutGlyph(9, 2, GLYPH_BLANK); \
	LCD_PutGlyph(10, 2, GLYPH_BLANK); \
	LCD_PutGlyph(11, 2, GLYPH_BLANK); \
	LCD_PutGlyph(12, 2, GLYPH_BLANK); \
	LCD_PutGlyph(13, 2, GLYPH_BLANK); \
	LCD_PutGlyph(14, 2, GLYPH_BLANK); \
	LCD_PutGlyph(15, 2, GLYPH_BLANK)

/* 0x282F8 - PF Time digit Down: blank -> 0, else count down to 0; redraw "d.ddd" */
void PfTime_DigitDown(void)
{
	if (g_digitEdit[g_menuSel] == DIGIT_BLANK)
		g_digitEdit[g_menuSel] = 0;
	else if (g_digitEdit[g_menuSel] > 0)
		g_digitEdit[g_menuSel]--;
	g_pfTimeGlyphs[g_menuSel] = g_digitEdit[g_menuSel];
	PF_TIME_DRAW();
}

/* 0x283F4 - PF Time digit Up: the first digit is 0 or 1 and with 1 the rest stay 0 (max 1.000) */
void PfTime_DigitUp(void)
{
	if (g_digitEdit[g_menuSel] == DIGIT_BLANK)
		g_digitEdit[g_menuSel] = 0;
	else if (g_menuSel == 0) {
		if (g_digitEdit[0] == 0)
			g_digitEdit[0] = 1;
	} else if (g_digitEdit[0] == 1)
		g_digitEdit[g_menuSel] = 0;
	else if (g_digitEdit[g_menuSel] < 9)
		g_digitEdit[g_menuSel]++;
	g_pfTimeGlyphs[g_menuSel] = g_digitEdit[g_menuSel];
	PF_TIME_DRAW();
}

/* 0x28868 - QV Time digit Up: the first digit is 0..3 and with 3 the second stays 0 (max 30) */
void QvTime_DigitUp(void)
{
	if (g_digitEdit2[g_menuSel] == DIGIT_BLANK)
		g_digitEdit2[g_menuSel] = 0;
	else if (g_menuSel == 0) {
		if (g_digitEdit2[0] <= 2)
			g_digitEdit2[0]++;
	} else if (g_digitEdit2[0] == 3)
		g_digitEdit2[g_menuSel] = 0;
	else if (g_digitEdit2[g_menuSel] < 9)
		g_digitEdit2[g_menuSel]++;
	g_qvTimeGlyphs[g_menuSel] = g_digitEdit2[g_menuSel];
	QV_TIME_DRAW();
}

/* 0x2C9D0 - OK on the password prompt: next digit, or after the 4th compare with the passwords
 * (level 3 / 2 / user 1; only 3 and 2 in the factory / service states) */
void Menu_PasswordCheck(void)
{
	uint8_t j;
	int bad;
	uint8_t row;

	if (g_pwdShown[g_menuSel] == GLYPH_STAR)
		return;
	row = 4;
	if (g_menuSel < 3) {
		g_menuSel++;
		for (j = 0; j < 4; j++) {
			if (j == g_menuSel)
				LCD_PutGlyphInv(j + 11, row, g_pwdShown[j]);
			else
				LCD_PutGlyph(j + 11, row, g_pwdShown[j]);
		}
	} else {
		bad = 0;
		if (g_stateFlags.b5.serviceHold) {
			if (!MemCmp(g_password3, g_pwdDigits, 4)) {
				bad = 0;
				g_accessLevel = ACCESS_LEVEL3;
			} else if (!MemCmp(g_password2, g_pwdDigits, 4)) {
				bad = 0;
				g_accessLevel = ACCESS_LEVEL2;
			} else {
				bad = 1;
			}
		} else if (g_stateFlags.b6.sysInfoPwd) {
			if (!MemCmp(g_password3, g_pwdDigits, 4)) {
				bad = 0;
				g_accessLevel = ACCESS_LEVEL3;
			} else if (!MemCmp(g_password2, g_pwdDigits, 4)) {
				bad = 0;
				g_accessLevel = ACCESS_LEVEL2;
			} else {
				bad = 1;
			}
		} else {
			if (!MemCmp(g_password3, g_pwdDigits, 4)) {
				bad = 0;
				g_accessLevel = ACCESS_LEVEL3;
			} else if (!MemCmp(g_password2, g_pwdDigits, 4)) {
				bad = 0;
				g_accessLevel = ACCESS_LEVEL2;
			} else if (!MemCmp(g_userPassword, g_pwdDigits, 4)) {
				bad = 0;
				g_accessLevel = ACCESS_USER;
			} else {
				bad = 1;
			}
		}
		LCD_Clear();
		if (bad > 0) {
			Msg_PasswordLine();
			g_menuSel = g_menuLast = 0;
			g_menu[0].back = Password_Back;
			g_menu[0].ok = Menu_Password;
			g_menu[0].down = g_menu[0].up = Menu_Nop;
		} else {
			g_menuSel = g_menuLast = 0;
			g_menu[0].back = Password_Back;
			g_menu[0].down = g_menu[0].up = g_menu[0].ok = Menu_Nop;
			SF_SET(b6, sysInfoPwd, 0);   /* CE_MODIFIED: this prompt is over (original: only Menu_SystemInfoPages cleared the flag) */
			g_pwdOkScreen();
		}
	}
}
