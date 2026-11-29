/* 0x1C8A8 - RS485 Modbus slave: dispatch a received frame on its function code.
 * Returns the reply length from the handler, 0xFF when none ran; any handled frame marks the
 * remote side alive (g_passive.remoteAlive). Function codes 1, 4, 7, 8, 0x13, 0x31, 0x32 are
 * swallowed without a reply (g_modbusNoReply = 1). */
#include <stdint.h>
#include <string.h>

#define u8  uint8_t

typedef u8 (*Handler)(u8 *rx, u8 *tx);

extern u8 g_modbusNoReply;
extern struct { u8 unk00, mode; uint16_t powerW; int16_t autoOffsetW; u8 remoteAlive; } g_passive;

extern u8 Modbus_Fn10_Handler(u8 *rx, u8 *tx);
extern u8 Modbus_Fn02_Handler(u8 *rx);
extern u8 Modbus_Fn03_ReadRegs(u8 *rx, u8 *tx);
extern u8 Sofar_Fn21_Handler(u8 *rx, u8 *tx);
extern u8 Sofar_Fn50_Handler(u8 *rx, u8 *tx);
extern u8 Sofar_Fn51_Handler(u8 *rx, u8 *tx);
extern u8 Sofar_Fn60_Handler(u8 *rx, u8 *tx);
extern u8 Sofar_Fn30_Handler(u8 *rx, u8 *tx);
extern u8 Sofar_Fn33_Handler(u8 *rx, u8 *tx);
extern u8 Sofar_Fn34_Handler(u8 *rx, u8 *tx);
extern u8 Sofar_Fn35_Handler(u8 *rx, u8 *tx);
extern u8 Sofar_Fn36_Handler(u8 *rx, u8 *tx);
extern u8 Sofar_Fn37_Handler(u8 *rx, u8 *tx);
extern u8 Sofar_Fn38_Handler(u8 *rx, u8 *tx);
extern u8 Sofar_Fn39_Handler(u8 *rx, u8 *tx);
extern u8 Sofar_Fn40_Handler(u8 *rx, u8 *tx);
extern u8 Sofar_Fn41_Handler(u8 *rx, u8 *tx);
extern u8 Sofar_Fn42_PassiveCmd(u8 *rx, u8 *tx);
extern u8 Sofar_Fn43_Handler(u8 *rx, u8 *tx);
extern u8 Sofar_Fn44_Handler(u8 *rx, u8 *tx);
extern u8 Sofar_Fn45_Handler(u8 *rx, u8 *tx);
extern u8 Sofar_Fn46_Handler(u8 *rx, u8 *tx);
extern u8 Sofar_Fn47_Handler(u8 *rx, u8 *tx);
extern u8 Sofar_Fn48_Handler(u8 *rx, u8 *tx);
extern u8 Sofar_Fn49_Heartbeat(u8 *rx, u8 *tx);
extern u8 Sofar_Fn61_Handler(u8 *rx, u8 *tx);
extern u8 Sofar_Fn62_Handler(u8 *rx, u8 *tx);
extern u8 Sofar_Fn63_Handler(u8 *rx, u8 *tx);

u8 Modbus_SlaveDispatch(u8 *rx, u8 *tx)
{
	u8 r = 0xFF;

	switch (rx[1]) {
	case 0x10: g_modbusNoReply = 0; r = Modbus_Fn10_Handler(rx, tx); break;
	case 0x01: g_modbusNoReply = 1; break;
	case 0x02: g_modbusNoReply = 0; Modbus_Fn02_Handler(rx); break;
	case 0x03: g_modbusNoReply = 0; r = Modbus_Fn03_ReadRegs(rx, tx); break;
	case 0x04: g_modbusNoReply = 1; break;
	case 0x13: g_modbusNoReply = 1; break;
	case 0x21: g_modbusNoReply = 0; r = Sofar_Fn21_Handler(rx, tx); break;
	case 0x07: g_modbusNoReply = 1; break;
	case 0x08: g_modbusNoReply = 1; break;
	case 0x50: g_modbusNoReply = 0; r = Sofar_Fn50_Handler(rx, tx); break;
	case 0x51: g_modbusNoReply = 0; r = Sofar_Fn51_Handler(rx, tx); break;
	case 0x60: g_modbusNoReply = 0; r = Sofar_Fn60_Handler(rx, tx); break;
	case 0x30: g_modbusNoReply = 0; r = Sofar_Fn30_Handler(rx, tx); break;
	case 0x31: g_modbusNoReply = 1; break;
	case 0x32: g_modbusNoReply = 1; break;
	case 0x33: g_modbusNoReply = 0; r = Sofar_Fn33_Handler(rx, tx); break;
	case 0x34: g_modbusNoReply = 0; r = Sofar_Fn34_Handler(rx, tx); break;
	case 0x35: g_modbusNoReply = 0; r = Sofar_Fn35_Handler(rx, tx); break;
	case 0x36: g_modbusNoReply = 0; r = Sofar_Fn36_Handler(rx, tx); break;
	case 0x37: g_modbusNoReply = 0; r = Sofar_Fn37_Handler(rx, tx); break;
	case 0x38: g_modbusNoReply = 0; r = Sofar_Fn38_Handler(rx, tx); break;
	case 0x39: g_modbusNoReply = 0; r = Sofar_Fn39_Handler(rx, tx); break;
	case 0x40: g_modbusNoReply = 0; r = Sofar_Fn40_Handler(rx, tx); break;
	case 0x41: g_modbusNoReply = 0; r = Sofar_Fn41_Handler(rx, tx); break;
	case 0x42: g_modbusNoReply = 0; r = Sofar_Fn42_PassiveCmd(rx, tx); break;
	case 0x43: g_modbusNoReply = 0; r = Sofar_Fn43_Handler(rx, tx); break;
	case 0x44: g_modbusNoReply = 0; r = Sofar_Fn44_Handler(rx, tx); break;
	case 0x45: g_modbusNoReply = 0; r = Sofar_Fn45_Handler(rx, tx); break;
	case 0x46: g_modbusNoReply = 0; r = Sofar_Fn46_Handler(rx, tx); break;
	case 0x48: g_modbusNoReply = 0; r = Sofar_Fn48_Handler(rx, tx); break;
	case 0x47: g_modbusNoReply = 0; r = Sofar_Fn47_Handler(rx, tx); break;
	case 0x49: g_modbusNoReply = 0; r = Sofar_Fn49_Heartbeat(rx, tx); break;
	case 0x61: g_modbusNoReply = 0; r = Sofar_Fn61_Handler(rx, tx); break;
	case 0x62: g_modbusNoReply = 0; r = Sofar_Fn62_Handler(rx, tx); break;
	case 0x63: g_modbusNoReply = 0; r = Sofar_Fn63_Handler(rx, tx); break;
	default: break;
	}
	if (r != 0xFF)
		g_passive.remoteAlive = 1;
	return r;
}


extern u8 Sofar_Fn01_Handler(u8 *rx);
extern u8 Modbus_Fn04_Handler(u8 *rx, u8 *tx);
extern u8 Sofar_Fn13_Handler(u8 *rx, u8 *tx);
extern u8 Sofar_Fn07_Handler(u8 *rx, u8 *tx);
extern u8 Sofar_Fn31_Handler(u8 *rx, u8 *tx);
extern u8 Sofar_Fn32_Handler(u8 *rx, u8 *tx);

/* 0x1CB98 - the second port's dispatcher (Task09 / Uart0_HandleFrame): no g_modbusNoReply, no
 * remote-alive marking; unknown function codes return 0 */
u8 Modbus_SlaveDispatch2(u8 *rx, u8 *tx)
{
	u8 r = 0xFF;

	switch (rx[1]) {
	case 0x10: r = Modbus_Fn10_Handler(rx, tx); break;
	case 0x01: Sofar_Fn01_Handler(rx); break;
	case 0x02: Modbus_Fn02_Handler(rx); break;
	case 0x03: r = Modbus_Fn03_ReadRegs(rx, tx); break;
	case 0x04: r = Modbus_Fn04_Handler(rx, tx); break;
	case 0x13: r = Sofar_Fn13_Handler(rx, tx); break;
	case 0x21: r = Sofar_Fn21_Handler(rx, tx); break;
	case 0x07: r = Sofar_Fn07_Handler(rx, tx); break;
	case 0x08: break;
	case 0x50: r = Sofar_Fn50_Handler(rx, tx); break;
	case 0x51: r = Sofar_Fn51_Handler(rx, tx); break;
	case 0x60: r = Sofar_Fn60_Handler(rx, tx); break;
	case 0x30: r = Sofar_Fn30_Handler(rx, tx); break;
	case 0x31: r = Sofar_Fn31_Handler(rx, tx); break;
	case 0x32: r = Sofar_Fn32_Handler(rx, tx); break;
	case 0x33: r = Sofar_Fn33_Handler(rx, tx); break;
	case 0x34: r = Sofar_Fn34_Handler(rx, tx); break;
	case 0x35: r = Sofar_Fn35_Handler(rx, tx); break;
	case 0x36: r = Sofar_Fn36_Handler(rx, tx); break;
	case 0x37: r = Sofar_Fn37_Handler(rx, tx); break;
	case 0x38: r = Sofar_Fn38_Handler(rx, tx); break;
	case 0x61: r = Sofar_Fn61_Handler(rx, tx); break;
	case 0x62: r = Sofar_Fn62_Handler(rx, tx); break;
	case 0x63: r = Sofar_Fn63_Handler(rx, tx); break;
	case 0x40: r = Sofar_Fn40_Handler(rx, tx); break;
	default: r = 0; break;
	}
	return r;
}

extern u8 g_rs485TxBuf[200], g_rs485RxBuf[];
extern u8 g_rs485ReplyLen;                 /* 0x10000003 reply length */
extern void Uart3_Send(void *uart, u8 *buf, u8 n);

/* 0x3CAB4 - answer one received RS485 Modbus frame: dispatch, then send the reply on UART3
 * unless it is empty, 0xFF (not for us) or suppressed; mark the remote side alive */
u8 Rs485_HandleFrame(void)
{
	memset(g_rs485TxBuf, 0, 200);
	g_rs485ReplyLen = Modbus_SlaveDispatch(g_rs485RxBuf, g_rs485TxBuf);
	if (g_rs485ReplyLen != 0xFF && g_rs485ReplyLen != 0 && g_modbusNoReply == 0)
		Uart3_Send((void *)0x4009C000, g_rs485TxBuf, g_rs485ReplyLen);
	g_passive.remoteAlive = 1;
	return 0;
}
