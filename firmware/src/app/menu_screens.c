/* Menu screens (installers): fill g_menu for the screen's lines and draw it. docs\menu.md. */
#include "menu.h"
#include "me3k_enums.h"

#define u8  uint8_t

extern u8 g_language;
extern Fn_t g_uiPeriodicFn;              /* 0x2007C050 callback slot (cleared by CtDir_Apply) */
extern const char *g_txtComm[][10];      /* 0x2007D2A0: Communication Addr., Baudrate, Databits, Parity, Stopbits */

extern void Communication_Back(void), CommMenu_UpDown(void);   /* 0x33FE8 0x34018 */
extern void Menu_CommAddr(void), Menu_CommBaud(void), Menu_CommDataBits(void), Menu_CommParity(void), Menu_CommStopBits(void);
extern void Menu_BackToMain(void), Menu_UpDownForward(void), SystemInfo_Refresh(void);   /* 0x4B89C */
extern void maybe_BatType_FromDsp(u8 x);   /* 0x23D7C */
extern void maybe_SystemInfo_Page(u8 page);

/* Set Communication */
void Menu_Communication(void)
{
	u8 i;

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

/* System Information: 3 pages drawn by maybe_SystemInfo_Page */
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
	maybe_BatType_FromDsp(0);
	maybe_SystemInfo_Page(3);
	g_uiPeriodicFn = SystemInfo_Refresh;
	g_sysFlags.inMenu = 1;
}

extern u8 g_pwdShown[4];
extern u8 g_pwdDigits[4];
extern void Password_Back(void), Menu_PasswordCheck(void), Password_DigitUp(void), Password_DigitDown(void);
extern void LCD_PutGlyph(u8 col, u8 row, u8 idx), LCD_PutGlyphInv(u8 col, u8 row, u8 idx);
extern void Menu_EnergyStat_Back(void), EnergyStat_UpDown(void), Energy_DrawPage(u8 page);

#ifndef __CC_ARM
extern void CE_Pwd_Prefill(void), CE_Pwd_EditKey(void);
#endif
/* password prompt: 4 digits at text columns 11..14, row 4 */
void Menu_Password(void)
{
	u8 row = 4;
	u8 i, j;

	g_menuLast = 3;
	g_menuSel = 0;
	for (i = 0; i <= g_menuLast; i++) {
		g_menu[i].back = Password_Back;
		g_menu[i].ok = Menu_PasswordCheck;
		g_menu[i].up = Password_DigitUp;
		g_menu[i].down = Password_DigitDown;
	}
	for (j = 0; j < 4; j++)
		g_pwdShown[j] = 14;
	for (i = 0; i < 4; i++)
		g_pwdDigits[i] = 10;
#ifndef __CC_ARM
	CE_Pwd_Prefill();   /* Community Edition: show the remembered password (gcc/port/ce_menu.c) */
#endif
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
	u8 row = 4;
	u8 j;

#ifndef __CC_ARM
	CE_Pwd_EditKey();   /* Community Edition: a remembered password on the screen is dropped first */
#endif
	if (g_pwdDigits[g_menuSel] == 10)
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
	u8 row = 4;
	u8 j;

#ifndef __CC_ARM
	CE_Pwd_EditKey();
#endif
	if (g_pwdDigits[g_menuSel] == 10)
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
	u8 i;

	g_menuLast = 4;
	g_sysFlags.inMenu = 0;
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
	g_sysFlags.f2_4 = 1;
}

/* uC/OS-II critical section through the SVC handler: 2 = enter, 3 = exit */
void __svc(0) OS_Svc(int op);

typedef struct {
	u8 b0, b1;
	union {
		u8 byte;
		struct { u8 shown : 1; u8 f1 : 2; u8 blink : 1; u8 f4 : 4; } bit;   /* bit 3: set by Screen_Home */
	} b2;
	u8 b3, b4;
	struct { u8 f0 : 3; u8 serviceHold : 1; u8 f4 : 4; } b5;   /* bit 3: update / service screen: factory passwords only */
	struct { u8 sysInfoPwd : 1; u8 f1 : 7; } b6;
} Flags14b0_t;
extern Flags14b0_t g_stateFlags;   /* 0x100014B0 */
extern u8 g_homeSel;   /* 0x2007C04D */
extern void Home_Back(void), Menu_UpDownWrap(void), Home_Draw(void), Menu_Main(void);   /* 0x3008C */

/* home screen (energy-flow picture); Back -> Menu_Main via Home_Back */
void Screen_Home(void)
{
	if (!(g_stateFlags.b2.byte & 1))
		return;
	g_sysFlags.inMenu = 1;
	g_sysFlags.inHome = 1;
	OS_Svc(2);
	g_uiPeriodicFn = 0;
	OS_Svc(3);
	g_menuLast = 2;
	g_menuSel = 0;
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
	g_stateFlags.b2.bit.blink = 1;
	LCD_Clear();
	Home_Draw();
}

/* draw a list of up to 9 lines per page from a text-table array */
#define MENU_DRAW_LIST(txt) \
	page = g_menuSel / 9; \
	last = (g_menuLast + 1) / 9; \
	i = page * 9; \
	for (row = 0; row < (last != page ? 9 : g_menuLast + 1 - last * 9); row++, i++) \
		Menu_DrawLine(i + 1, row, txt[i][g_language], g_menuSel == i ? 1 : 0)

extern const char *g_txtEventMenu[][10], *g_txtAutoTest[][10];
extern void Menu_DrawLine(u8 n, u8 row, const char *text, u8 sel);
extern void Menu_EventList_Back(void), EventList_Ok(void), EventListMenu_UpDown(void), EventList_Ok2(void);   /* 0x2F8B8 0x2F830 */
extern void AutoTestMenu_Back(void), AutoTest_Begin(void), AutoTestMenu_UpDown(void), AutoTest_Begin2(void);   /* 0x342DC 0x336E8 0x30C04 0x30B58 */
extern void Menu_PfTime(void), Menu_QvTime(void), Menu_Control81S1(void);

/* Event List: Current EventList / history */
void Menu_EventList(void)
{
	u8 i, row, page, last;

	g_menuLast = 1;
	g_sysFlags.inMenu = 0;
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
	u8 i, row, page, last;

	g_sysFlags.inMenu = 0;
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

extern const char *g_txtWorkMode[][10];
extern u8 g_storageMode;
extern void WorkMode_Back(void), WorkMode_ApplyAuto(void), WorkModeMenu_UpDown(void), TouEdit_Open(void);   /* 0x290A0 */
extern void TimingEdit_Open(void), WorkMode_SelectPassive(void), Menu_PeakShaveThresh(void);
extern void CE_TimingMenu_Open(void);
void Menu_WorkMode(void);

/* Work Mode Set: Auto / Time-of-use / Timing / Passive / Peak Shaving, cursor on the current mode */
void Menu_WorkMode(void)
{
	u8 i, row, page, last;

	g_menuLast = 4;
	g_sysFlags.inWorkMode = 1;
	g_menuSel = g_storageMode;
	LCD_Clear();
	g_menu[0].back = WorkMode_Back;
	g_menu[0].ok = WorkMode_ApplyAuto;
	g_menu[0].up = Menu_Nop;
	g_menu[0].down = WorkModeMenu_UpDown;
	g_menu[1].back = WorkMode_Back;
	g_menu[1].ok = TouEdit_Open;
	g_menu[1].down = g_menu[1].up = WorkModeMenu_UpDown;
	g_menu[2].back = WorkMode_Back;
#ifndef __CC_ARM
	g_menu[2].ok = CE_TimingMenu_Open;   /* Community Edition: overview and window editor (gcc/port/ce_menu.c) */
#else
	g_menu[2].ok = TimingEdit_Open;
#endif
	g_menu[2].down = g_menu[2].up = WorkModeMenu_UpDown;
	g_menu[3].back = WorkMode_Back;
	g_menu[3].ok = WorkMode_SelectPassive;
	g_menu[3].down = g_menu[3].up = WorkModeMenu_UpDown;
	g_menu[4].back = WorkMode_Back;
	g_menu[4].ok = Menu_PeakShaveThresh;
	g_menu[4].up = WorkModeMenu_UpDown;
	g_menu[4].down = Menu_Nop;
	g_curScreen = Menu_WorkMode;
	MENU_DRAW_LIST(g_txtWorkMode);
}

/* ---- Menu_Settings (0x301BC): "Enter Setting" list ---- */
extern const char *g_txtSettings[][10];
extern u8 g_countryCode;
extern void Menu_BackToMain2(void), Menu_Settings_OkBattery(void), Menu_ListUpDown(void);   /* 0x31820 */
extern void Settings_OkClearEnergy(void), Menu_ClearEvents(void), Menu_SetCountryLocked(void), Settings_OkCommunication(void);   /* 0x31134 0x310A8 0x33FB0 */
extern void Settings_OkSetCountry(void), Menu_Language(void), Menu_SetTime(void), Settings_OkEpsMode(void);   /* 0x315A8 0x300A0 */
extern void Settings_OkLogicIf(void), Menu_Settings_OkAutoTest(void), Settings_OkWorkMode(void);   /* 0x3146C 0x31664 */
extern void Settings_OkCtpvScale(void), Menu_PasswordCtDir(void), Settings_OkSafetyParams(void), Settings_OkCtCalib(void);   /* 0x3151C 0x30E50 0x32E1C */
extern void Menu_AntiRefluxFromTop(void), Settings_OkMeterCtrl(void), Settings_OkPcc(void);   /* 0x31E5C 0x2FC38 */
void Menu_Settings(void);
extern u8 g_listPage, g_listPageShown;

#define SET_ITEM(t, okfn) \
	g_menu[i].text = (t); \
	g_menu[i].back = Menu_BackToMain2; \
	g_menu[i].ok = okfn; \
	g_menu[i].up = Menu_ListUpDown; \
	g_menu[i++].down = Menu_ListUpDown

void Menu_Settings(void)
{
	u8 i, k, row, page, pages;

	g_sysFlags.inMenu = 0;
	LCD_Clear();
	i = 0;
	g_menu[i].text = g_txtSettings[0][g_language];
	g_menu[i].back = Menu_BackToMain2;
	g_menu[i].ok = Menu_Settings_OkBattery;
#ifndef __CC_ARM
	g_menu[i].up = Menu_ListUpDown;   /* Community Edition: Up on the first line wraps to the last */
#else
	g_menu[i].up = Menu_Nop;
#endif
	g_menu[i++].down = Menu_ListUpDown;
	SET_ITEM(g_txtSettings[1][g_language], Settings_OkClearEnergy);      /* Clear Energy Data */
	SET_ITEM(g_txtSettings[2][g_language], Menu_ClearEvents);      /* Clear Events */
	SET_ITEM(g_txtSettings[3][g_language], Menu_SetCountryLocked);      /* Set Country */
	SET_ITEM(g_txtSettings[4][g_language], Settings_OkCommunication);      /* Set Communication */
	SET_ITEM(g_txtSettings[5][g_language], Settings_OkSetCountry);      /* Function To Set Country */
	SET_ITEM(g_txtSettings[6][g_language], Menu_Language);      /* Set Language */
	SET_ITEM(g_txtSettings[7][g_language], Menu_SetTime);      /* Set Time */
	SET_ITEM(g_txtSettings[8][g_language], Settings_OkEpsMode);      /* Set EPS Mode */
	SET_ITEM(g_txtSettings[9][g_language], Settings_OkLogicIf);      /* Logic interface */
	if (g_countryCode == 1 || g_countryCode == 15 || g_countryCode == 23 || g_countryCode == 32) {
		SET_ITEM(g_txtSettings[10][g_language], Menu_Settings_OkAutoTest);   /* Auto Test (Italy) */
	}
	SET_ITEM(g_txtSettings[11][g_language], Settings_OkWorkMode);     /* Work Mode Set */
	SET_ITEM(g_txtSettings[13][g_language], Settings_OkCtpvScale);     /* CTpv Scale Factor */
	SET_ITEM(g_txtSettings[14][g_language], Menu_PasswordCtDir);     /* CT Direction */
	SET_ITEM(g_txtSettings[12][g_language], Settings_OkSafetyParams);     /* Safety Param. Settings */
	SET_ITEM(g_txtSettings[16][g_language], Settings_OkCtCalib);     /* CT Calibration */
	if (g_countryCode == 2 || g_countryCode == 27) {
		g_menu[i].text = "Anti Reflux";
		g_menu[i].back = Menu_BackToMain2;
		g_menu[i].ok = Menu_AntiRefluxFromTop;
		g_menu[i].up = Menu_ListUpDown;
		g_menu[i++].down = Menu_Nop;
	} else {
		SET_ITEM(g_txtSettings[18][g_language], Settings_OkMeterCtrl);     /* Meter Control */
	}
	SET_ITEM(g_txtSettings[17][g_language], Settings_OkPcc);     /* PCC Limit Scheme Config */
	g_menuLast = i - 1;
	g_curScreen = Menu_Settings;
#ifndef __CC_ARM
	/* Bug of the original, fixed in the Community Edition: the list is drawn here without
	 * noting which page is on the screen. Menu_ListUpDown then compares with the page of an
	 * earlier visit and does not clear the screen on a page change, so line 9 of the first page
	 * stays visible under the eight lines of the second one. */
	g_listPageShown = g_menuSel < 9 ? 0 : 1;
#endif
	page = g_menuSel / 9;
	pages = (g_menuLast + 1) / 9;
	k = page * 9;
	for (row = 0; row < (pages != page ? 9 : g_menuLast + 1 - pages * 9); row++, k++)
		Menu_DrawLine(k + 1, row, g_menu[k].text, g_menuSel == k ? 1 : 0);
}

/* 0x2755C - Up/Down in the Event List menu */
void EventListMenu_UpDown(void)
{
	u8 i, row, page, last;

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

extern Fn_t g_pwdCancelScreen, g_pwdOkScreen;
extern void Msg_InputPassword(void), Menu_Password(void), Menu_MeterCtrl(void);   /* 0x20B58 */

extern void Menu_CtCalibration(void), Menu_ClearProd(void), StartParams_Open(void), Menu_CountryUnlock(void);   /* 0x33020 0x26FC8 */

/* 0x2FC38, 0x30E50, 0x31134, 0x3151C, 0x315A8 */
PWD_GATE(Settings_OkMeterCtrl, Menu_MeterCtrl)
PWD_GATE(Settings_OkCtCalib, Menu_CtCalibration)
PWD_GATE(Settings_OkClearEnergy, Menu_ClearProd)
PWD_GATE(Settings_OkSafetyParams, StartParams_Open)
PWD_GATE(Settings_OkSetCountry, Menu_CountryUnlock)

extern void Menu_StartParams(void), MemFill(u8 *p, u8 v, uint16_t n), Msg_SetOk(void), Msg_SetDisabled(void);
extern int Log_ReadFields4(u8 *buf, const char *path, u8 n);
extern u8 likely_Words_AnyAbove1(const u8 *p);
extern const char k_pathInsulation[];   /* 0x622D1 "/Insulation.txt" */
extern u8 DspParam_Write(u8 id, u8 *buf);

/* 0x27B30 - load the insulation test parameters from /Insulation.txt and send them (DSP 0x38) */
void Insulation_LoadAndSend(void)
{
	u8 i;
	u8 r;
	u8 buf[0x20];
	for (i = 0; i <= g_menuLast; i++)
	{
		g_menu[i].back = Menu_StartParams;
		g_menu[i].ok = Menu_Nop;
		g_menu[i].up = g_menu[i].down = Menu_Nop;
	}
	MemFill(buf, 0, 0x20);
	if (Log_ReadFields4(buf, k_pathInsulation, 4) == 0)
	{
		if (likely_Words_AnyAbove1(buf))
		{
			Msg_SetDisabled();
			return;
		}
		r = DspParam_Write(0x38, buf);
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
extern const char k_pathSafetyStart[];   /* 0x622A0 "/Insulation.txt" */
extern u8 SafetyStart_Check(const u8 *p);   /* 0x1C01C */
void SafetyStart_LoadAndSend(void)
{
	u8 i;
	u8 r;
	u8 buf[0x20];
	for (i = 0; i <= g_menuLast; i++)
	{
		g_menu[i].back = Menu_StartParams;
		g_menu[i].ok = Menu_Nop;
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
		r = DspParam_Write(0x30, buf);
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
extern const char k_pathSafetyFreq[];   /* 0x622C1 "/Insulation.txt" */
extern u8 SafetyFreq_Check(const u8 *p);   /* 0x1C0A4 */
void SafetyFreq_LoadAndSend(void)
{
	u8 i;
	u8 r;
	u8 buf[0x20];
	for (i = 0; i <= g_menuLast; i++)
	{
		g_menu[i].back = Menu_StartParams;
		g_menu[i].ok = Menu_Nop;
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
		r = DspParam_Write(0x32, buf);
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
extern const char k_pathSafetyVolt[];   /* 0x622B1 "/Insulation.txt" */
extern u8 SafetyVolt_Check(const u8 *p);   /* 0x1C12C */
void SafetyVolt_LoadAndSend(void)
{
	u8 i;
	u8 r;
	u8 buf[0x20];
	for (i = 0; i <= g_menuLast; i++)
	{
		g_menu[i].back = Menu_StartParams;
		g_menu[i].ok = Menu_Nop;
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
		r = DspParam_Write(0x31, buf);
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
	u8 i, row, page, last;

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
	MENU_DRAW_LIST(g_txtWorkMode);
}

/* 0x2F670: clone of EventListMenu_UpDown (tools/clonegen.py) */
extern const char *g_txtEpsMode[][10], *g_txtAutoTest[][10];   /* 0x2007DB10 */
void TwoLineMenu_UpDown(void)
{
	u8 i, row, page, last;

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
	u8 i, row, page, last;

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
extern const char *g_txtMainMenu[][10], *g_txtAutoTest[][10];
#ifndef __CC_ARM
extern void CE_MainMenu_UpDown(void);
#endif
void MainMenu_UpDown(void)
{
	u8 i, row, page, last;

#ifndef __CC_ARM
	/* Community Edition: six lines, Up/Down wrap around (gcc/port/ce_menu.c) */
	CE_MainMenu_UpDown();
	return;
#endif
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
	MENU_DRAW_LIST(g_txtMainMenu);
}

extern u8 g_accessLevel;
extern void Menu_BatteryParamList(void), maybe_Menu_BatteryParamListFull(void);

/* 0x29F88 - Back to the installer or the user settings list */
void Menu_BackToSettingsList(void)
{
	NAV_POP_SEL();
	if (g_accessLevel == ACCESS_USER)
		Menu_BatteryParamList();
	else
		maybe_Menu_BatteryParamListFull();
}

extern void maybe_NumEdit_StepCodes(u8 col, u8 row, u8 mode, const char *unit);
extern void LCD_DrawTextAligned(u8 mode, u8 col, u8 row, const char *s, u8 inv);
extern const char *g_txtCountries[];   /* 0x2007D660 country names */

/* 0x26170 - Up in the country list */
void CountryList_Up(void)
{
	u8 row = 3;
	maybe_NumEdit_StepCodes(12, row + 1, 1, "");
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
		maybe_Menu_BatteryParamListFull();
}

/* 0x2A70C: clone of Menu_BackToSettingsList (tools/clonegen.py) */
void BatDischargeDepth_Back(void)
{
	NAV_POP_SEL();
	if (g_accessLevel == ACCESS_USER)
		Menu_BatteryParamList();
	else
		maybe_Menu_BatteryParamListFull();
}

/* 0x2B088: clone of Menu_BackToSettingsList (tools/clonegen.py) */
void BatBrand_Back(void)
{
	NAV_POP_SEL();
	if (g_accessLevel == ACCESS_USER)
		Menu_BatteryParamList();
	else
		maybe_Menu_BatteryParamListFull();
}

/* 0x261D0 - Down in the country list */
void CountryList_Down(void)
{
	u8 row = 3;
	maybe_NumEdit_StepCodes(12, row + 1, 0, "");
	LCD_DrawText(0, row, "                           ", 0);
	LCD_DrawTextAligned(ALIGN_CENTER, 0, row, g_txtCountries[g_numEdit.value], 0);
}

extern u8 g_countryCode;
extern void Menu_BackToSettings2(void), Country_ApplyCode(void);   /* 0x338B8 */

/* 0x337D8 - Set Country: list of country names 0..0x81 */
void Menu_SetCountry(void)
{
	u8 i, row;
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
	g_numEdit.max = 0x81;
	g_numEdit.min = 0;
	g_numEdit.dec = 0;
	g_numEdit.value = g_countryCode;
	NumEdit_Step(12, row + 1, 4, "");
	LCD_DrawText(0, row, "                           ", 0);
	LCD_DrawTextAligned(ALIGN_CENTER, 0, row, g_txtCountries[g_numEdit.value], 0);
}
extern u8 g_ctrl81S1;
extern const char *g_txt81S1[][10];   /* 0x2007CB98 "Enable 81.S1" / "Disable 81.S1" */
extern void Control81S1_Back(void), Control81S1_Apply(void), Ctrl81S1_UpDown(void);   /* 0x308D8 */

/* 0x2EBA8 - Control 81.S1: Enable / Disable */
void Menu_Control81S1(void)
{
	u8 i, row, page, last;
	NAV_PUSH_SEL();
	g_menuLast = 1;
	g_menuSel = 0;
	g_ctrl81S1 = 0x0F;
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
	u8 i, row, page, last;
	switch (g_key)
	{
	case KEY_UP:
		if (g_menuSel == 1)
		{
			g_menuSel = 0;
			g_ctrl81S1 = 0x0F;
		}
#ifndef __CC_ARM
		else                              /* Community Edition: wrap around */
		{
			g_menuSel = 1;
			g_ctrl81S1 = 0x0A;
		}
#endif
		break;
	case KEY_DOWN:
		if (g_menuSel == 0)
		{
			g_menuSel = 1;
			g_ctrl81S1 = 0x0A;
		}
#ifndef __CC_ARM
		else
		{
			g_menuSel = 0;
			g_ctrl81S1 = 0x0F;
		}
#endif
		break;
	default:
		break;
	}
	LCD_Clear();
	MENU_DRAW_LIST(g_txt81S1);
}
extern u8 g_listPage, g_listPageShown;   /* 0x2007C2F0 0x2007C2F1 list page now / last drawn */

/* 0x340D8 - Up/Down in a g_menu[].text list (clears the screen when the page changes) */
void Menu_ListUpDown(void)
{
	u8 k, row, page, pages;
	switch (g_key)
	{
	case KEY_UP:
		if (g_menuSel > 0)
			g_menuSel--;
#ifndef __CC_ARM
		else
			g_menuSel = g_menuLast;   /* Community Edition: wrap around */
#endif
		break;
	case KEY_DOWN:
		if (g_menuSel < g_menuLast)
			g_menuSel++;
#ifndef __CC_ARM
		else
			g_menuSel = 0;
#endif
		break;
	default:
		break;
	}
	if (g_menuSel < 9)
		g_listPage = 0;
	else
		g_listPage = 1;
	if (g_listPage != g_listPageShown)
		LCD_Clear();
	g_listPageShown = g_listPage;
	page = g_menuSel / 9;
	pages = (g_menuLast + 1) / 9;
	k = page * 9;
	for (row = 0; row < (pages != page ? 9 : g_menuLast + 1 - pages * 9); row++, k++)
		Menu_DrawLine(k + 1, row, g_menu[k].text, g_menuSel == k ? 1 : 0);
}
extern u8 g_qvTimeGlyphs[], g_digitEdit2[], g_pfTimeGlyphs[4], g_digitEdit[4];   /* 0x2007C232 0x2007C22C */
extern void LCD_PutGlyph(u8 col, u8 row, u8 idx);
extern void QvTime_Back(void), QvTime_Apply(void), QvTime_DigitUp(void), QvTime_DigitDown(void);   /* 0x32FF0 */
extern void PfTime_Back(void), PfTime_Apply(void), PfTime_DigitUp(void), PfTime_DigitDown(void);   /* 0x32D54 */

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
	u8 i;
	NAV_PUSH_SEL();
	g_menuLast = 1;
	g_menuSel = 0;
	DIGIT_KEYS(QvTime_Back, QvTime_Apply, QvTime_DigitUp, QvTime_DigitDown)
	LCD_Clear();
	g_qvTimeGlyphs[0] = 14;
	g_qvTimeGlyphs[1] = 14;
	g_digitEdit2[0] = 10;
	g_digitEdit2[1] = 10;
	LCD_PutGlyph(0, 2, 0x24);
	LCD_PutGlyph(1, 2, 0x30);
	LCD_PutGlyph(2, 2, 0x3F);
	LCD_PutGlyph(3, 2, 0x0C);
	LCD_PutGlyph(4, 2, 0x0D);
	LCD_PutGlyph(5, 2, g_qvTimeGlyphs[0]);
	LCD_PutGlyph(6, 2, g_qvTimeGlyphs[1]);
	LCD_PutGlyph(7, 2, 0x0D);
	LCD_PutGlyph(8, 2, 0x3E);
	LCD_PutGlyph(9, 2, 0x0D);
	LCD_PutGlyph(10, 2, 0x0D);
	LCD_PutGlyph(11, 2, 0x0D);
	LCD_PutGlyph(12, 2, 0x0D);
	LCD_PutGlyph(13, 2, 0x0D);
	LCD_PutGlyph(14, 2, 0x0D);
	LCD_PutGlyph(15, 2, 0x0D);
}

/* 0x32BF4 - PF Time Setting: four digits "d.ddd s" */
void Menu_PfTime(void)
{
	u8 i;
	NAV_PUSH_SEL();
	g_menuLast = 3;
	g_menuSel = 0;
	DIGIT_KEYS(PfTime_Back, PfTime_Apply, PfTime_DigitUp, PfTime_DigitDown)
	LCD_Clear();
	g_pfTimeGlyphs[0] = 14;
	g_pfTimeGlyphs[1] = 14;
	g_pfTimeGlyphs[2] = 14;
	g_pfTimeGlyphs[3] = 14;
	g_digitEdit[0] = 10;
	g_digitEdit[1] = 10;
	g_digitEdit[2] = 10;
	g_digitEdit[3] = 10;
	LCD_PutGlyph(0, 2, 0x24);
	LCD_PutGlyph(1, 2, 0x30);
	LCD_PutGlyph(2, 2, 0x3F);
	LCD_PutGlyph(3, 2, 0x0C);
	LCD_PutGlyph(4, 2, 0x0D);
	LCD_PutGlyph(5, 2, g_pfTimeGlyphs[0]);
	LCD_PutGlyph(6, 2, 0x0A);
	LCD_PutGlyph(7, 2, g_pfTimeGlyphs[1]);
	LCD_PutGlyph(8, 2, g_pfTimeGlyphs[2]);
	LCD_PutGlyph(9, 2, g_pfTimeGlyphs[3]);
	LCD_PutGlyph(10, 2, 0x3E);
	LCD_PutGlyph(11, 2, 0x0D);
	LCD_PutGlyph(12, 2, 0x0D);
	LCD_PutGlyph(13, 2, 0x0D);
	LCD_PutGlyph(14, 2, 0x0D);
	LCD_PutGlyph(15, 2, 0x0D);
}

/* 0x28FE0 - Up/Down in a g_menu[].text list (no page-change clear) */
void TextList_UpDown(void)
{
	u8 k, row, page, pages;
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
	page = g_menuSel / 9;
	pages = (g_menuLast + 1) / 9;
	k = page * 9;
	for (row = 0; row < (pages != page ? 9 : g_menuLast + 1 - pages * 9); row++, k++)
		Menu_DrawLine(k + 1, row, g_menu[k].text, g_menuSel == k ? 1 : 0);
}
extern void Menu_AntiReflux(void);

/* 0x30908 - push the screen, then Menu_AntiReflux from the first line */
void Menu_AntiRefluxFromTop(void)
{
	NAV_PUSH_SEL();
	NAV_PUSH_SCR(g_curScreen);
	g_menuSel = 0;
	Menu_AntiReflux();
}
/* 0x31E5C: clone of Menu_AntiRefluxFromTop (tools/clonegen.py) */
extern void Menu_Pcc(void);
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
	u8 k, row, page, pages;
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
	page = g_menuSel / 9;
	pages = (g_menuLast + 1) / 9;
	k = page * 9;
	for (row = 0; row < (pages != page ? 9 : g_menuLast + 1 - pages * 9); row++, k++)
		Menu_DrawLine(k + 1, row, g_menu[k].text, g_menuSel == k ? 1 : 0);
}

/* 0x2791C - Up/Down in a g_menu[].text list, clearing the screen at a page edge */
void TextList_UpDownClear(void)
{
	u8 k, row, page, pages;
	switch (g_key)
	{
	case KEY_UP:
		if (g_menuSel > 0)
		{
			if (g_menuSel % 9 == 0)
				LCD_Clear();
			g_menuSel--;
		}
		CE_WRAP_TO_LAST
		break;
	case KEY_DOWN:
		if (g_menuSel < g_menuLast)
		{
			if (g_menuSel % 9 == 8)
				LCD_Clear();
			g_menuSel++;
		}
		CE_WRAP_TO_FIRST
		break;
	default:
		break;
	}
	page = g_menuSel / 9;
	pages = (g_menuLast + 1) / 9;
	k = page * 9;
	for (row = 0; row < (pages != page ? 9 : g_menuLast + 1 - pages * 9); row++, k++)
		Menu_DrawLine(k + 1, row, g_menu[k].text, g_menuSel == k ? 1 : 0);
}
extern void ArmUpdate_Start(void), Menu_StartBmsUpdate(void);   /* 0x272C8 */
#ifndef __CC_ARM
extern void CE_Update_Start(void);
#endif
extern const char *g_txtUpdate[][10];   /* 0x2007C788 "Update(PCS)", "Update(BMS)" */

/* 0x27440 - Update menu: Update(PCS) / Update(BMS) */
void Menu_Update(void)
{
	u8 j, i, row, page, last;
	g_menuLast = 1;
	g_menuSel = 0;
	LCD_Clear();
	g_menu[0].text = g_txtUpdate[0][g_language];
#ifndef __CC_ARM
	g_menu[0].ok = CE_Update_Start;   /* Community Edition: may ask first whether the DSP update is needed (gcc/port/ce_menu.c) */
#else
	g_menu[0].ok = ArmUpdate_Start;
#endif
	g_menu[1].text = g_txtUpdate[1][g_language];
	g_menu[1].ok = Menu_StartBmsUpdate;
	g_curScreen = Menu_Update;
	for (j = 0; j <= g_menuLast; j++)
	{
		g_menu[j].back = Menu_Back;
		g_menu[j].down = g_menu[j].up = TextList_UpDownClear;
	}
	MENU_DRAW_LIST(g_txtUpdate);
#ifndef __CC_ARM
	/* Community Edition: "PCS" (power conversion system) is the inverter itself; say so. Only
	 * where the English text is shown (languages 1 and 4..9 share it); Chinese, Italian and
	 * German keep the vendor's text. The list handlers redraw from g_menu[].text. */
	if (g_txtUpdate[0][g_language] == g_txtUpdate[0][1])
	{
		g_menu[0].text = "Update(This Inverter)";
		Menu_DrawLine(1, 0, g_menu[0].text, g_menuSel == 0 ? 1 : 0);
	}
#endif
}
extern const char *g_txtAntiReflux[][10];   /* 0x2007CD50 anti-reflux menu: [0..3] items, [4] "Meter Control" */
extern void Settings_OkMeterCtrl(void), Menu_AntiRefluxCtrl(void), Menu_RefluxPower(void);   /* 0x2FC38 */
extern void Menu_HardAntiRefluxCtrl(void), Menu_HardRefluxPower(void);

/* 0x29CF0 - Anti-reflux menu */
void Menu_AntiReflux(void)
{
	u8 i, k, row, page, pages;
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
	page = g_menuSel / 9;
	pages = (g_menuLast + 1) / 9;
	k = page * 9;
	for (row = 0; row < (pages != page ? 9 : g_menuLast + 1 - pages * 9); row++, k++)
		Menu_DrawLine(k + 1, row, g_menu[k].text, g_menuSel == k ? 1 : 0);
}
extern const char *g_txtLanguages[];   /* 0x2007E128 language names */

/* 0x2E9A8 - language list Up/Down */
void LanguageList_UpDown(void)
{
	u8 k, row, page, pages;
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
	page = g_menuSel / 9;
	pages = (g_menuLast + 1) / 9;
	k = page * 9;
	for (row = 0; row < (pages != page ? 9 : g_menuLast + 1 - pages * 9); row++, k++)
		Menu_DrawLine(k + 1, row, g_txtLanguages[k], g_menuSel == k ? 1 : 0);
}

extern u8 g_dateGlyphs[16];   /* 0x2007F0E8 date glyph line */
extern u8 g_eventRecs[];     /* 0x10000FCC record buffer (BCD date) */
extern uint16_t EventRec_Offset(u8 idx);   /* 0x1B8B4 */

/* 0x2FA68 - glyphs "20yy-mm-dd hh:mm" of record idx */
void Record_DrawTime(u8 idx)
{
	g_dateGlyphs[0] = 2;
	g_dateGlyphs[1] = 0;
	g_dateGlyphs[2] = g_eventRecs[EventRec_Offset(idx) + 1] >> 4;
	g_dateGlyphs[3] = g_eventRecs[EventRec_Offset(idx) + 1] & 0x0F;
	g_dateGlyphs[4] = 11;
	g_dateGlyphs[5] = g_eventRecs[EventRec_Offset(idx) + 2] >> 4;
	g_dateGlyphs[6] = g_eventRecs[EventRec_Offset(idx) + 2] & 0x0F;
	g_dateGlyphs[7] = 11;
	g_dateGlyphs[8] = g_eventRecs[EventRec_Offset(idx) + 3] >> 4;
	g_dateGlyphs[9] = g_eventRecs[EventRec_Offset(idx) + 3] & 0x0F;
	g_dateGlyphs[10] = 13;
	g_dateGlyphs[11] = g_eventRecs[EventRec_Offset(idx) + 5] >> 4;
	g_dateGlyphs[12] = g_eventRecs[EventRec_Offset(idx) + 5] & 0x0F;
	g_dateGlyphs[13] = 12;
	g_dateGlyphs[14] = g_eventRecs[EventRec_Offset(idx) + 6] >> 4;
	g_dateGlyphs[15] = g_eventRecs[EventRec_Offset(idx) + 6] & 0x0F;
}
extern const char *g_txtStartParams[][10];   /* 0x2007D368 "Set START Parameters", ... */
extern void StartParams_Back(void), SafetyStart_LoadAndSend(void), StartParams_UpDown(void), SafetyVolt_LoadAndSend(void);   /* 0x28C6C 0x28DA4 0x33044 */
extern void SafetyFreq_LoadAndSend(void), Insulation_LoadAndSend(void);   /* 0x28D08 */

/* 0x2FCC4 - start parameters menu */
void Menu_StartParams(void)
{
	u8 i, row, page, last;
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
	u8 i, row, page, last;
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
extern u8 g_textListPage, g_textListPageShown;   /* 0x2007C2EE 0x2007C2EF */

/* 0x2FE9C - Up/Down in a g_menu[].text list (clears the screen when the page changes) */
void TextList_UpDownPage(void)
{
	u8 k, row = 3, page, pages;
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
	if (g_menuSel < 9)
		g_textListPage = 0;
	else
		g_textListPage = 1;
	if (g_textListPage != g_textListPageShown)
		LCD_Clear();
	g_textListPageShown = g_textListPage;
	page = g_menuSel / 9;
	pages = (g_menuLast + 1) / 9;
	k = page * 9;
	for (row = 0; row < (pages != page ? 9 : g_menuLast + 1 - pages * 9); row++, k++)
		Menu_DrawLine(k + 1, row, g_menu[k].text, g_menuSel == k ? 1 : 0);
}
extern const char *g_txtEpsMode[][10];   /* 0x2007DB10 */
extern void TwoLineSettings_Back(void), EpsModeCtrl_Open(void), TwoLineMenu_UpDown(void), TwoLineSettings_OkEpsChangeover(void);   /* 0x2F670 0x312F4 0x3143C 0x31204 */

/* 0x300D8 - two-line settings menu */
void Menu_TwoLineSettings(void)
{
	u8 i, row, page, last;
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
	if (g_digitEdit2[g_menuSel] == 10)
		g_digitEdit2[g_menuSel] = 0;
	else if (g_digitEdit2[g_menuSel] > 0)
		g_digitEdit2[g_menuSel]--;
	g_qvTimeGlyphs[g_menuSel] = g_digitEdit2[g_menuSel];
	LCD_PutGlyph(0, 2, 0x24);
	LCD_PutGlyph(1, 2, 0x30);
	LCD_PutGlyph(2, 2, 0x3F);
	LCD_PutGlyph(3, 2, 0x0C);
	LCD_PutGlyph(4, 2, 0x0D);
	LCD_PutGlyph(5, 2, g_qvTimeGlyphs[0]);
	LCD_PutGlyph(6, 2, g_qvTimeGlyphs[1]);
	LCD_PutGlyph(7, 2, 0x0D);
	LCD_PutGlyph(8, 2, 0x3E);
	LCD_PutGlyph(9, 2, 0x0D);
	LCD_PutGlyph(10, 2, 0x0D);
	LCD_PutGlyph(11, 2, 0x0D);
	LCD_PutGlyph(12, 2, 0x0D);
	LCD_PutGlyph(13, 2, 0x0D);
	LCD_PutGlyph(14, 2, 0x0D);
	LCD_PutGlyph(15, 2, 0x0D);
}


#define PF_TIME_DRAW() \
	LCD_PutGlyph(0, 2, 0x24); \
	LCD_PutGlyph(1, 2, 0x30); \
	LCD_PutGlyph(2, 2, 0x3F); \
	LCD_PutGlyph(3, 2, 0x0C); \
	LCD_PutGlyph(4, 2, 0x0D); \
	LCD_PutGlyph(5, 2, g_pfTimeGlyphs[0]); \
	LCD_PutGlyph(6, 2, 0x0A); \
	LCD_PutGlyph(7, 2, g_pfTimeGlyphs[1]); \
	LCD_PutGlyph(8, 2, g_pfTimeGlyphs[2]); \
	LCD_PutGlyph(9, 2, g_pfTimeGlyphs[3]); \
	LCD_PutGlyph(10, 2, 0x3E); \
	LCD_PutGlyph(11, 2, 0x0D); \
	LCD_PutGlyph(12, 2, 0x0D); \
	LCD_PutGlyph(13, 2, 0x0D); \
	LCD_PutGlyph(14, 2, 0x0D); \
	LCD_PutGlyph(15, 2, 0x0D)

#define QV_TIME_DRAW() \
	LCD_PutGlyph(0, 2, 0x24); \
	LCD_PutGlyph(1, 2, 0x30); \
	LCD_PutGlyph(2, 2, 0x3F); \
	LCD_PutGlyph(3, 2, 0x0C); \
	LCD_PutGlyph(4, 2, 0x0D); \
	LCD_PutGlyph(5, 2, g_qvTimeGlyphs[0]); \
	LCD_PutGlyph(6, 2, g_qvTimeGlyphs[1]); \
	LCD_PutGlyph(7, 2, 0x0D); \
	LCD_PutGlyph(8, 2, 0x3E); \
	LCD_PutGlyph(9, 2, 0x0D); \
	LCD_PutGlyph(10, 2, 0x0D); \
	LCD_PutGlyph(11, 2, 0x0D); \
	LCD_PutGlyph(12, 2, 0x0D); \
	LCD_PutGlyph(13, 2, 0x0D); \
	LCD_PutGlyph(14, 2, 0x0D); \
	LCD_PutGlyph(15, 2, 0x0D)

/* 0x282F8 - PF Time digit Down: blank -> 0, else count down to 0; redraw "d.ddd" */
void PfTime_DigitDown(void)
{
	if (g_digitEdit[g_menuSel] == 10)
		g_digitEdit[g_menuSel] = 0;
	else if (g_digitEdit[g_menuSel] > 0)
		g_digitEdit[g_menuSel]--;
	g_pfTimeGlyphs[g_menuSel] = g_digitEdit[g_menuSel];
	PF_TIME_DRAW();
}

/* 0x283F4 - PF Time digit Up: the first digit is 0 or 1 and with 1 the rest stay 0 (max 1.000) */
void PfTime_DigitUp(void)
{
	if (g_digitEdit[g_menuSel] == 10)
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
	if (g_digitEdit2[g_menuSel] == 10)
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

extern u8 g_password3[4], g_password2[4], g_userPassword[4];
extern int MemCmp(const void *a, const void *b, unsigned n);
extern void Msg_PasswordLine(void);   /* 0x20EB4 */

/* 0x2C9D0 - OK on the password prompt: next digit, or after the 4th compare with the passwords
 * (level 3 / 2 / user 1; only 3 and 2 in the factory / service states) */
void Menu_PasswordCheck(void)
{
	u8 j;
	int bad;
	u8 row;

	if (g_pwdShown[g_menuSel] == 14)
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
			g_pwdOkScreen();
		}
	}
}
