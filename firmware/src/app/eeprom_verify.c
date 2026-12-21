/* EEPROM read-back compare (0x22588), part of the I2C EEPROM code in eeprom.c. In its own file
 * because the function returns int here while Eeprom_Write uses it through a uint8_t prototype (the
 * caller has no narrowing, the callee no uxtb). */
#include <stdint.h>
#include <stdlib.h>
#include "me3k/eeprom.h"
#include "me3k/as_built.h"
#include "me3k/os.h"
ME3K_AS_BUILT(uint8_t, I2cEe_ReadByte_u8, I2cEe_ReadByte, (void));   /* defined returning int; see me3k/as_built.h */

/* 0x22588 - compare len bytes at addr with src; 1 = different or bus error */
/* NO BIN MATCH, SAME EFFECT (Eeprom_VerifyWrite): same size; only the order of 'mov r0,r9' (free argument) and 'ldr r10,[sp]' (return value) before free() is swapped */
int Eeprom_VerifyWrite(const uint8_t *src, uint16_t addr, uint16_t len)
{
	uint8_t err;
	volatile int bad = 0;
	uint8_t *buf, *p;
	uint8_t v;
	int ret;
	uint16_t n = len;
	buf = malloc(n);
	if (len == 0)
	{
		free(buf);
		return 0;
	}
	p = buf;
	OSMutexPend(g_mtx0, 0, &err);
	I2cEe_Restart();
	if (I2cEe_WriteByte(EECHIP_I2C_WRITE) == 0 && I2cEe_WriteByte(addr >> 8) == 0 && I2cEe_WriteByte(addr) == 0)
	{
		I2cEe_Start();
		if (I2cEe_WriteByte(EECHIP_I2C_READ) == 0)
		{
			do
			{
				v = I2cEe_ReadByte_u8();
				*p = v;
				if (*p != *src)
				{
					bad = 1;
					break;
				}
				p++;
				src++;
				if (len != 1)
					I2cEe_Ack();
			} while (--len);
			I2cEe_Nack();
			I2cEe_Stop();
		}
	}
	OSMutexPost(g_mtx0);
	ret = bad;
	free(buf);
	return ret;
}
