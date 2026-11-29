/* Bit-banged I2C for the EEPROM (0x4D034..0x22175): SDA = P0.27, SCL = P0.28.
 * Every body is one do { } while (0) block (a nop at its start; the return inside it), which
 * looks like the original was written with block macros. The 5 us delay (0x537C8) lives in
 * another file. */
#include <stdint.h>

#define u8  uint8_t

typedef struct {
	volatile uint32_t FIODIR;
	uint32_t RESERVED0[3];
	volatile uint32_t FIOMASK;
	volatile uint32_t FIOPIN;
	volatile uint32_t FIOSET;
	volatile uint32_t FIOCLR;
} GPIO_T;
#define GPIO0 ((GPIO_T *)0x2009C000)

#define SDA (1 << 27)
#define SCL (1 << 28)

extern void Delay5us(void);     /* 0x53C32 delay 5 us */
#define DELAY() Delay5us()

/* 0x4D034 - ACK: SDA low, one SCL pulse */
void I2cRtc_Ack(void)
{
	do
	{
		GPIO0->FIODIR |= SDA;
		GPIO0->FIOCLR |= SDA;
		DELAY();
		GPIO0->FIOSET |= SCL;
		DELAY();
		GPIO0->FIOCLR |= SCL;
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
		GPIO0->FIODIR &= ~SDA;
		do
		{
			GPIO0->FIOSET |= SCL;
			DELAY();
			if (GPIO0->FIOPIN & SDA)
				v |= mask;
			GPIO0->FIOCLR |= SCL;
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
		GPIO0->FIODIR |= SDA;
		GPIO0->FIOSET |= SDA;
		DELAY();
		GPIO0->FIOSET |= SCL;
		DELAY();
		GPIO0->FIOCLR |= SCL;
		DELAY();
	} while (0);
}

/* 0x4D114 - write a byte, MSB first, then clock the ACK bit (not checked: returns 0) */
int I2cRtc_WriteByte(u8 b)
{
	do
	{
		int mask = 0x80, d = b;
		GPIO0->FIODIR |= SDA;
		do
		{
			if (mask & d)
				GPIO0->FIOSET |= SDA;
			else
				GPIO0->FIOCLR |= SDA;
			DELAY();
			GPIO0->FIOSET |= SCL;
			DELAY();
			GPIO0->FIOCLR |= SCL;
			mask >>= 1;
		} while (mask != 0);
		GPIO0->FIODIR &= ~SDA;
		DELAY();
		GPIO0->FIOSET |= SCL;
		DELAY();
		GPIO0->FIOPIN;
		d = 0;
		GPIO0->FIOCLR |= SCL;
		return d;
	} while (0);
}

/* 0x4D1AC - START: SDA falls while SCL is high */
void I2cRtc_Start(void)
{
	do
	{
		GPIO0->FIODIR |= SCL;
		GPIO0->FIODIR |= SDA;
		GPIO0->FIOSET |= SDA;
		DELAY();
		GPIO0->FIOSET |= SCL;
		DELAY();
		GPIO0->FIOCLR |= SDA;
		DELAY();
		GPIO0->FIOCLR |= SCL;
		DELAY();
	} while (0);
}

/* 0x4D21C - STOP: SDA rises while SCL is high */
void I2cRtc_Stop(void)
{
	do
	{
		GPIO0->FIODIR |= SDA;
		GPIO0->FIOCLR |= SCL;
		DELAY();
		GPIO0->FIOCLR |= SDA;
		DELAY();
		GPIO0->FIOSET |= SCL;
		DELAY();
		GPIO0->FIOSET |= SDA;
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


















