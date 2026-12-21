/* 0x1C8A8 - RS485 Modbus slave: dispatch a received frame on its function code.
 * Returns the reply length from the handler, 0xFF when none ran; any handled frame marks the
 * remote side alive (g_passive.remoteAlive). Function codes 1, 4, 7, 8, 0x13, 0x31, 0x32 are
 * swallowed without a reply (g_modbusNoReply = 1). */
#include <stdint.h>
#include <string.h>
#include "me3k_enums.h"
#include "me3k/modbus.h"
#include "me3k/hw.h"
#include "me3k/energy.h"
#include "LPC17xx.h"
#include "me3k/ce.h"   /* CE_MODIFIED: RS485 statistics */

typedef uint8_t (*Handler)(uint8_t *rx, uint8_t *tx);

uint8_t Modbus_SlaveDispatch(uint8_t *rx, uint8_t *tx)
{
	uint8_t r = MB_REPLY_UNHANDLED;

	switch (rx[1]) {
	case MBFN_WRITE_REGS: g_modbusNoReply = 0; r = Modbus_Fn10_Handler(rx, tx); break;
	case MBFN_DSP_SETTING: g_modbusNoReply = 1; break;
	case MBFN_SET_CLOCK: g_modbusNoReply = 0; Modbus_Fn02_Handler(rx); break;
	case MBFN_READ_REGS: g_modbusNoReply = 0; r = Modbus_Fn03_ReadRegs(rx, tx); break;
	case MBFN_READ_INPUT_REGS: g_modbusNoReply = 1; break;
	case MBFN_WRITE_DSP_PARAMS: g_modbusNoReply = 1; break;
	case MBFN_WRITE_SERIAL: g_modbusNoReply = 0; r = Sofar_Fn21_WriteSerial(rx, tx); break;
	case MBFN_WRITE_PARAM_3A: g_modbusNoReply = 1; break;
	case 0x08: g_modbusNoReply = 1; break;
	case MBFN_ENERGY_HISTORY: g_modbusNoReply = 0; r = Sofar_Fn50_EnergyHistory(rx, tx); break;
	case MBFN_SET_ENERGY_HISTORY: g_modbusNoReply = 0; r = Sofar_Fn51_SetEnergyHistory(rx, tx); break;
	case MBFN_READ_SD_RECORD: g_modbusNoReply = 0; r = Sofar_Fn60_ReadSdRecord(rx, tx); break;
	case MBFN_CLEAR_ALL: g_modbusNoReply = 0; r = Sofar_Fn30_ClearAll(rx, tx); break;
	case MBFN_CLEAR_ENERGY: g_modbusNoReply = 1; break;
	case MBFN_COUNTRY_DEFAULTS: g_modbusNoReply = 1; break;
	case MBFN_CLEAR_PRODUCTION: g_modbusNoReply = 0; r = Sofar_Fn33_ClearProduction(rx, tx); break;
	case MBFN_CLEAR_EVENTS: g_modbusNoReply = 0; r = Sofar_Fn34_ClearEvents(rx, tx); break;
	case MBFN_35: g_modbusNoReply = 0; r = Sofar_Fn35_Handler(rx, tx); break;
	case MBFN_36: g_modbusNoReply = 0; r = Sofar_Fn36_Handler(rx, tx); break;
	case MBFN_GET_WATCHED_EVENTS: g_modbusNoReply = 0; r = Sofar_Fn37_GetWatchedEvents(rx, tx); break;
	case MBFN_SET_WATCHED_EVENTS: g_modbusNoReply = 0; r = Sofar_Fn38_SetWatchedEvents(rx, tx); break;
	case MBFN_SET_ADDRESS: g_modbusNoReply = 0; r = Sofar_Fn39_SetAddress(rx, tx); break;
	case MBFN_SET_COUNTRY: g_modbusNoReply = 0; r = Sofar_Fn40_SetCountry(rx, tx); break;
	case MBFN_SET_EPS_MODE: g_modbusNoReply = 0; r = Sofar_Fn41_SetEpsMode(rx, tx); break;
	case MBFN_PASSIVE_CMD: g_modbusNoReply = 0; r = Sofar_Fn42_PassiveCmd(rx, tx); break;
	case MBFN_SET_LANGUAGE: g_modbusNoReply = 0; r = Sofar_Fn43_SetLanguage(rx, tx); break;
	case MBFN_44: g_modbusNoReply = 0; r = Sofar_Fn44_Handler(rx, tx); break;
	case MBFN_45: g_modbusNoReply = 0; r = Sofar_Fn45_Handler(rx, tx); break;
	case MBFN_46: g_modbusNoReply = 0; r = Sofar_Fn46_Handler(rx, tx); break;
	case MBFN_48: g_modbusNoReply = 0; r = Sofar_Fn48_Handler(rx, tx); break;
	case MBFN_47: g_modbusNoReply = 0; r = Sofar_Fn47_Handler(rx, tx); break;
	case MBFN_HEARTBEAT: g_modbusNoReply = 0; r = Sofar_Fn49_Heartbeat(rx, tx); break;
	case MBFN_BATTERY_DATA: g_modbusNoReply = 0; r = Sofar_Fn61_BatteryData(rx, tx); break;
	case MBFN_BATTERY_MODULES: g_modbusNoReply = 0; r = Sofar_Fn62_BatModules(rx, tx); break;
	case MBFN_BATTERY_CLUSTERS: g_modbusNoReply = 0; r = Sofar_Fn63_BatClusters(rx, tx); break;
	default: break;
	}
	if (r != MB_REPLY_UNHANDLED)
		g_passive.remoteAlive = 1;
	return r;
}

/* 0x1CB98 - the full function set: deferred RS485 replies (Task09) and the Wi-Fi module on UART0
 * (Uart0_HandleFrame). No g_modbusNoReply, no
 * remote-alive marking; unknown function codes return 0 */
uint8_t Modbus_SlaveDispatchFull(uint8_t *rx, uint8_t *tx)
{
	uint8_t r = MB_REPLY_UNHANDLED;

	switch (rx[1]) {
	case MBFN_WRITE_REGS: r = Modbus_Fn10_Handler(rx, tx); break;
	case MBFN_DSP_SETTING: Sofar_Fn01_DspSetting(rx); break;
	case MBFN_SET_CLOCK: Modbus_Fn02_Handler(rx); break;
	case MBFN_READ_REGS: r = Modbus_Fn03_ReadRegs(rx, tx); break;
	case MBFN_READ_INPUT_REGS: r = Modbus_Fn04_Handler(rx, tx); break;
	case MBFN_WRITE_DSP_PARAMS: r = Sofar_Fn13_WriteDspParams(rx, tx); break;
	case MBFN_WRITE_SERIAL: r = Sofar_Fn21_WriteSerial(rx, tx); break;
	case MBFN_WRITE_PARAM_3A: r = Sofar_Fn07_WriteParam3A(rx, tx); break;
	case 0x08: break;
	case MBFN_ENERGY_HISTORY: r = Sofar_Fn50_EnergyHistory(rx, tx); break;
	case MBFN_SET_ENERGY_HISTORY: r = Sofar_Fn51_SetEnergyHistory(rx, tx); break;
	case MBFN_READ_SD_RECORD: r = Sofar_Fn60_ReadSdRecord(rx, tx); break;
	case MBFN_CLEAR_ALL: r = Sofar_Fn30_ClearAll(rx, tx); break;
	case MBFN_CLEAR_ENERGY: r = Sofar_Fn31_ClearEnergy(rx, tx); break;
	case MBFN_COUNTRY_DEFAULTS: r = Sofar_Fn32_CountryDefaults(rx, tx); break;
	case MBFN_CLEAR_PRODUCTION: r = Sofar_Fn33_ClearProduction(rx, tx); break;
	case MBFN_CLEAR_EVENTS: r = Sofar_Fn34_ClearEvents(rx, tx); break;
	case MBFN_35: r = Sofar_Fn35_Handler(rx, tx); break;
	case MBFN_36: r = Sofar_Fn36_Handler(rx, tx); break;
	case MBFN_GET_WATCHED_EVENTS: r = Sofar_Fn37_GetWatchedEvents(rx, tx); break;
	case MBFN_SET_WATCHED_EVENTS: r = Sofar_Fn38_SetWatchedEvents(rx, tx); break;
	case MBFN_BATTERY_DATA: r = Sofar_Fn61_BatteryData(rx, tx); break;
	case MBFN_BATTERY_MODULES: r = Sofar_Fn62_BatModules(rx, tx); break;
	case MBFN_BATTERY_CLUSTERS: r = Sofar_Fn63_BatClusters(rx, tx); break;
	case MBFN_SET_COUNTRY: r = Sofar_Fn40_SetCountry(rx, tx); break;
	default: r = 0; break;
	}
	return r;
}

/* 0x3CAB4 - answer one received RS485 Modbus frame: dispatch, then send the reply on UART3
 * unless it is empty, 0xFF (not for us) or suppressed; mark the remote side alive */
uint8_t Rs485_HandleFrame(void)
{
	/* CE_MODIFIED (added): RS485 statistics (gcc/port/ce_rs485.c): the request's CRC, before the
	 * dispatch writes the reply length into g_rs485ReplyLen (the handlers check it themselves too) */
	uint8_t bad = CE_Rs485_FrameIn(g_rs485RxBuf, (uint16_t)(4 + g_rs485ReplyLen));
	uint8_t sent = 0;

	memset(g_rs485TxBuf, 0, sizeof(g_rs485TxBuf));
	g_rs485ReplyLen = Modbus_SlaveDispatch(g_rs485RxBuf, g_rs485TxBuf);
	if (g_rs485ReplyLen != MB_REPLY_UNHANDLED && g_rs485ReplyLen != 0 && g_modbusNoReply == 0) {
		Uart3_Send((LPC_UART_TypeDef *)LPC_UART3, g_rs485TxBuf, g_rs485ReplyLen);
		sent = 1;   /* CE_MODIFIED (added) */
	}
	CE_Rs485_FrameDone(g_rs485RxBuf, bad, sent);   /* CE_MODIFIED (added) */
	g_passive.remoteAlive = 1;
	return 0;
}
