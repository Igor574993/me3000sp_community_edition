/* Communication parameter editors (RS485 Modbus address, data bits, parity, stop bits). */
#include <stdint.h>
#include "menu.h"
#include "lpc17xx_uart.h"
#include "me3k/lcd.h"
#include "me3k/modbus.h"
#include "me3k/ui.h"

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
	uint8_t i;
	uint8_t row = 3;
	COMM_KEYS(Comm_ApplyAddr, CountryNum_UpDown)
	g_numEdit.max = 99;
	g_numEdit.min = 1;
	g_numEdit.dec = 0;
	g_numEdit.value = g_modbusAddr;
	LCD_DrawText(0, 0, g_txtComm[0][g_language], 0);
	NumEdit_Step(12, row + 1, NUMEDIT_OPEN, "");
}

/* 0x33BEC - baud rate 9600 / 19200 / 38400 / 57600 / 115200 (option list) */
void Menu_CommBaud(void)
{
	uint8_t i;
	uint8_t row = 3;
	COMM_KEYS(Comm_ApplyBaud, Comm_BaudUpDown)
	g_numEdit.max = 4;
	g_numEdit.min = 0;
	g_numEdit.dec = 0;
	g_numEdit.value = *(int *)&g_rs485Cfg.baud;
	switch (*(int *)&g_rs485Cfg.baud) {
	case 9600: g_numEdit.value = 0; break;
	case 19200: g_numEdit.value = 1; break;
	case 38400: g_numEdit.value = 2; break;
	case 57600: g_numEdit.value = 3; break;
	case 115200: g_numEdit.value = 4; break;
	default: g_numEdit.value = 3; break;
	}
	LCD_DrawText(0, 0, g_txtComm[1][g_language], 0);
	NumEdit_StepOption(9, row + 1, NUMEDIT_OPEN, (const char *)g_txtBaud);
}
/* 0x33D20 - data bits 5..8 */
void Menu_CommDataBits(void)
{
	uint8_t i;
	uint8_t row = 3;
	COMM_KEYS(Comm_ApplyDataBits, CountryNum_UpDown)
	g_numEdit.max = 8;
	g_numEdit.min = 5;
	g_numEdit.dec = 0;
	g_numEdit.value = g_rs485Cfg.dataBits + 5;
	LCD_DrawText(0, 0, g_txtComm[2][g_language], 0);
	NumEdit_Step(12, row + 1, NUMEDIT_OPEN, "");
}

/* 0x33DFC - parity None / Odd / Even */
void Menu_CommParity(void)
{
	uint8_t i;
	uint8_t row = 3;
	COMM_KEYS(Comm_ApplyParity, CommParity_UpDown)
	g_numEdit.max = 2;
	g_numEdit.min = 0;
	g_numEdit.dec = 0;
	g_numEdit.value = g_rs485Cfg.parity;
	LCD_DrawText(0, 0, g_txtComm[3][g_language], 0);
	NumEdit_StepOption(9, row + 1, NUMEDIT_OPEN, (const char *)g_txtParity);
}

/* 0x33ED4 - stop bits 1..2 */
void Menu_CommStopBits(void)
{
	uint8_t i;
	uint8_t row = 3;
	COMM_KEYS(Comm_ApplyStopBits, CountryNum_UpDown)
	g_numEdit.max = 2;
	g_numEdit.min = 1;
	g_numEdit.dec = 0;
	g_numEdit.value = g_rs485Cfg.stopBits + 1;
	LCD_DrawText(0, 0, g_txtComm[4][g_language], 0);
	NumEdit_Step(12, row + 1, NUMEDIT_OPEN, "");
}

/* ---- apply handlers (OK on the editors above), 0x2D1F8..0x2D3DF ---- */

/* 0x2D1F8 */
void Comm_ApplyAddr(void)
{
	uint8_t v;
	uint8_t row = 3;
	if (NumEdit_Step(12, row + 1, NUMEDIT_OK, "") == 0) {
		v = g_numEdit.value;
		if (v <= 99) {
			if (v != g_modbusAddr)
				SYSF_B1_SET(SYSF_B1_ADDR_CHANGED, 1);   /* CE_MODIFIED: locked */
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
	uint8_t row = 3;
	if (NumEdit_StepOption(9, row + 1, NUMEDIT_OK, (const char *)g_txtBaud) == 0) {
		switch (g_numEdit.value) {
		case 0: g_rs485Cfg.baud = 9600; break;
		case 1: g_rs485Cfg.baud = 19200; break;
		case 2: g_rs485Cfg.baud = 38400; break;
		case 3: g_rs485Cfg.baud = 57600; break;
		case 4: g_rs485Cfg.baud = 115200; break;
		default: g_rs485Cfg.baud = 57600;
		}
		Uart3_SetupFromSettings();
		Rs485Cfg_Save();
		Menu_Communication_Back();
	}
}

/* 0x2D2C8 */
void Comm_ApplyDataBits(void)
{
	uint8_t row = 3;
	if (NumEdit_Step(12, row + 1, NUMEDIT_OK, "") == 0) {
		switch (g_numEdit.value) {
		case 5: g_rs485Cfg.dataBits = UART_DATABIT_5; break;
		case 6: g_rs485Cfg.dataBits = UART_DATABIT_6; break;
		case 7: g_rs485Cfg.dataBits = UART_DATABIT_7; break;
		case 8: g_rs485Cfg.dataBits = UART_DATABIT_8; break;
		default: g_rs485Cfg.dataBits = UART_DATABIT_8;
		}
		Rs485Cfg_Save();
		Uart3_SetupFromSettings();
		Menu_Communication_Back();
	}
}

/* 0x2D334 */
void Comm_ApplyParity(void)
{
	uint8_t row = 3;
	if (NumEdit_StepOption(9, row + 1, NUMEDIT_OK, (const char *)g_txtParity) == 0) {
		switch (g_numEdit.value) {
		case 0: g_rs485Cfg.parity = UART_PARITY_NONE; break;
		case 1: g_rs485Cfg.parity = UART_PARITY_ODD; break;
		case 2: g_rs485Cfg.parity = UART_PARITY_EVEN; break;
		default: g_rs485Cfg.parity = UART_PARITY_NONE;
		}
		Uart3_SetupFromSettings();
		Rs485Cfg_Save();
		Menu_Communication_Back();
	}
}

/* 0x2D394 */
void Comm_ApplyStopBits(void)
{
	uint8_t row = 3;
	if (NumEdit_Step(12, row + 1, NUMEDIT_OK, "") == 0) {
		switch (g_numEdit.value) {
		case 1: g_rs485Cfg.stopBits = UART_STOPBIT_1; break;
		case 2: g_rs485Cfg.stopBits = UART_STOPBIT_2; break;
		default: g_rs485Cfg.stopBits = UART_STOPBIT_1;
		}
		Rs485Cfg_Save();
		Uart3_SetupFromSettings();
		Menu_Communication_Back();
	}
}
