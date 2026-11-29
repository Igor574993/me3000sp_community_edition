/* I2C EEPROM (24C256-style, device 0xA0, 64-byte pages, write protect on P1.30), 0x22310..0x22633
 * and Eeprom_ReadRaw (0x551B8). Uses the bit-banged bus in i2c_soft.c; g_mtx0 guards the bus. */
#include <stdint.h>
#include <stdlib.h>

#define u8  uint8_t
#define u16 uint16_t

typedef struct os_event OS_EVENT;
extern void OSMutexPend(OS_EVENT *pevent, u16 timeout, u8 *err);
extern u8 OSMutexPost(OS_EVENT *pevent);
extern void OSTimeDly(u16 ticks);
extern OS_EVENT *g_mtx0;
extern void SoftDelay(u16 n);

extern void I2cEe_Ack(void);     /* ACK */
extern u8   I2cEe_ReadByte(void);     /* read byte (defined returning int) */
extern void I2cEe_Nack(void);     /* NACK */
extern int  I2cEe_WriteByte(u8 b);     /* write byte */
extern void I2cEe_Start(void);     /* START */
extern void I2cEe_Stop(void);     /* STOP */
extern void I2cEe_Restart(void);     /* STOP + START */
extern u8 Bcd_IsInvalid(u8 b);       /* 1 = not valid BCD */
u8 Eeprom_Write(const void *src, u16 addr, u16 len);
/* NO BIN MATCH, SAME EFFECT (Eeprom_FillPage): branch layout of the write loop exit differs (original: shared cbnz target with 'nop; b; nop'), 4 bytes larger */
extern u8 Eeprom_FillPage(u16 addr, u8 n, u8 v);           /* 0x2238C below */
extern u8 Eeprom_VerifyWrite(const u8 *src, u16 addr, u16 len);  /* 0x22588 eeprom_verify.c (defined there returning int) */

typedef struct {
	volatile uint32_t FIODIR;
	uint32_t RESERVED0[3];
	volatile uint32_t FIOMASK;
	volatile uint32_t FIOPIN;
	volatile uint32_t FIOSET;
	volatile uint32_t FIOCLR;
} GPIO_T;
#define GPIO1 ((GPIO_T *)0x2009C020)
#define EE_WP (1 << 30)

typedef struct {
	u8 f0 : 5;
	u8 badBcd : 1;      /* bit 5: a byte read from the EEPROM was not valid BCD */
	u8 f6 : 2;
} EeFlags_t;
extern EeFlags_t g_stateFlags;   /* 0x100014B0 */

/* 0x551B8 - read len bytes from addr */
u8 Eeprom_ReadRaw(u8 *dst, u16 addr, u16 len)
{
	u8 err = 0;
	u8 v;
	if (len == 0)
		return 0;
	OSMutexPend(g_mtx0, 0, &err);
	g_stateFlags.badBcd = 0;
	I2cEe_Restart();
	if (I2cEe_WriteByte(0xA0) == 0 && I2cEe_WriteByte(addr >> 8) == 0 && I2cEe_WriteByte(addr) == 0)
	{
		I2cEe_Start();
		if (I2cEe_WriteByte(0xA1) == 0)
		{
			do
			{
				v = I2cEe_ReadByte();
				if (Bcd_IsInvalid(v))
					g_stateFlags.badBcd = 1;
				*dst++ = v;
				if (len != 1)
					I2cEe_Ack();
			} while (--len);
			I2cEe_Nack();
			I2cEe_Stop();
			OSMutexPost(g_mtx0);
			return 0;
		}
	}
	I2cEe_Stop();
	OSMutexPost(g_mtx0);
	return 1;
}

/* 0x22310 - read with 3 tries; 0 = ok */
u8 Eeprom_Read(void *dst, u16 addr, u16 len)
{
	u8 retry = 0;
	if (len == 0)
		return 0;
	while (retry < 3)
	{
		if (Eeprom_ReadRaw(dst, addr, len) == 0)
			return 0;
		retry++;
		OSTimeDly(2);
	}
	return 1;
}

/* 0x22348 - fill len bytes from addr with v, page by page */
u8 Eeprom_Fill(u16 addr, u16 len, u8 v)
{
	u16 k;
	while (len)
	{
		k = addr & 0x3F;
		if (len + k > 64)
			k = 64 - k;
		else
			k = len;
		if (Eeprom_FillPage(addr, k, v))
			return 1;
		addr += k;
		len -= k;
	}
	return 0;
}

/* 0x224E8 - write n bytes inside one page */
u8 Eeprom_WritePage(const u8 *src, u16 addr, u8 n)
{
	u8 err;
	GPIO1->FIOCLR |= EE_WP;
	OSMutexPend(g_mtx0, 0, &err);
	I2cEe_Restart();
	if (I2cEe_WriteByte(0xA0) == 0 && I2cEe_WriteByte(addr >> 8) == 0 && I2cEe_WriteByte(addr) == 0)
	{
		do
		{
			if (I2cEe_WriteByte(*src++))
				goto fail;
		} while (--n);
		I2cEe_Stop();
		OSMutexPost(g_mtx0);
		SoftDelay(5);
		GPIO1->FIOSET |= EE_WP;
		return 0;
	}
fail:
	I2cEe_Stop();
	OSMutexPost(g_mtx0);
	SoftDelay(5);
	GPIO1->FIOSET |= EE_WP;
	return 1;
}

/* 0x22414 - check the EEPROM marker 0xAA55 at 0x7FFE (write it once); 1 = not working */
u8 Eeprom_CheckMarker(void)
{
	u16 v = 0x55AA;
	Eeprom_Read(&v, 0x7FFE, 2);
	if (v != 0xAA55)
	{
		v = 0xAA55;
		Eeprom_Write(&v, 0x7FFE, 2);
		v = 0x55AA;
		Eeprom_Read(&v, 0x7FFE, 2);
		if (v != 0xAA55)
			return 1;
	}
	return 0;
}

/* 0x2246A - write page by page and verify; up to 3 tries; 0 = ok */
u8 Eeprom_Write(const void *src, u16 addr, u16 len)
{
	u16 k;
	u8 ret, retry;
	u16 n0, a0;
	const u8 *s0;
	ret = 1;
	n0 = len;
	a0 = addr;
	s0 = src;
	retry = 3;
	do
	{
		len = n0;
		addr = a0;
		src = s0;
		while (len)
		{
			k = addr & 0x3F;
			if (len + k > 64)
				k = 64 - k;
			else
				k = len;
			if (Eeprom_WritePage(src, addr, k))
				break;
			src = (const u8 *)src + k;
			addr += k;
			len -= k;
		}
		retry--;
		if (len == 0)
			ret = Eeprom_VerifyWrite(s0, a0, n0);
	} while (ret == 1 && retry > 0);
	return ret;
}

/* 0x2238C - fill n bytes inside one page with v */
u8 Eeprom_FillPage(u16 addr, u8 n, u8 v)
{
	u8 err;
	u8 ret = 0;
	OSMutexPend(g_mtx0, 0, &err);
	GPIO1->FIOCLR |= EE_WP;
	I2cEe_Restart();
	do
	{
		if (I2cEe_WriteByte(0xA0))
			break;
		if (I2cEe_WriteByte(addr >> 8))
			break;
		if (I2cEe_WriteByte(addr))
			break;
		do
		{
			if (I2cEe_WriteByte(v))
			{
				ret = 1;
				break;
			}
		} while (--n);
	} while (0);
	I2cEe_Stop();
	OSMutexPost(g_mtx0);
	SoftDelay(5);
	GPIO1->FIOSET |= EE_WP;
	return ret;
}
