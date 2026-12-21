/* 0x34E80 - Sofar FC 0x61 handler (own file: g_bms seen as a struct here). */
#include <stdint.h>
#include "me3k_enums.h"
#include "me3k/modbus.h"
#include "me3k/util.h"
#include "me3k/bms.h"
#include "me3k/clock.h"
#include "me3k/battery.h"

/* 0x34E80 - Sofar FC 0x61 (registers 0xA070..0xA083): time stamp (packed binary), BMS and Pylon
 * battery data */
/* NO BIN MATCH, SAME EFFECT (Sofar_Fn61_BatteryData): same size; r0/r1 phase of the tx[n++] index temporaries, and asr vs lsr before a strb (only the low byte is stored) */
uint8_t Sofar_Fn61_BatteryData(uint8_t *rx, uint8_t *tx)
{
	uint8_t n;
	uint32_t t;
	uint16_t crc;
	uint16_t reg;
	uint16_t cnt;

	cnt = rx[5] | rx[4] << 8;
	if (cnt > 20)
		return 0;
	if (Modbus_CrcMismatch(rx, MB_HEAD_LEN))
		return 0;
	reg = rx[3] | rx[2] << 8;
	if (reg >= REG_BATT_DATA_FIRST && reg <= REG_BATT_DATA_LAST) {
	n = cnt * 2;
	tx[0] = rx[0];
	tx[1] = rx[1];
	tx[2] = n;
	n = 3;
	t = BcdToBin(g_clockBcd.sec) | BcdToBin(g_clockBcd.min) << 6 | BcdToBin(g_clockBcd.hour) << 12
		| BcdToBin(g_clockBcd.day) << 17 | BcdToBin(g_clockBcd.month) << 22 | BcdToBin(g_clockBcd.year) << 26;
	tx[n++] = t >> 24 & 0xFF;      /* fixes the first store (+0x9A) */
	tx[n++] = (uint8_t)(t >> 16);
	tx[n++] = (uint8_t)(t >> 8);
	tx[n++] = t;
	tx[n++] = (unsigned)g_bms.ver >> 8;
	tx[n++] = (uint8_t)g_bms.ver;
	MemCopy16(tx + n, g_bmsMfrName, 8);
	n += 8;
	tx[n++] = (unsigned)g_bms.x3a >> 8;
	tx[n++] = (uint8_t)g_bms.x3a;
	tx[n++] = (unsigned)g_bms.x3c >> 8;
	tx[n++] = (uint8_t)g_bms.x3c;
	tx[n++] = g_bms.modules;
	tx[n++] = g_bms.b37;
	tx[n++] = (unsigned)g_bms.x3e >> 8;
	tx[n++] = (uint8_t)g_bms.x3e;
	tx[n++] = (unsigned)g_pylonCan.voltage >> 8;
	tx[n++] = (uint8_t)g_pylonCan.voltage;
	tx[n++] = (unsigned)g_pylonCan.current >> 8;
	tx[n++] = (uint8_t)g_pylonCan.current;
	tx[n++] = (unsigned)g_pylonCan.temp >> 8;
	tx[n++] = (uint8_t)g_pylonCan.temp;
	tx[n++] = (unsigned)g_pylonCan.soc >> 8;
	tx[n++] = (uint8_t)g_pylonCan.soc;
	tx[n++] = (unsigned)g_bms.soh >> 8;
	tx[n++] = (uint8_t)g_bms.soh;
	tx[n++] = (unsigned)INFO_REG(INFOREG_BATT_FAULT2) >> 8;
	tx[n++] = (uint8_t)INFO_REG(INFOREG_BATT_FAULT2);
	tx[n++] = (unsigned)INFO_REG(INFOREG_BATT_FAULT3) >> 8;
	tx[n++] = (uint8_t)INFO_REG(INFOREG_BATT_FAULT3);
	tx[n++] = (unsigned)INFO_REG(INFOREG_BATT_FAULT4) >> 8;
	tx[n++] = (uint8_t)INFO_REG(INFOREG_BATT_FAULT4);
	tx[n++] = (unsigned)INFO_REG(INFOREG_BATT_FAULT5) >> 8;
	tx[n++] = (uint8_t)INFO_REG(INFOREG_BATT_FAULT5);
	crc = Modbus_CRC16(tx, n);
	tx[n++] = crc >> 8;
	tx[n++] = crc;
	} else {
		return 0;
	}
	return n;
}
