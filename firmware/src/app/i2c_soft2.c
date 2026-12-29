/* Bit-banged I2C for the clock chip (0x4D034..0x4D273): SDA = P0.27, SCL = P0.28.
 * Every body is one do { } while (0) block (in the original a nop at its start; the return inside it), which
 * looks like the original was written with block macros. The 5 us delay (0x53C32) lives in
 * another file. */
#include <stdint.h>
#include "me3k/clock.h"
#include "me3k/util.h"
#include "LPC17xx.h"


#define SDA (1 << 27)
#define SCL (1 << 28)

#define DELAY() Delay5us()

/* 0x4D034 - ACK: SDA low, one SCL pulse */
void I2cRtc_Ack(void)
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

/* 0x4D07C - read a byte, MSB first */
int I2cRtc_ReadByte(void)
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

/* 0x4D0CC - NACK: SDA high, one SCL pulse */
void I2cRtc_Nack(void)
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

/* 0x4D114 - write a byte, MSB first, then clock the ACK bit (not checked: returns 0) */
uint8_t I2cRtc_WriteByte(uint8_t b)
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

/* 0x4D1AC - START: SDA falls while SCL is high */
void I2cRtc_Start(void)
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

/* 0x4D21C - STOP: SDA rises while SCL is high */
void I2cRtc_Stop(void)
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

/* 0x4D20C - STOP, delay, START */
void I2cRtc_Restart(void)
{
	I2cRtc_Stop();
	DELAY();
	I2cRtc_Start();
}

