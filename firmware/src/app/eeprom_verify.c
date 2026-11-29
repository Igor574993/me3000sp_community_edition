/* EEPROM read-back compare (0x22588), part of the I2C EEPROM code in eeprom.c. In its own file
 * because the function returns int here while Eeprom_Write uses it through a u8 prototype (the
 * caller has no narrowing, the callee no uxtb). */
#include <stdint.h>
#include <stdlib.h>

#define u8  uint8_t
#define u16 uint16_t

typedef struct os_event OS_EVENT;
extern void OSMutexPend(OS_EVENT *pevent, u16 timeout, u8 *err);
extern u8 OSMutexPost(OS_EVENT *pevent);
extern OS_EVENT *g_mtx0;
extern void I2cEe_Ack(void);
extern u8   I2cEe_ReadByte(void);
extern void I2cEe_Nack(void);
extern int  I2cEe_WriteByte(u8 b);
extern void I2cEe_Start(void);
extern void I2cEe_Stop(void);
extern void I2cEe_Restart(void);

/* 0x22588 - compare len bytes at addr with src; 1 = different or bus error */
/* NO BIN MATCH, SAME EFFECT (Eeprom_VerifyWrite): same size; only the order of 'mov r0,r9' (free argument) and 'ldr r10,[sp]' (return value) before free() is swapped */
int Eeprom_VerifyWrite(const u8 *src, u16 addr, u16 len)
{
	u8 err;
	volatile int bad = 0;
	u8 *buf, *p;
	u8 v;
	int ret;
	u16 n = len;
	buf = malloc(n);
	if (len == 0)
	{
		free(buf);
		return 0;
	}
	p = buf;
	OSMutexPend(g_mtx0, 0, &err);
	I2cEe_Restart();
	if (I2cEe_WriteByte(0xA0) == 0 && I2cEe_WriteByte(addr >> 8) == 0 && I2cEe_WriteByte(addr) == 0)
	{
		I2cEe_Start();
		if (I2cEe_WriteByte(0xA1) == 0)
		{
			do
			{
				v = I2cEe_ReadByte();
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
