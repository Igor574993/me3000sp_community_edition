/* Main menu item handlers (0x2F7EC..0x2F9EB): OK pushes the selected line and opens the item's
 * screen; Back returns to Menu_Main. */
#include "menu.h"
#include "me3k/autotest.h"
#include "me3k/ce.h"
#include "me3k/ui.h"
#include "me3k/settings.h"
#include "me3k/state_flags.h"


/* Back from Energy Statistic */
void Menu_EnergyStat_Back(void)
{
	SYSF_B2_SET(SYSF_B2_ENERGY_PAGE, 0);   /* CE_MODIFIED: locked */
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
	SYSF_B2_SET(SYSF_B2_LIVE_SCREEN, 0);   /* CE_MODIFIED: locked */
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
	SYSF_B2_SET(SYSF_B2_LIVE_SCREEN, 0);   /* CE_MODIFIED: locked */
	NAV_PUSH_SEL();
	NAV_PUSH_SCR(Menu_Main);
	Menu_PasswordUpdate();
}

/* item 0: Enter Setting */
void Menu_Main_OkSettings(void)
{
	SYSF_B2_SET(SYSF_B2_LIVE_SCREEN, 0);   /* CE_MODIFIED: locked */
	NAV_PUSH_SEL();
	g_menuSel = 0;
	Menu_Settings();
}

/* item 2: System Information */
void Menu_Main_OkSystemInfo(void)
{
	SYSF_B2_SET(SYSF_B2_LIVE_SCREEN, 0);   /* CE_MODIFIED: locked */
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

/* ---- Menu_Main (0x2EA64) ---- */

/* NOT 1:1 (Menu_Main): 3 bytes: the g_stateFlags +5 bit-3 clear is bic r0 / ldr r1 / strb r0,[r1] instead of bic r1 / ldr r0 / strb r1,[r0] (same value to the same byte; r0 and r1 are overwritten before they are read again - tools/deadregs.py SAFE) */
void Menu_Main(void)
{
	SYSF_B2_SET(SYSF_B2_LIVE_SCREEN, 0);   /* CE_MODIFIED: locked */
	SYSF_B0_SET(SYSF_B0_IN_HOME, 0);   /* CE_MODIFIED: locked */
	SF_SET(b5, serviceHold, 0);   /* CE_MODIFIED: SF_SET */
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
	/* CE_MODIFIED: sixth line "Community Extras", Up/Down wrap around; the list is drawn by
	 * CE_MainMenu_Draw (gcc/port/ce_menu.c). The original drew its five lines here with
	 * Menu_DrawLine. */
	CE_MainMenu_Extend();
	LCD_Clear();
	CE_MainMenu_Draw();
}

/* 0x294DC: clone of Menu_EventList_Back (tools/clonegen.py) */
void ForceChargeTime_Back2(void)
{
	NAV_POP_SEL();
	Menu_BatteryParamListFull();
}

/* 0x2A844: clone of Menu_EventList_Back (tools/clonegen.py) */
void BatMaxDischargeA_Back(void)
{
	NAV_POP_SEL();
	Menu_BatteryParamListFull();
}

/* 0x2A96C: clone of Menu_EventList_Back (tools/clonegen.py) */
void BatOverVProt_Back(void)
{
	NAV_POP_SEL();
	Menu_BatteryParamListFull();
}

/* 0x2AA90: clone of Menu_EventList_Back (tools/clonegen.py) */
void BatMaxChargeA_Back(void)
{
	NAV_POP_SEL();
	Menu_BatteryParamListFull();
}

/* 0x2ABD4: clone of Menu_EventList_Back (tools/clonegen.py) */
void BatMaxChargeV_Back(void)
{
	NAV_POP_SEL();
	Menu_BatteryParamListFull();
}

/* 0x2AD88: clone of Menu_EventList_Back (tools/clonegen.py) */
void BatMinDischargeV_Back(void)
{
	NAV_POP_SEL();
	Menu_BatteryParamListFull();
}

/* 0x2AF0C: clone of Menu_EventList_Back (tools/clonegen.py) */
void BatLowVProt_Back(void)
{
	NAV_POP_SEL();
	Menu_BatteryParamListFull();
}

/* 0x2B1DC: clone of Menu_EventList_Back (tools/clonegen.py) */
void BatEmptyV_Back(void)
{
	NAV_POP_SEL();
	Menu_BatteryParamListFull();
}

/* 0x2B31C: clone of Menu_EventList_Back (tools/clonegen.py) */
void BatFullV_Back(void)
{
	NAV_POP_SEL();
	Menu_BatteryParamListFull();
}

/* 0x308D8: clone of Menu_EventList_Back (tools/clonegen.py) */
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
void TwoLineSettings_OkEpsChangeover(void)
{
	SYSF_B2_SET(SYSF_B2_LIVE_SCREEN, 0);   /* CE_MODIFIED: locked */
	NAV_PUSH_SEL();
	g_menuSel = 0;
	Menu_EpsChangeoverTime();
}

/* 0x3140C: clone of Menu_EventList_Back (tools/clonegen.py) */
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
