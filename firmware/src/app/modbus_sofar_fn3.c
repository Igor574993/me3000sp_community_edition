/* More Sofar Modbus function handlers (0x36800..0x370B8): each takes the request frame and the
 * reply buffer and returns the reply length (0 = no reply). */
#include <stdint.h>
#include "me3k_enums.h"
#include "me3k/dsplink.h"
#include "me3k/energy.h"
#include "me3k/events.h"
#include "me3k/modbus.h"
#include "me3k/settings.h"
#include "me3k/util.h"
#include "me3k/sys_flags.h"
#include "me3k/ce.h"
#include "me3k/inv_status.h"   /* CE_MODIFIED: g_invStatus.armFaults.sdFault (0x60 with no card) */

/* 0x36800 - FC 0x38: addr 38 xx xx n <n bytes> crc: store n bytes in g_watchedEventCodes, save, echo */
uint8_t Sofar_Fn38_SetWatchedEvents(uint8_t *req, uint8_t *resp)
{
	uint8_t n;
	if (Modbus_CrcMismatch(req, req[4] + 5))
		return 0;
	/* CE_MODIFIED (bug of the original fixed): the block holds 100 bytes, the frame
	 * can carry up to 119. A longer block is refused (no reply), like a frame with a bad CRC. */
	if (req[4] > WATCHED_EVENTS_MAX)
		return 0;
	g_watchedEventCount = req[4];
	MemCopy16(g_watchedEventCodes, req + 5, g_watchedEventCount);
	Fc38Block_Save();
	n = req[4] + 7;
	MemCopy16(resp, req, n);
	return n;
}

/* 0x37078 - FC 0x39: set the Modbus address (1 byte at [5], <= 99), no reply */
uint8_t Sofar_Fn39_SetAddress(uint8_t *req, uint8_t *resp)
{
	uint8_t v;
	uint8_t r = 0;
	if (Modbus_CrcMismatch(req, MB_HEAD_LEN))
		return 0;
	v = req[5];
	if (v <= 99) {
		g_modbusAddr = v;
		ModbusAddr_Save();
		SYSF_B1_SET(SYSF_B1_ADDR_CHANGED, 1);   /* CE_MODIFIED: locked */
	}
	return r;
}

/* 0x3695C - FC 0x44: set g_sofarFc44Value (EEPROM 0x2A) to [5] = 10..15, echo */
uint8_t Sofar_Fn44_Handler(uint8_t *req, uint8_t *resp)
{
	uint8_t v;
	if (Modbus_CrcMismatch(req, MB_HEAD_LEN))
		return 0;
	v = req[5];
	if (v < 10 || v > 15)
		return 0;
	g_sofarFc44Value = v;
	SofarFc44Value_Save();
	MemCopy16(resp, req, MB_REQ_LEN);
	return MB_REQ_LEN;
}

/* 0x36914 - FC 0x41: EPS mode, [6..7] = 0x0055 enables, anything else disables (0xAA); echo 10 */
uint8_t Sofar_Fn41_SetEpsMode(uint8_t *req, uint8_t *resp)
{
	uint8_t v;
	uint8_t n = 0;
	if (Modbus_CrcMismatch(req, 8))
		return 0;
	v = req[7];
	if (req[6] == 0 && v == SETTING_ON)
		g_epsMode = v;
	else
		g_epsMode = SETTING_OFF;
	EpsMode_Save();
	MemCopy16(resp, req, 10);
	n = 10;
	return n;
}

/* 0x370F4 - FC 0x43: language [5] < 10, echo */
uint8_t Sofar_Fn43_SetLanguage(uint8_t *req, uint8_t *resp)
{
	uint8_t v;
	if (Modbus_CrcMismatch(req, MB_HEAD_LEN))
		return 0;
	v = req[5];
	if (v < LANG_COUNT) {
		g_language = v;
		Language_Save();
	}
	MemCopy16(resp, req, MB_REQ_LEN);
	return MB_REQ_LEN;
}

/* 0x370BC - FC 0x46: g_sofarFc46Value (EEPROM 0x2B) = [5] <= 7, echo */
uint8_t Sofar_Fn46_Handler(uint8_t *req, uint8_t *resp)
{
	uint8_t v;
	if (Modbus_CrcMismatch(req, MB_HEAD_LEN))
		return 0;
	v = req[5];
	if (v > 7)
		return 0;
	g_sofarFc46Value = v;
	SofarFc46Value_Save();
	MemCopy16(resp, req, MB_REQ_LEN);
	return MB_REQ_LEN;
}

/* 0x36C08 - FC 0x47: g_sofarFc47Value (EEPROM 0x2E) = [4..5] <= 500 or 0xAAAA, echo */
uint8_t Sofar_Fn47_Handler(uint8_t *req, uint8_t *resp)
{
	uint16_t v;
	if (Modbus_CrcMismatch(req, MB_HEAD_LEN))
		return 0;
	v = (req[4] << 8) | req[5];
	if (v > 500 && v != 0xAAAA)
		return 0;
	g_sofarFc47Value = v;
	SofarFc47Value_Save();
	MemCopy16(resp, req, MB_REQ_LEN);
	return MB_REQ_LEN;
}

/* 0x37128 - FC 0x36: g_sofarFc36Value (EEPROM 0x27) = [5], echo */
uint8_t Sofar_Fn36_Handler(uint8_t *req, uint8_t *resp)
{
	uint8_t n;
	if (Modbus_CrcMismatch(req, MB_HEAD_LEN))
		return 0;
	g_sofarFc36Value = req[5];
	SofarFc36Value_Save();
	n = MB_REQ_LEN;
	MemCopy16(resp, req, n);
	return n;
}

/* 0x3715C - FC 0x01 from the service address 0x88: DSP link commands 0x42 / 0x41 / 0x61 / 0x62 */
uint8_t Sofar_Fn01_DspSetting(uint8_t *req)
{
	uint8_t r;
	if (Modbus_CrcMismatch(req, MB_HEAD_LEN))
		return 0;
	if (req[0] != MODBUS_ADDR_SOFAR)
		return 0;
	if (req[2] != 1)
		return 0;
	if (req[3] == FN01_REMOTE_SWITCH) {
		if (req[4] != 0)
			return 0;
		ILink_SetRemoteSwitchLocked(req + 5);
	} else if (req[3] == FN01_POWER_LIMIT) {
		ILink_SetPowerLimitPctLocked(req + 4);
	} else if (req[3] == FN01_POWER_FACTOR) {
		ILink_SetPowerFactorLocked(req + 4);
	} else if (req[3] == FN01_REACTIVE_POWER) {
		ILink_SetReactivePowerLocked(req + 4);
	}
	r = 0;
	return r;
}

/* 0x371C8 - FC 0x37: read back the 100-byte block of FC 0x38 (unused bytes 0xFF) */
uint8_t Sofar_Fn37_GetWatchedEvents(uint8_t *req, uint8_t *resp)
{
	uint8_t n;
	uint16_t crc;
	if (Modbus_CrcMismatch(req, MB_HEAD_LEN))
		return 0;
	n = WATCHED_EVENTS_MAX;
	resp[0] = g_modbusAddr;
	resp[1] = MBFN_GET_WATCHED_EVENTS;
	resp[2] = n;
	/* CE_MODIFIED (bug of the original fixed): MemFill counts down from its length
	 * before testing it, so a length of 0 (block of exactly 100 bytes) fills 65536 bytes, and a
	 * stored length above 100 gives a negative count. Both wrote 0xFF over the RAM behind the
	 * reply buffer; Modbus stopped answering afterwards. Original:
	 *   MemCopy16(resp + 3, g_watchedEventCodes, g_watchedEventCount); MemFill(resp + 3 + g_watchedEventCount, 0xFF, 100 - g_watchedEventCount); */
	{
		uint8_t len = g_watchedEventCount > WATCHED_EVENTS_MAX ? WATCHED_EVENTS_MAX : g_watchedEventCount;
		MemCopy16(resp + 3, g_watchedEventCodes, len);
		if (len < WATCHED_EVENTS_MAX)
			MemFill(resp + 3 + len, 0xFF, WATCHED_EVENTS_MAX - len);
	}
	crc = Modbus_CRC16(resp, resp[2] + 3);
	resp[n + 3] = crc >> 8;
	resp[n + 4] = crc;
	n = resp[2] + 5;
	return n;
}

/* 0x37240 - FC 0x35: read g_sofarFc36Value */
uint8_t Sofar_Fn35_Handler(uint8_t *req, uint8_t *resp)
{
	uint8_t n;
	uint16_t crc;
	if (Modbus_CrcMismatch(req, MB_HEAD_LEN))
		return 0;
	n = 1;
	resp[0] = g_modbusAddr;
	resp[1] = MBFN_35;
	resp[2] = n;
	resp[3] = g_sofarFc36Value;
	crc = Modbus_CRC16(resp, resp[2] + 3);
	resp[n + 3] = crc >> 8;
	resp[n + 4] = crc;
	n = resp[2] + 5;
	return n;
}

/* 0x504E0 - FC 0x21: write registers 0x2000..0x200F (data handed to Sofar_Fn21_StoreSerial), echo */
uint8_t Sofar_Fn21_WriteSerial(uint8_t *req, uint8_t *resp)
{
	uint16_t n;
	uint16_t reg;
	uint8_t len;
	n = req[4];
	n <<= 8;
	n |= req[5];
	len = MB_HEAD_LEN + n * 2;
	if (Modbus_CrcMismatch(req, len))
		return 0;
	len = n * 2;
	reg = req[2];
	reg <<= 8;
	reg |= req[3];
	if (reg >= REG_DEVINFO_FIRST && reg <= REG_DEVINFO_LAST) {
		if (reg + n > REG_DEVINFO_LAST + 1)
			return 0;
		Sofar_Fn21_StoreSerial(req + MB_HEAD_LEN);
	} else {
		return 0;
	}
	len = len + MB_REQ_LEN;
	MemCopy16(resp, req, len);
	return len;
}

/* 0x5038C - FC 0x07: write registers 0x3000..0x301F = DSP parameter block 0x3A, echo */
uint8_t Sofar_Fn07_WriteParam3A(uint8_t *req, uint8_t *resp)
{
	uint16_t n;
	uint16_t reg;
	uint8_t len;
	uint8_t r;
	n = req[4];
	n <<= 8;
	n |= req[5];
	len = MB_HEAD_LEN + n * 2;
	if (Modbus_CrcMismatch(req, len))
		return 0;
	len = n * 2;
	reg = req[2];
	reg <<= 8;
	reg |= req[3];
	if (reg >= REG_PARAM_3A_FIRST && reg <= REG_PARAM_3A_LAST) {
		if (reg + n > REG_PARAM_3A_LAST + 1)
			return 0;
	} else {
		return 0;
	}
	r = ILink_WriteParam3ALocked(req + MB_HEAD_LEN);
	if (r)
		return 0;
	len = len + MB_REQ_LEN;
	MemCopy16(resp, req, len);
	return len;
}

/* 0x50412 - FC 0x51: write one of the settings blocks 0x6000..0x6004, echo */
uint8_t Sofar_Fn51_SetEnergyHistory(uint8_t *req, uint8_t *resp)
{
	uint8_t len;
	uint16_t reg;
	uint8_t r = 0;
	reg = req[2];
	reg <<= 8;
	reg |= req[3];
	len = req[5] + MB_HEAD_LEN;
	if (Modbus_CrcMismatch(req, len))
		return 0;
	switch (reg) {
	case REG_ENERGY_HOURS: r = Energy_SetHourly(req + 5); break;
	case REG_ENERGY_DAYS: r = Energy_SetDaily(req + 5); break;
	case REG_ENERGY_MONTHS: r = Energy_SetMonthly(req + 5); break;
	case REG_ENERGY_TOTAL: r = Energy_SetTotal(req + 5); break;
	case REG_ENERGY_YEARS: r = Energy_SetYearly(req + 4); break;
	default: r = 1;
	}
	if (r)
		return 0;
	len = req[5] + MB_REQ_LEN;
	MemCopy16(resp, req, len);
	return len;
}

/* 0x3684C - FC 0x40: set the country code [5] (some codes are refused; codes 1/15/23/32 and
 * 50..99 become 0x83 unless the serial number starts with 'Z'); echo 8 */
uint8_t Sofar_Fn40_SetCountry(uint8_t *req, uint8_t *resp)
{
	uint8_t cc;
	uint8_t n = 0;
	if (Modbus_CrcMismatch(req, MB_HEAD_LEN))
		return 0;
	if (req[5] > COUNTRY_AU_VIC && req[5] < COUNTRY_AU_SA)
		return 0;
	cc = req[5];
	if (g_productSN[0] != SERIAL_AZZURRO && COUNTRY_HIDDEN(cc))
		cc = COUNTRY_REFUSED;
	if (cc >= COUNTRY_REPEAT_FIRST && cc <= COUNTRY_REPEAT_LAST)
		cc = COUNTRY_REFUSED;
	if (cc >= COUNTRY_LIST_SKIP_FIRST && cc < COUNTRY_AUSTRALIA_B)
		return 0;
	if (cc > COUNTRY_AUSTRALIA_C && cc <= COUNTRY_RESERVED_LAST)
		return 0;
	if (cc >= COUNTRY_AU_SA && cc <= COUNTRY_AU_HORIZON)
		return 0;
	if (cc < COUNTRY_COUNT && COUNTRY_NOT_UNUSED(cc)) {
		g_countryCode = cc;
		CountryCode_Save();
		LogicIf_Default();
		n = MB_REQ_LEN;
	} else {
		n = 0;
	}
	return n;
}

/* 0x419EC - FC 0x60: read a record from the SD card logs: register 0x7000 / 0x7002 (48 bytes)
 * or 0x7001 (62 bytes); 1 from the reader = not found, no reply */
/* NOT 1:1 (Sofar_Fn60_ReadSdRecord): the result r and crc are in r8 / r9 swapped (original: r in r9, crc in r8). Both are callee-saved, pushed and popped by the same push / pop, and every instruction is the original with r8 and r9 exchanged (tools/deadregs.py --rename r8:r9 SAFE) */
uint8_t Sofar_Fn60_ReadSdRecord(uint8_t *req, uint8_t *resp)
{
	uint8_t n;
	uint16_t reg;
	uint16_t crc;
	uint8_t r = 0;
	if (Modbus_CrcMismatch(req, 7))
		return 0;
	/* CE_MODIFIED: no answer while an update has the card, or with no card in the slot (FatFs would retry
	 * SD_Init for about a second and the RS485 or Wi-Fi task would stand still; original: no such tests).
	 * Not protected: from the RS485 task (priority 7) the read can cut into Task08's energy CSV line or
	 * Task09's card check (event lines are locked); from the Wi-Fi task (10) those, and event lines, can
	 * cut into the read. They share the one file object g_logFile and FatFs has no locking, so a file
	 * can be damaged. As in Sofar's firmware. Accepted: no known client sends 0x60, and a scheduler
	 * lock for every card access held the RS485 task up about 90 ms every 10 s (the card check). A safe
	 * version (a busy flag; this read locked, answering exception 6 while the flag is set) was built
	 * and set aside. */
	if (CE_Card_Taken() || g_invStatus.armFaults.sdFault)
		return 0;
	reg = req[2];
	reg <<= 8;
	reg |= req[3];
	switch (reg) {
	case REG_SD_DAY:
		r = Log_ReadDayFile(req + 4, resp + 3);
		if (r == 1)
			return 0;
		n = MBLEN_ENERGY_HOURS;
		break;
	case REG_SD_MONTH:
		r = Log_ReadMonthFile(req + 4, resp + 3);
		if (r == 1)
			return 0;
		n = MBLEN_ENERGY_DAYS;
		break;
	case REG_SD_YEAR:
		r = Log_ReadYearFile(req + 4, resp + 3);
		if (r == 1)
			return 0;
		n = MBLEN_ENERGY_MONTHS;
		break;
	default:
		return 0;
	}
	resp[0] = g_modbusAddr;
	resp[1] = MBFN_READ_SD_RECORD;
	resp[2] = n;
	crc = Modbus_CRC16(resp, resp[2] + 3);
	resp[n + 3] = crc >> 8;
	resp[n + 4] = crc;
	n = resp[2] + 5;
	return n;
}
