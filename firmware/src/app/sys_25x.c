/* Application functions 0x25040.., defaults and LCD reset. */
#include <stdint.h>
#include "me3k_enums.h"

#define u8  uint8_t
#define u16 uint16_t

extern u8 g_logicIf, g_countryCode, g_keyPinsAlt;
extern void LogicIf_Save(void);

/* 0x25040 - logic interface default: on (0x55) for these country codes when the alternate key
 * pins are fitted */
void LogicIf_Default(void)
{
	g_logicIf = SETTING_OFF;
	if (g_countryCode == 0 || g_countryCode == 4 || g_countryCode == 6 || g_countryCode == 7
		|| g_countryCode == 8 || g_countryCode == 9 || g_countryCode == 0x0B || g_countryCode == 0x0C
		|| g_countryCode == 0x10 || g_countryCode == 0x11 || g_countryCode == 0x16
		|| g_countryCode == 0x1D || g_countryCode == 0x1E || g_countryCode == 0x1F
		|| g_countryCode == 0x21 || g_countryCode == 0x27 || g_countryCode == 0x2B)
	{
		if (g_keyPinsAlt == 1)
			g_logicIf = SETTING_ON;
	}
	LogicIf_Save();
}

typedef struct {
	volatile uint32_t FIODIR;
	uint32_t RESERVED0[3];
	volatile uint32_t FIOMASK;
	volatile uint32_t FIOPIN;
	volatile uint32_t FIOSET;
	volatile uint32_t FIOCLR;
} GPIO_T;
#define GPIO1 ((GPIO_T *)0x2009C020)
extern void Delay1ms(void);   /* 0x53C26 delay 1 ms */
extern void LCD_InitController(void), LCD_Clear(void);

/* 0x254DC - LCD reset pulse on P1.1, controller init, clear */
void LCD_Reset(void)
{
	GPIO1->FIOCLR |= 1 << 1;
	Delay1ms();
	GPIO1->FIOSET |= 1 << 1;
	Delay1ms();
	LCD_InitController();
	LCD_Clear();
}

extern u8 g_lcdPanelType, g_lcdColOffset;
extern void LCD_WriteCmd(u8 c), LCD_WriteData(u8 d);
extern void DelayLoop(uint32_t n);   /* 0x1D0CE */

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
extern void Menu_PasswordPccUnlock(void);

/* 0x2583C - open a sub screen from the main menu */
void Menu_OpenSub(void)
{
	g_sysFlags.inMenu = 0;
	NAV_PUSH_SEL();
	NAV_PUSH_SCR(g_curScreen);
	Menu_PasswordPccUnlock();
}