/* 0x234FC - UART0 receive: assemble a frame byte by byte (address 01 or 88, function, 4 header
 * bytes, then a length given by the function code); a complete frame goes to Uart0_HandleFrame */
#include <stdint.h>
#include "me3k_enums.h"
#include "me3k/modbus.h"
#include "me3k/ce.h"

void Uart0_RxFrame(void)
{
	uint8_t b;
	uint16_t n;
	uint8_t r;

	while (1) {
		r = Uart0_GetByte(&b);
		if (r == 0) {
		g_uart0RxTimeout = MB_RX_TIMEOUT;
		switch (g_uart0RxState) {
		case MBRX_ADDR:
			if (b == MODBUS_ADDR_WIFI || b == MODBUS_ADDR_SOFAR) {
				g_uart0RxBuf[0] = b;
				g_uart0RxState++;
			}
			break;
		case MBRX_FN:
			g_uart0RxBuf[1] = b;
			g_uart0RxState++;
			break;
		case MBRX_REG_HI:
			g_uart0RxBuf[2] = b;
			g_uart0RxState++;
			break;
		case MBRX_REG_LO:
			g_uart0RxBuf[3] = b;
			g_uart0RxState++;
			break;
		case MBRX_CNT_HI:
			g_uart0RxBuf[4] = b;
			g_uart0RxState++;
			break;
		case MBRX_CNT_LO:
			g_uart0RxBuf[5] = b;
			if (g_uart0RxBuf[1] == MBFN_SET_CLOCK) {
				g_uart0TxLen = 8;
			} else if (g_uart0RxBuf[1] == MBFN_WRITE_DSP_PARAMS || g_uart0RxBuf[1] == MBFN_WRITE_SERIAL || g_uart0RxBuf[1] == MBFN_WRITE_PARAM_3A) {
				n = g_uart0RxBuf[4];
				n <<= 8;
				n |= g_uart0RxBuf[5];
				g_uart0TxLen = 2 * n + 2;
			} else if (g_uart0RxBuf[1] == MBFN_SET_ENERGY_HISTORY) {
				n = g_uart0RxBuf[4];
				n <<= 8;
				n |= g_uart0RxBuf[5];
				g_uart0TxLen = n + 2;
			} else if (g_uart0RxBuf[1] == MBFN_SET_WATCHED_EVENTS) {
				g_uart0TxLen = g_uart0RxBuf[4] + 1;
			} else if (g_uart0RxBuf[1] == MBFN_READ_SD_RECORD) {
				g_uart0TxLen = 3;
			} else if (g_uart0RxBuf[1] == MBFN_WRITE_REGS) {
				n = g_uart0RxBuf[4];
				n <<= 8;
				n |= g_uart0RxBuf[5];
				if (n)
					g_uart0TxLen = 2 * n + 3;
				else
					g_uart0TxLen = 2 * n + 2;
			} else {
				g_uart0TxLen = 2;
			}
			if (g_uart0TxLen > MB_RX_DATA_MAX) {
				g_uart0TxLen = g_uart0RxState = g_uart0RxTimeout = 0;
				return;
			}
			g_uart0RxIdx = 0;
			g_uart0RxState++;
			break;
		case MBRX_DATA:
			g_uart0RxBuf[MB_HEAD_LEN + g_uart0RxIdx] = b;
			g_uart0RxIdx++;
			if (g_uart0RxIdx >= g_uart0TxLen) {
				Uart0_HandleFrame();
				g_uart0RxTimeout = g_uart0RxState = 0;
				g_uart0ActivityTimer = MB_ACTIVITY_S;
				CE_Wifi_PollSeen();   /* CE_MODIFIED: "Polls" on the Wi-Fi Module screen (gcc/port/ce_menu.c) */
			}
			break;
		default:
			g_uart0RxTimeout = g_uart0RxState = 0;
			break;
		}
		} else {
			break;
		}
	}
}

/* 0x3C87C - RS485 (UART3) receive: the same frame assembly for our Modbus address, 0x88 or the
 * broadcast address 0; a complete frame goes to Rs485_HandleFrame */
void Rs485_RxFrame(void)
{
	uint8_t b;
	uint16_t n;
	uint8_t r;

	/* CE_MODIFIED (added): free the bus if the driver is on and nothing is being sent
	 * (gcc/port/ce_rs485.c) */
	CE_Rs485_BusGuard();
	while (1) {
		r = Uart3_GetByte(&b);
		if (r == 0) {
		g_rs485RxTimeout = MB_RX_TIMEOUT;
		switch (g_rs485RxState) {
		case MBRX_ADDR:
			if (b == g_modbusAddr || b == MODBUS_ADDR_SOFAR || b == MODBUS_ADDR_BROADCAST) {
				g_rs485RxBuf[0] = b;
				g_rs485RxState++;
			} else
				CE_Rs485_OtherByte();   /* CE_MODIFIED (added): RS485 statistics, gcc/port/ce_rs485.c */
			break;
		case MBRX_FN:
			g_rs485RxBuf[1] = b;
			g_rs485RxState++;
			break;
		case MBRX_REG_HI:
			g_rs485RxBuf[2] = b;
			g_rs485RxState++;
			break;
		case MBRX_REG_LO:
			g_rs485RxBuf[3] = b;
			g_rs485RxState++;
			break;
		case MBRX_CNT_HI:
			g_rs485RxBuf[4] = b;
			g_rs485RxState++;
			break;
		case MBRX_CNT_LO:
			g_rs485RxBuf[5] = b;
			if (g_rs485RxBuf[1] == MBFN_SET_CLOCK) {
				g_rs485ReplyLen = 8;
			} else if (g_rs485RxBuf[1] == MBFN_WRITE_DSP_PARAMS || g_rs485RxBuf[1] == MBFN_WRITE_SERIAL || g_rs485RxBuf[1] == MBFN_WRITE_PARAM_3A) {
				n = g_rs485RxBuf[4];
				n <<= 8;
				n |= g_rs485RxBuf[5];
				g_rs485ReplyLen = 2 * n + 2;
			} else if (g_rs485RxBuf[1] == MBFN_SET_ENERGY_HISTORY) {
				g_rs485ReplyLen = b + 2;
			} else if (g_rs485RxBuf[1] == MBFN_SET_WATCHED_EVENTS) {
				g_rs485ReplyLen = g_rs485RxBuf[4] + 1;
			} else if (g_rs485RxBuf[1] == MBFN_READ_SD_RECORD) {
				g_rs485ReplyLen = 3;
			} else if (g_rs485RxBuf[1] == MBFN_SET_EPS_MODE) {
				g_rs485ReplyLen = 4;
			} else if (g_rs485RxBuf[1] == MBFN_WRITE_REGS) {
				n = g_rs485RxBuf[4];
				n <<= 8;
				n |= g_rs485RxBuf[5];
				if (n)
					g_rs485ReplyLen = 2 * n + 3;
				else
					g_rs485ReplyLen = 2 * n + 2;
			} else {
				g_rs485ReplyLen = 2;
			}
			if (g_rs485ReplyLen > MB_RX_DATA_MAX) {
				CE_Rs485_TooLong();   /* CE_MODIFIED (added): RS485 statistics */
				g_rs485ReplyLen = g_rs485RxTimeout = g_rs485RxState = 0;
				return;
			}
			g_rs485RxIdx = 0;
			g_rs485RxState++;
			break;
		case MBRX_DATA:
			g_rs485RxBuf[MB_HEAD_LEN + g_rs485RxIdx] = b;
			g_rs485RxIdx++;
			if (g_rs485RxIdx >= g_rs485ReplyLen) {
				Rs485_HandleFrame();
				g_rs485RxTimeout = g_rs485RxState = 0;
				g_rs485ActivityTimer = MB_ACTIVITY_S;
			}
			break;
		default:
			g_rs485RxTimeout = g_rs485RxState = 0;
			break;
		}
		} else {
			break;
		}
	}
}
