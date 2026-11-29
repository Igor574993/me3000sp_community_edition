/* Sofar Modbus read handlers (0x3560C FC 0x48, 0x35E34 FC 0x45). */
#include <stdint.h>

extern uint8_t Modbus_CrcMismatch(uint8_t *buf, uint8_t len);
extern uint16_t Modbus_CRC16(uint8_t *puchMsg, uint8_t usDataLen);

extern uint8_t g_modbusAddr, g_sofarFc46Value;   /* 0x2007C0EC */
extern uint16_t g_sofarFc47Value;   /* 0x2007C0F6 */

/* 0x3560C - FC 0x48: read the 16-bit value g_sofarFc47Value */
uint8_t Sofar_Fn48_Handler(uint8_t *req, uint8_t *resp)
{
	uint16_t crc;
	uint8_t len;
	if (Modbus_CrcMismatch(req, 6))
		return 0;
	resp[0] = g_modbusAddr;
	resp[1] = 0x48;
	resp[2] = 2;
	resp[3] = g_sofarFc47Value >> 8;
	resp[4] = g_sofarFc47Value;
	crc = Modbus_CRC16(resp, 5);
	resp[5] = crc >> 8;
	resp[6] = crc;
	len = 7;
	return len;
}

/* 0x35E34 - FC 0x45: read the byte g_sofarFc46Value */
uint8_t Sofar_Fn45_Handler(uint8_t *req, uint8_t *resp)
{
	uint16_t crc;
	uint8_t len;
	if (Modbus_CrcMismatch(req, 6))
		return 0;
	resp[0] = g_modbusAddr;
	resp[1] = 0x45;
	resp[2] = 1;
	resp[3] = g_sofarFc46Value;
	crc = Modbus_CRC16(resp, 4);
	resp[4] = crc >> 8;
	resp[5] = crc;
	len = 6;
	return len;
}
extern uint8_t Sofar_Fn62_Record(uint8_t *req, uint8_t *resp, uint8_t block);   /* 0x35A50 */

/* 0x3598A - FC 0x62: read up to 44 registers from one of six 0x40-register blocks at 0xA0B0..0xA21B */
uint8_t Sofar_Fn62_Handler(uint8_t *req, uint8_t *resp)
{
	uint16_t reg;
	uint8_t block;
	uint16_t cnt;
	uint8_t len;
	cnt = (req[4] << 8) | req[5];
	if (cnt > 44)
		return 0;
	reg = (req[2] << 8) | req[3];
	if (reg >= 0xA0B0 && reg <= 0xA21B)
	{
		if (reg >= 0xA0B0 && reg <= 0xA0DB)
			block = 0;
		else if (reg >= 0xA0F0 && reg <= 0xA11B)
			block = 1;
		else if (reg >= 0xA130 && reg <= 0xA15B)
			block = 2;
		else if (reg >= 0xA170 && reg <= 0xA19B)
			block = 3;
		else if (reg >= 0xA1B0 && reg <= 0xA1DB)
			block = 4;
		else if (reg >= 0xA1F0 && reg <= 0xA21B)
			block = 5;
		else
			return 0;
		len = Sofar_Fn62_Record(req, resp, block);
	}
	else
		return 0;
	return len;
}
extern uint8_t Modbus_ReadHoldingReg(uint16_t *val, uint16_t reg);

/* 0x34A34 - FC 0x03 for the extended register map: up to 149 registers, exception 0x83 on error */
uint8_t Modbus_Fn03_ReadRegsExt(uint8_t *resp, uint16_t reg, uint16_t cnt)
{
	uint16_t v;
	uint16_t i;
	uint16_t crc;
	uint8_t len;
	uint8_t err = 0;
	if (cnt >= 150)
		goto fail;
	for (i = 0; i < cnt; i++)
	{
		err = Modbus_ReadHoldingReg(&v, reg + i);
		if (err != 0)
			goto fail;
		resp[i * 2 + 3] = v >> 8;
		resp[i * 2 + 4] = v;
	}
	resp[0] = g_modbusAddr;
	resp[1] = 3;
	len = cnt * 2;
	resp[2] = len;
	crc = Modbus_CRC16(resp, resp[2] + 3);
	resp[len + 3] = crc >> 8;
	resp[len + 4] = crc;
	len = len + 5;
	return len;
fail:
	resp[0] = g_modbusAddr;
	resp[1] = 0x83;
	resp[2] = err;
	crc = Modbus_CRC16(resp, 3);
	resp[3] = crc >> 8;
	resp[4] = crc;
	len = 5;
	return len;
}