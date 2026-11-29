/* Sofar application code: Modbus frame CRC check.
 * Must live in a different file from Modbus_CRC16: when the callee is visible in the same
 * compilation unit armcc drops the stack-alignment pad register (r8) that the firmware has. */
#include <stdint.h>

extern uint16_t Modbus_CRC16(uint8_t *puchMsg, uint8_t usDataLen);

/* 0x0001BD16 - returns 0 if the CRC stored after len bytes matches, 1 otherwise. */
uint8_t Modbus_CrcMismatch(uint8_t *buf, uint8_t len)
{
	uint16_t crc;
	uint16_t rxCrc;

	crc = Modbus_CRC16(buf, len);
	rxCrc = buf[len];
	rxCrc <<= 8;
	rxCrc |= buf[len + 1];
	if (crc == rxCrc)
	{
		return 0;
	}
	return 1;
}
