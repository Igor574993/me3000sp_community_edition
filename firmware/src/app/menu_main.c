/* Main menu item handlers (0x2F7EC..0x2F9EB): OK pushes the selected line and opens the item's
 * screen; Back returns to Menu_Main. */
#include "menu.h"

extern void Menu_Main(void);
extern void Menu_EnergyStat(void);
extern void Menu_EventList(void);
extern void Menu_SystemInfo(void);
extern void Menu_Settings(void);
extern void EventPage_Open(void);
extern void EventPage_Open2(void);   /* 0x2F9EC */
extern void Menu_PasswordUpdate(void);

/* Back from Energy Statistic */
void Menu_EnergyStat_Back(void)
{
	g_sysFlags.f2_4 = 0;
	NAV_POP_SEL();
	LCD_Clear();
	Menu_Main();
}

void EventList_Ok(void)
{
	EventPage_Open();
}

/* item 4: Energy Statistic */
void Menu_Main_OkEnergyStat(void)
{
	g_sysFlags.inMenu = 0;
	NAV_PUSH_SEL();
	g_menuSel = 0;
	Menu_EnergyStat();
}

/* item 1: Event List */
void Menu_Main_OkEventList(void)
{
	NAV_PUSH_SEL();
	g_menuSel = 0;
	Menu_EventList();
}

void EventList_Ok2(void)
{
	EventPage_Open2();
}

/* item 3: Software Update (via the password screen) */
void Menu_Main_OkUpdate(void)
{
	g_sysFlags.inMenu = 0;
	NAV_PUSH_SEL();
	NAV_PUSH_SCR(Menu_Main);
	Menu_PasswordUpdate();
}

/* item 0: Enter Setting */
void Menu_Main_OkSettings(void)
{
	g_sysFlags.inMenu = 0;
	NAV_PUSH_SEL();
	g_menuSel = 0;
	Menu_Settings();
}

/* item 2: System Information */
void Menu_Main_OkSystemInfo(void)
{
	g_sysFlags.inMenu = 0;
	NAV_PUSH_SEL();
	g_menuSel = 0;
	Menu_SystemInfo();
}

/* Back from Event List */
void Menu_EventList_Back(void)
{
	NAV_POP_SEL();
	Menu_Main();
}

#include "menu.h"
void Menu_Main_OkSettings(void);
void Menu_Main_OkEventList(void);
void Menu_Main_OkSystemInfo(void);
void Menu_Main_OkUpdate(void);
void Menu_Main_OkEnergyStat(void);

/* ---- Menu_Main (0x2EA64) ---- */
typedef struct {
	uint8_t b[5];
	uint8_t f5_0 : 3;
	uint8_t serviceHold : 1; /* +5 bit 3: update / service screen (see ee_misc.c, g_stateFlags) */
	uint8_t f5_4 : 4;
} Flags14b0_t;
extern Flags14b0_t g_stateFlags;   /* 0x100014B0 */
extern const char *g_txtMainMenu[][10];   /* 0x2007CAD0 */
extern uint8_t g_language;
extern void Screen_Home(void);
extern void MainMenu_UpDown(void);   /* 0x343AC */
extern void Menu_DrawLine(uint8_t n, uint8_t row, const char *text, uint8_t sel);
#ifndef __CC_ARM
extern void CE_MainMenu_Extend(void), CE_MainMenu_Draw(void);
#endif

/* NOT 1:1 (Menu_Main): 3 bytes: the g_stateFlags +5 bit-3 clear is bic r0 / ldr r1 / strb r0,[r1] instead of bic r1 / ldr r0 / strb r1,[r0] (same value to the same byte; r0 and r1 are overwritten before they are read again - tools/deadregs.py SAFE) */
void Menu_Main(void)
{
	uint8_t i, row, page, last;

	g_sysFlags.inMenu = 0;
	g_sysFlags.inHome = 0;
	g_stateFlags.serviceHold = 0;
	g_menuLast = 4;
	g_menu[0].back = Screen_Home;
	g_menu[0].ok = Menu_Main_OkSettings;
	g_menu[0].up = Menu_Nop;
	g_menu[0].down = MainMenu_UpDown;
	g_menu[1].back = Screen_Home;
	g_menu[1].ok = Menu_Main_OkEventList;
	g_menu[1].down = g_menu[1].up = MainMenu_UpDown;
	g_menu[2].back = Screen_Home;
	g_menu[2].ok = Menu_Main_OkSystemInfo;
	g_menu[2].down = g_menu[2].up = MainMenu_UpDown;
	g_menu[3].back = Screen_Home;
	g_menu[3].ok = Menu_Main_OkUpdate;
	g_menu[3].down = g_menu[3].up = MainMenu_UpDown;
	g_menu[4].back = Screen_Home;
	g_menu[4].ok = Menu_Main_OkEnergyStat;
	g_menu[4].up = MainMenu_UpDown;
	g_menu[4].down = Menu_Nop;
#ifndef __CC_ARM
	/* Community Edition: sixth line "Community Extras", Up/Down wrap around (gcc/port/ce_menu.c) */
	CE_MainMenu_Extend();
	LCD_Clear();
	CE_MainMenu_Draw();
	(void)i; (void)row; (void)page; (void)last;
#else
	LCD_Clear();
	page = g_menuSel / 9;
	last = (g_menuLast + 1) / 9;
	i = page * 9;
	for (row = 0; row < (last != page ? 9 : g_menuLast + 1 - last * 9); row++, i++)
		Menu_DrawLine(i + 1, row, g_txtMainMenu[i][g_language], g_menuSel == i ? 1 : 0);
#endif
}

/* 0x294DC: clone of Menu_EventList_Back (tools/clonegen.py) */
extern void maybe_Menu_BatteryParamListFull(void);
void ForceChargeTime_Back2(void)
{
	NAV_POP_SEL();
	maybe_Menu_BatteryParamListFull();
}

/* 0x2A844: clone of Menu_EventList_Back (tools/clonegen.py) */
void BatMaxDischargeA_Back(void)
{
	NAV_POP_SEL();
	maybe_Menu_BatteryParamListFull();
}

/* 0x2A96C: clone of Menu_EventList_Back (tools/clonegen.py) */
void BatOverVProt_Back(void)
{
	NAV_POP_SEL();
	maybe_Menu_BatteryParamListFull();
}

/* 0x2AA90: clone of Menu_EventList_Back (tools/clonegen.py) */
void BatMaxChargeA_Back(void)
{
	NAV_POP_SEL();
	maybe_Menu_BatteryParamListFull();
}

/* 0x2ABD4: clone of Menu_EventList_Back (tools/clonegen.py) */
void BatMaxChargeV_Back(void)
{
	NAV_POP_SEL();
	maybe_Menu_BatteryParamListFull();
}

/* 0x2AD88: clone of Menu_EventList_Back (tools/clonegen.py) */
void BatMinDischargeV_Back(void)
{
	NAV_POP_SEL();
	maybe_Menu_BatteryParamListFull();
}

/* 0x2AF0C: clone of Menu_EventList_Back (tools/clonegen.py) */
void BatLowVProt_Back(void)
{
	NAV_POP_SEL();
	maybe_Menu_BatteryParamListFull();
}

/* 0x2B1DC: clone of Menu_EventList_Back (tools/clonegen.py) */
void BatEmptyV_Back(void)
{
	NAV_POP_SEL();
	maybe_Menu_BatteryParamListFull();
}

/* 0x2B31C: clone of Menu_EventList_Back (tools/clonegen.py) */
void BatFullV_Back(void)
{
	NAV_POP_SEL();
	maybe_Menu_BatteryParamListFull();
}

/* 0x308D8: clone of Menu_EventList_Back (tools/clonegen.py) */
extern void Menu_AutoTest(void);
void Control81S1_Back(void)
{
	NAV_POP_SEL();
	Menu_AutoTest();
}

/* 0x31104: clone of Menu_EventList_Back (tools/clonegen.py) */
void ClearEvents_Back(void)
{
	NAV_POP_SEL();
	Menu_Settings();
}

/* 0x312F4: clone of Menu_Main_OkEnergyStat (tools/clonegen.py) */
extern void Menu_EpsChangeoverTime(void);
void TwoLineSettings_OkEpsChangeover(void)
{
	g_sysFlags.inMenu = 0;
	NAV_PUSH_SEL();
	g_menuSel = 0;
	Menu_EpsChangeoverTime();
}

/* 0x3140C: clone of Menu_EventList_Back (tools/clonegen.py) */
extern void Menu_TwoLineSettings(void);
void EpsChangeover_Back(void)
{
	NAV_POP_SEL();
	Menu_TwoLineSettings();
}

/* 0x3143C: clone of Menu_EventList_Back (tools/clonegen.py) */
void TwoLineSettings_Back(void)
{
	NAV_POP_SEL();
	Menu_Settings();
}

/* 0x314EC: clone of Menu_EventList_Back (tools/clonegen.py) */
void LogicIf_Back(void)
{
	NAV_POP_SEL();
	Menu_Settings();
}

/* 0x31634: clone of Menu_EventList_Back (tools/clonegen.py) */
void CountryUnlock_Back(void)
{
	NAV_POP_SEL();
	Menu_Settings();
}

/* 0x31820: clone of Menu_EventList_Back (tools/clonegen.py) */
void Menu_BackToMain2(void)
{
	NAV_POP_SEL();
	Menu_Main();
}

/* 0x32D54: clone of Menu_EventList_Back (tools/clonegen.py) */
void PfTime_Back(void)
{
	NAV_POP_SEL();
	Menu_AutoTest();
}

/* 0x32FF0: clone of Menu_EventList_Back (tools/clonegen.py) */
void QvTime_Back(void)
{
	NAV_POP_SEL();
	Menu_AutoTest();
}

/* 0x33044: clone of Menu_EventList_Back (tools/clonegen.py) */
void StartParams_Back(void)
{
	NAV_POP_SEL();
	Menu_Settings();
}

/* 0x331B0: clone of Menu_EventList_Back (tools/clonegen.py) */
void SetTime_Back(void)
{
	NAV_POP_SEL();
	Menu_Settings();
}

/* 0x336E8: clone of Menu_EventList_Back (tools/clonegen.py) */
void AutoTestMenu_Back(void)
{
	NAV_POP_SEL();
	Menu_Settings();
}

/* 0x338B8: clone of Menu_EventList_Back (tools/clonegen.py) */
void Menu_BackToSettings2(void)
{
	NAV_POP_SEL();
	Menu_Settings();
}

/* 0x33A0C: clone of Menu_EventList_Back (tools/clonegen.py) */
void Language_Back(void)
{
	NAV_POP_SEL();
	Menu_Settings();
}

/* 0x33BBC: clone of Menu_EventList_Back (tools/clonegen.py) */
extern void Menu_Communication(void);
void Menu_Communication_Back(void)
{
	NAV_POP_SEL();
	Menu_Communication();
}

/* 0x33FE8: clone of Menu_EventList_Back (tools/clonegen.py) */
void Communication_Back(void)
{
	NAV_POP_SEL();
	Menu_Settings();
}
