/* Bit-banged I2C for the EEPROM (0x21F3C..0x22175): SDA = P0.27, SCL = P0.28.
 * Every body is one do { } while (0) block (in the original a nop at its start; the return inside it), which
 * looks like the original was written with block macros. The 5 us delay (0x537C8) lives in
 * another file. */
#include <stdint.h>
#include "me3k/eeprom.h"
#include "me3k/util.h"
#include "LPC17xx.h"


#define SDA (1 << 27)
#define SCL (1 << 28)

#define DELAY() Delay5us_b()

/* 0x21F3C - ACK: SDA low, one SCL pulse */
void I2cEe_Ack(void)
{
	do
	{
		LPC_GPIO0->FIODIR |= SDA;
		LPC_GPIO0->FIOCLR |= SDA;
		DELAY();
		LPC_GPIO0->FIOSET |= SCL;
		DELAY();
		LPC_GPIO0->FIOCLR |= SCL;
		DELAY();
	} while (0);
}

/* 0x21F84 - read a byte, MSB first */
int I2cEe_ReadByte(void)
{
	int mask, v;
	do
	{
		mask = 0x80;
		v = 0;
		LPC_GPIO0->FIODIR &= ~SDA;
		do
		{
			LPC_GPIO0->FIOSET |= SCL;
			DELAY();
			if (LPC_GPIO0->FIOPIN & SDA)
				v |= mask;
			LPC_GPIO0->FIOCLR |= SCL;
			DELAY();
			mask >>= 1;
		} while (mask != 0);
		return v;
	} while (0);
}

/* 0x21FD4 - NACK: SDA high, one SCL pulse */
void I2cEe_Nack(void)
{
	do
	{
		LPC_GPIO0->FIODIR |= SDA;
		LPC_GPIO0->FIOSET |= SDA;
		DELAY();
		LPC_GPIO0->FIOSET |= SCL;
		DELAY();
		LPC_GPIO0->FIOCLR |= SCL;
		DELAY();
	} while (0);
}

/* 0x2201C - write a byte, MSB first, then clock the ACK bit (not checked: returns 0) */
int I2cEe_WriteByte(uint8_t b)
{
	do
	{
		int mask = 0x80, d = b;
		LPC_GPIO0->FIODIR |= SDA;
		do
		{
			if (mask & d)
				LPC_GPIO0->FIOSET |= SDA;
			else
				LPC_GPIO0->FIOCLR |= SDA;
			DELAY();
			LPC_GPIO0->FIOSET |= SCL;
			DELAY();
			LPC_GPIO0->FIOCLR |= SCL;
			mask >>= 1;
		} while (mask != 0);
		LPC_GPIO0->FIODIR &= ~SDA;
		DELAY();
		LPC_GPIO0->FIOSET |= SCL;
		DELAY();
		LPC_GPIO0->FIOPIN;
		d = 0;
		LPC_GPIO0->FIOCLR |= SCL;
		return d;
	} while (0);
}

/* 0x220B4 - START: SDA falls while SCL is high */
void I2cEe_Start(void)
{
	do
	{
		LPC_GPIO0->FIODIR |= SCL;
		LPC_GPIO0->FIODIR |= SDA;
		LPC_GPIO0->FIOSET |= SDA;
		DELAY();
		LPC_GPIO0->FIOSET |= SCL;
		DELAY();
		LPC_GPIO0->FIOCLR |= SDA;
		DELAY();
		LPC_GPIO0->FIOCLR |= SCL;
		DELAY();
	} while (0);
}

/* 0x22124 - STOP: SDA rises while SCL is high */
void I2cEe_Stop(void)
{
	do
	{
		LPC_GPIO0->FIODIR |= SDA;
		LPC_GPIO0->FIOCLR |= SCL;
		DELAY();
		LPC_GPIO0->FIOCLR |= SDA;
		DELAY();
		LPC_GPIO0->FIOSET |= SCL;
		DELAY();
		LPC_GPIO0->FIOSET |= SDA;
		DELAY();
	} while (0);
}

/* 0x22114 - STOP, delay, START */
void I2cEe_Restart(void)
{
	I2cEe_Stop();
	DELAY();
	I2cEe_Start();
}

