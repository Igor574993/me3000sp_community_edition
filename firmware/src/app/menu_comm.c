/* Communication parameter editors (RS485 Modbus address, data bits, parity, stop bits). */
#include <stdint.h>
#include "menu.h"

#define u8 uint8_t

extern u8 g_modbusAddr;
extern u8 g_rs485Cfg[12];                 /* +4 parity, +5 data bits - 5, +6 stop bits - 1 */
extern const char *g_txtComm[][10];
extern const char g_txtParity[];
extern u8 LCD_DrawText(u8 col, u8 row, const char *s, u8 inv);
extern int NumEdit_Step(u8 col, u8 row, u8 mode, const char *unit);
extern int NumEdit_StepOption(u8 col, u8 row, u8 mode, const char *options);
extern void Menu_Communication_Back(void), CountryNum_UpDown(void), CommParity_UpDown(void);   /* 0x3447C */
extern void Comm_ApplyAddr(void), Comm_ApplyDataBits(void), Comm_ApplyParity(void), Comm_ApplyStopBits(void);
extern void Comm_ApplyBaud(void), Comm_BaudUpDown(void);
extern const char *g_txtBaud[];

#define COMM_KEYS(ok_, updown_) \
	NAV_PUSH_SEL(); \
	g_menuSel = g_menuLast = 0; \
	LCD_Clear(); \
	for (i = 0; i <= g_menuLast; i++) \
	{ \
		g_menu[i].back = Menu_Communication_Back; \
		g_menu[i].ok = ok_; \
		g_menu[i].down = g_menu[i].up = updown_; \
	}

/* 0x33AE0 - Modbus address 1..99 */
void Menu_CommAddr(void)
{
	u8 i;
	u8 row = 3;
	COMM_KEYS(Comm_ApplyAddr, CountryNum_UpDown)
	g_numEdit.max = 99;
	g_numEdit.min = 1;
	g_numEdit.dec = 0;
	g_numEdit.value = g_modbusAddr;
	LCD_DrawText(0, 0, g_txtComm[0][g_language], 0);
	NumEdit_Step(12, row + 1, 4, "");
}

/* 0x33BEC - baud rate 9600 / 19200 / 38400 / 57600 / 115200 (option list) */
void Menu_CommBaud(void)
{
	u8 i;
	u8 row = 3;
	COMM_KEYS(Comm_ApplyBaud, Comm_BaudUpDown)
	g_numEdit.max = 4;
	g_numEdit.min = 0;
	g_numEdit.dec = 0;
	g_numEdit.value = *(int *)g_rs485Cfg;
	switch (*(int *)g_rs485Cfg) {
	case 9600: g_numEdit.value = 0; break;
	case 19200: g_numEdit.value = 1; break;
	case 38400: g_numEdit.value = 2; break;
	case 57600: g_numEdit.value = 3; break;
	case 115200: g_numEdit.value = 4; break;
	default: g_numEdit.value = 3; break;
	}
	LCD_DrawText(0, 0, g_txtComm[1][g_language], 0);
	NumEdit_StepOption(9, row + 1, 4, (const char *)g_txtBaud);
}
/* 0x33D20 - data bits 5..8 */
void Menu_CommDataBits(void)
{
	u8 i;
	u8 row = 3;
	COMM_KEYS(Comm_ApplyDataBits, CountryNum_UpDown)
	g_numEdit.max = 8;
	g_numEdit.min = 5;
	g_numEdit.dec = 0;
	g_numEdit.value = g_rs485Cfg[5] + 5;
	LCD_DrawText(0, 0, g_txtComm[2][g_language], 0);
	NumEdit_Step(12, row + 1, 4, "");
}

/* 0x33DFC - parity None / Odd / Even */
void Menu_CommParity(void)
{
	u8 i;
	u8 row = 3;
	COMM_KEYS(Comm_ApplyParity, CommParity_UpDown)
	g_numEdit.max = 2;
	g_numEdit.min = 0;
	g_numEdit.dec = 0;
	g_numEdit.value = g_rs485Cfg[4];
	LCD_DrawText(0, 0, g_txtComm[3][g_language], 0);
	NumEdit_StepOption(9, row + 1, 4, g_txtParity);
}

/* 0x33ED4 - stop bits 1..2 */
void Menu_CommStopBits(void)
{
	u8 i;
	u8 row = 3;
	COMM_KEYS(Comm_ApplyStopBits, CountryNum_UpDown)
	g_numEdit.max = 2;
	g_numEdit.min = 1;
	g_numEdit.dec = 0;
	g_numEdit.value = g_rs485Cfg[6] + 1;
	LCD_DrawText(0, 0, g_txtComm[4][g_language], 0);
	NumEdit_Step(12, row + 1, 4, "");
}

/* ---- apply handlers (OK on the editors above), 0x2D1F8..0x2D3DF ---- */
extern const char *g_txtBaud[];
extern void ModbusAddr_Save(void), Msg_SetOk(void), Rs485Cfg_Save(void), Uart3_SetupFromSettings(void);

/* 0x2D1F8 */
void Comm_ApplyAddr(void)
{
	u8 v;
	u8 row = 3;
	if (NumEdit_Step(12, row + 1, 2, "") == 0) {
		v = g_numEdit.value;
		if (v <= 99) {
			if (v != g_modbusAddr)
				g_sysFlags.addrChanged = 1;
			g_modbusAddr = v;
			ModbusAddr_Save();
			Msg_SetOk();
		}
		Menu_Communication_Back();
	}
}

/* 0x2D24C - 9600 / 19200 / 38400 / 57600 / 115200 */
void Comm_ApplyBaud(void)
{
	u8 row = 3;
	if (NumEdit_StepOption(9, row + 1, 2, (const char *)g_txtBaud) == 0) {
		switch (g_numEdit.value) {
		case 0: *(uint32_t *)g_rs485Cfg = 9600; break;
		case 1: *(uint32_t *)g_rs485Cfg = 19200; break;
		case 2: *(uint32_t *)g_rs485Cfg = 38400; break;
		case 3: *(uint32_t *)g_rs485Cfg = 57600; break;
		case 4: *(uint32_t *)g_rs485Cfg = 115200; break;
		default: *(uint32_t *)g_rs485Cfg = 57600;
		}
		Uart3_SetupFromSettings();
		Rs485Cfg_Save();
		Menu_Communication_Back();
	}
}

/* 0x2D2C8 */
void Comm_ApplyDataBits(void)
{
	u8 row = 3;
	if (NumEdit_Step(12, row + 1, 2, "") == 0) {
		switch (g_numEdit.value) {
		case 5: g_rs485Cfg[5] = 0; break;
		case 6: g_rs485Cfg[5] = 1; break;
		case 7: g_rs485Cfg[5] = 2; break;
		case 8: g_rs485Cfg[5] = 3; break;
		default: g_rs485Cfg[5] = 3;
		}
		Rs485Cfg_Save();
		Uart3_SetupFromSettings();
		Menu_Communication_Back();
	}
}

/* 0x2D334 */
void Comm_ApplyParity(void)
{
	u8 row = 3;
	if (NumEdit_StepOption(9, row + 1, 2, g_txtParity) == 0) {
		switch (g_numEdit.value) {
		case 0: g_rs485Cfg[4] = 0; break;
		case 1: g_rs485Cfg[4] = 1; break;
		case 2: g_rs485Cfg[4] = 2; break;
		default: g_rs485Cfg[4] = 0;
		}
		Uart3_SetupFromSettings();
		Rs485Cfg_Save();
		Menu_Communication_Back();
	}
}

/* 0x2D394 */
void Comm_ApplyStopBits(void)
{
	u8 row = 3;
	if (NumEdit_Step(12, row + 1, 2, "") == 0) {
		switch (g_numEdit.value) {
		case 1: g_rs485Cfg[6] = 0; break;
		case 2: g_rs485Cfg[6] = 1; break;
		default: g_rs485Cfg[6] = 0;
		}
		Rs485Cfg_Save();
		Uart3_SetupFromSettings();
		Menu_Communication_Back();
	}
}
