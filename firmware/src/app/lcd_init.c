/* Application functions 0x25040.., defaults and LCD reset. */
#include <stdint.h>
#include "me3k_enums.h"
#include "me3k/energy.h"
#include "me3k/lcd.h"
#include "me3k/ui.h"
#include "me3k/util.h"
#include "me3k/events.h"
#include "me3k/settings.h"
#include "LPC17xx.h"
#include "me3k/hw.h"

/* 0x25040 - logic interface default: on (0x55) for these country codes when the alternate key
 * pins are fitted */
void LogicIf_Default(void)
{
	g_logicIf = SETTING_OFF;
	if (g_countryCode == COUNTRY_GERMANY_VDE4105 || g_countryCode == COUNTRY_TURKEY
		|| g_countryCode == COUNTRY_GREECE_CONTINENT || g_countryCode == COUNTRY_NETHERLANDS
		|| g_countryCode == COUNTRY_BELGIUM || g_countryCode == COUNTRY_UK_G99
		|| g_countryCode == COUNTRY_FRANCE || g_countryCode == COUNTRY_POLAND || g_countryCode == COUNTRY_UK_G98
		|| g_countryCode == COUNTRY_GREECE_ISLAND || g_countryCode == COUNTRY_EUROPE_GENERAL
		|| g_countryCode == COUNTRY_SLOVAKIA_VSD || g_countryCode == COUNTRY_SLOVAKIA_SSE
		|| g_countryCode == COUNTRY_SLOVAKIA_ZSD || g_countryCode == COUNTRY_UKRAINE
		|| g_countryCode == COUNTRY_IRELAND_EN50549 || g_countryCode == COUNTRY_EU_EN50549)
	{
		if (g_keyPinsAlt == 1)
			g_logicIf = SETTING_ON;
	}
	LogicIf_Save();
}


/* 0x254DC - LCD reset pulse on P1.1, controller init, clear */
void LCD_Reset(void)
{
	LPC_GPIO1->FIOCLR |= P1_LCD_RESET;
	Delay1ms();
	LPC_GPIO1->FIOSET |= P1_LCD_RESET;
	Delay1ms();
	LCD_InitController();
	LCD_Clear();
}

/* 0x25548 - LCD controller init sequence */
void LCD_InitController(void)
{
	if (g_lcdPanelType == LCDPANEL_OLD_V1)
		g_lcdColOffset = 0;
	else
		g_lcdColOffset = 24;
	LCD_WriteCmd(0x1);
	DelayLoop(0xc8);
	LCD_WriteCmd(0xd7);
	LCD_WriteData(0x9f);
	DelayLoop(0x64);
	LCD_WriteCmd(0xe0);
	LCD_WriteData(0x0);
	DelayLoop(0xc8);
	LCD_WriteCmd(0xe3);
	DelayLoop(0xc8);
	LCD_WriteCmd(0xe1);
	DelayLoop(0xc8);
	LCD_WriteCmd(0x11);
	if (g_lcdPanelType == LCDPANEL_OLD_V1)
	{
	LCD_WriteCmd(0xc0);
	LCD_WriteData(0x18);
	LCD_WriteData(0x1);
	LCD_WriteCmd(0xc3);
	LCD_WriteData(0x2);
	}
	else
	{
	LCD_WriteCmd(0xc0);
	LCD_WriteData(0x37);
	LCD_WriteData(0x1);
	LCD_WriteCmd(0xc3);
	LCD_WriteData(0x3);
	}
	LCD_WriteCmd(0xc4);
	LCD_WriteData(0x5);
	DelayLoop(0x64);
	LCD_WriteCmd(0xd0);
	LCD_WriteData(0x1d);
	LCD_WriteCmd(0x39);
	LCD_WriteCmd(0x3a);
	LCD_WriteData(0x2);
	LCD_WriteCmd(0x36);
	LCD_WriteData(0xc8);
	LCD_WriteCmd(0xb0);
	LCD_WriteData(0x9f);
	LCD_WriteCmd(0xb1);
	LCD_WriteData(0x0);
	LCD_WriteCmd(0x20);
	LCD_WriteCmd(0xf4);
	LCD_WriteData(0xff);
	LCD_WriteData(0xff);
	LCD_WriteData(0x8);
	LCD_WriteData(0x4);
	LCD_WriteData(0x0);
	LCD_WriteData(0x6);
	LCD_WriteData(0xfc);
	LCD_WriteData(0xff);
	LCD_WriteCmd(0x29);
}
#include "menu.h"

/* 0x2583C - open a sub screen from the main menu */
void Menu_OpenSub(void)
{
	SYSF_B2_SET(SYSF_B2_LIVE_SCREEN, 0);   /* CE_MODIFIED: locked */
	NAV_PUSH_SEL();
	NAV_PUSH_SCR(g_curScreen);
	Menu_PasswordPccUnlock();
}