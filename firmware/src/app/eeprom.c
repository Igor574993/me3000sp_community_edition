/* I2C EEPROM (24C256-style, device 0xA0, 64-byte pages, write protect on P1.30), 0x22310..0x22633
 * and Eeprom_ReadRaw (0x551B8). Uses the bit-banged bus in i2c_soft.c; g_mtx0 guards the bus.
 * CE_MODIFIED: the clock chip on the same two pins takes g_mtx0 too (Rtc_ReadRegs, Rtc_WriteRegs, Rtc_WriteReg,
 * Pcf8563_ReadTime), and a page write keeps it until the EEPROM has stored the page (5 ms, no answer meanwhile).
 * tools/eebuscut.py tries both on a model of the two chips. */
#include <stdint.h>
#include <stdlib.h>
#include "me3k/eeprom.h"
#include "me3k/util.h"
#include "me3k/as_built.h"
#include "me3k/os.h"
#include "LPC17xx.h"
ME3K_AS_BUILT(uint8_t, I2cEe_ReadByte_u8, I2cEe_ReadByte, (void));   /* defined returning int; see me3k/as_built.h */
ME3K_AS_BUILT(uint8_t, Eeprom_VerifyWrite_u8, Eeprom_VerifyWrite, (const uint8_t *src, uint16_t addr, uint16_t len));   /* defined returning int; see me3k/as_built.h */

/* NO BIN MATCH, SAME EFFECT (Eeprom_FillPage, before the CE change): branch layout of the write loop exit differs (original: shared cbnz target with 'nop; b; nop'), 4 bytes larger */

#define EE_WP (1 << 30)

/* 0x551B8 - read len bytes from addr */
uint8_t Eeprom_ReadRaw(uint8_t *dst, uint16_t addr, uint16_t len)
{
	uint8_t err = 0;
	if (len == 0)
		return 0;
	OSMutexPend(g_mtx0, 0, &err);
	/* CE_MODIFIED: the original cleared g_stateFlags.b0.badBcd here and set it for a byte that is no BCD number. Nobody
	 * reads it, and such a write (load, change, store) could undo a bit the timer interrupt had just set in b0 */
	I2cEe_Restart();
	if (I2cEe_WriteByte(EECHIP_I2C_WRITE) == 0 && I2cEe_WriteByte(addr >> 8) == 0 && I2cEe_WriteByte(addr) == 0)
	{
		I2cEe_Start();
		if (I2cEe_WriteByte(EECHIP_I2C_READ) == 0)
		{
			do
			{
				*dst++ = I2cEe_ReadByte_u8();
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
uint8_t Eeprom_Read(void *dst, uint16_t addr, uint16_t len)
{
	uint8_t retry = 0;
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
uint8_t Eeprom_Fill(uint16_t addr, uint16_t len, uint8_t v)
{
	uint16_t k;
	while (len)
	{
		k = addr & (EECHIP_PAGE - 1);
		if (len + k > EECHIP_PAGE)
			k = EECHIP_PAGE - k;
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
uint8_t Eeprom_WritePage(const uint8_t *src, uint16_t addr, uint8_t n)
{
	uint8_t err;
	OSMutexPend(g_mtx0, 0, &err);
	LPC_GPIO1->FIOCLR = EE_WP;   /* CE_MODIFIED: after the lock (original: before it), a plain store */
	I2cEe_Restart();
	if (I2cEe_WriteByte(EECHIP_I2C_WRITE) == 0 && I2cEe_WriteByte(addr >> 8) == 0 && I2cEe_WriteByte(addr) == 0)
	{
		do
		{
			if (I2cEe_WriteByte(*src++))
				goto fail;
		} while (--n);
		I2cEe_Stop();
		SoftDelay(5);
		LPC_GPIO1->FIOSET = EE_WP;   /* CE_MODIFIED: a plain store (original: |=, docs/building.md) */
		OSMutexPost(g_mtx0);   /* CE_MODIFIED: the original gave the lock back before the 5 ms: another task then read FF as good */
		return 0;
	}
fail:
	I2cEe_Stop();
	SoftDelay(5);
	LPC_GPIO1->FIOSET = EE_WP;   /* CE_MODIFIED: a plain store (original: |=, docs/building.md) */
	OSMutexPost(g_mtx0);   /* CE_MODIFIED: as above */
	return 1;
}

/* 0x22414 - check the EEPROM marker 0xAA55 at 0x7FFE (write it once); 1 = not working */
uint8_t Eeprom_CheckMarker(void)
{
	uint16_t v = 0x55AA;
	Eeprom_Read(&v, EE_MARKER, 2);
	if (v != EE_MARKER_VALUE)
	{
		v = EE_MARKER_VALUE;
		Eeprom_Write(&v, EE_MARKER, 2);
		v = 0x55AA;
		Eeprom_Read(&v, EE_MARKER, 2);
		if (v != EE_MARKER_VALUE)
			return 1;
	}
	return 0;
}

/* 0x2246A - write page by page and verify; up to 3 tries; 0 = ok */
uint8_t Eeprom_Write(const void *src, uint16_t addr, uint16_t len)
{
	uint16_t k;
	uint8_t ret, retry;
	uint16_t n0, a0;
	const uint8_t *s0;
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
			k = addr & (EECHIP_PAGE - 1);
			if (len + k > EECHIP_PAGE)
				k = EECHIP_PAGE - k;
			else
				k = len;
			if (Eeprom_WritePage(src, addr, k))
				break;
			src = (const uint8_t *)src + k;
			addr += k;
			len -= k;
		}
		retry--;
		if (len == 0)
			ret = Eeprom_VerifyWrite_u8(s0, a0, n0);
	} while (ret == 1 && retry > 0);
	return ret;
}

/* 0x2238C - fill n bytes inside one page with v */
uint8_t Eeprom_FillPage(uint16_t addr, uint8_t n, uint8_t v)
{
	uint8_t err;
	uint8_t ret = 0;
	OSMutexPend(g_mtx0, 0, &err);
	LPC_GPIO1->FIOCLR = EE_WP;   /* CE_MODIFIED: a plain store */
	I2cEe_Restart();
	do
	{
		if (I2cEe_WriteByte(EECHIP_I2C_WRITE))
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
	SoftDelay(5);
	LPC_GPIO1->FIOSET = EE_WP;   /* CE_MODIFIED: a plain store (original: |=, docs/building.md) */
	OSMutexPost(g_mtx0);   /* CE_MODIFIED: after the 5 ms, as in Eeprom_WritePage */
	return ret;
}
