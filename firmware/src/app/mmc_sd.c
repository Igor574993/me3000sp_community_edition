/* SD card over SPI: the widely used ALIENTEK-style MMC_SD.c, ported by Sofar to the LPC1768
 * (SSP0, chip select P0.16). 0x49294..0x49857; LogPending_Flush (Sofar, log flush) sits in this range
 * too and is not here yet. */
#ifndef ME3K_SPIN
#define ME3K_SPIN()   /* empty delay loop body (armcc -O0 keeps the loop; gcc\compat.h makes it a barrier) */
#endif
#include "LPC17xx.h"
#include "me3k/events.h"
#include "me3k/hw.h"

#define SD_CS_1   (LPC_GPIO0->FIOSET |= P0_SD_CS)
#define SD_CS_0   (LPC_GPIO0->FIOCLR |= P0_SD_CS)

#define SD_TYPE_MMC   0
#define SD_TYPE_V1    1
#define SD_TYPE_V2    2
#define SD_TYPE_V2HC  4

#define CMD0    0
#define CMD1    1
#define CMD8    8
#define CMD16   16
#define CMD17   17
#define CMD24   24
#define CMD41   41
#define CMD55   55
#define CMD58   58
#define CMD59   59

#define CMD_START       0x40         /* start bits of the command byte */
#define CRC_CMD0        0x95         /* the check sums the card tests before the SPI mode is on */
#define CRC_CMD8        0x87
#define CMD8_ARG        0x1aa        /* 2.7..3.6 V, check pattern AA */
#define ACMD41_HCS      0x40000000   /* the host takes high capacity cards */
#define OCR_CCS         0x40         /* OCR byte 0: high capacity card */

#define R1_READY        0x00
#define R1_IDLE         0x01
#define R1_ILLEGAL_IDLE 0x05         /* illegal command + idle: a version 1 card */

#define TOKEN_DATA      0xFE         /* before a data block */
#define DATA_RESP_MASK  0x1F
#define DATA_RESP_OK    0x05
#define SD_BLOCK        512

#define MSD_RESPONSE_NO_ERROR   0x00
#define MSD_RESPONSE_FAILURE    0xFF

#define RELEASE   1

#define SPI_SPEED_2    0
#define SPI_SPEED_4    1
#define SPI_SPEED_8    2
#define SPI_SPEED_16   3
#define SPI_SPEED_256  4

/* 0x00049294 */
uint8_t SD_GetResponse(uint8_t Response)
{
	uint16_t Count = 0xFFF;
	while ((SPI_ReadWriteByte(0xFF) != Response) && Count) Count--;
	if (Count == 0) return MSD_RESPONSE_FAILURE;
	else return MSD_RESPONSE_NO_ERROR;
}

/* 0x000492BA */
uint8_t SD_Idle_Sta(void)
{
	uint16_t i;
	uint8_t retry;
	for (i = 0; i < 0xf00; i++) ME3K_SPIN();
	for (i = 0; i < 10; i++) SPI_ReadWriteByte(0xFF);
	retry = 0;
	do
	{
		i = SD_SendCommand(CMD0, 0, CRC_CMD0);
		retry++;
	} while ((i != R1_IDLE) && (retry < 200));
	if (retry == 200) return 1;
	return 0;
}

/* 0x00049304 */
uint8_t SD_Init(void)
{
	uint8_t r1;
	uint16_t retry;
	uint8_t buff[6];

	SPI_InitLegacy();
	SSP0_Init();
	SPI_SetSpeed(SPI_SPEED_256);
	SD_CS_1;
	if (SD_Idle_Sta()) return 1;
	SD_CS_0;
	r1 = SD_SendCommand_NoDeassert(CMD8, CMD8_ARG, CRC_CMD8);
	if (r1 == R1_ILLEGAL_IDLE)
	{
		SD_Type = SD_TYPE_V1;
		SD_CS_1;
		SPI_ReadWriteByte(0xFF);
		retry = 0;
		do
		{
			r1 = SD_SendCommand(CMD55, 0, 0);
			if (r1 == 0xFF) return r1;
			r1 = SD_SendCommand(CMD41, 0, 0);
			retry++;
		} while ((r1 != R1_READY) && (retry < 400));
		if (retry == 400)
		{
			retry = 0;
			do
			{
				r1 = SD_SendCommand(CMD1, 0, 0);
				retry++;
			} while ((r1 != R1_READY) && (retry < 400));
			if (retry == 400) return 1;
			SD_Type = SD_TYPE_MMC;
		}
		SPI_SetSpeed(SPI_SPEED_4);
		SPI_ReadWriteByte(0xFF);
		r1 = SD_SendCommand(CMD59, 0, 0x95);
		if (r1 != R1_READY) return r1;
		r1 = SD_SendCommand(CMD16, SD_BLOCK, 0x95);
		if (r1 != R1_READY) return r1;
	}
	else if (r1 == R1_IDLE)
	{
		buff[0] = SPI_ReadWriteByte(0xFF);
		buff[1] = SPI_ReadWriteByte(0xFF);
		buff[2] = SPI_ReadWriteByte(0xFF);
		buff[3] = SPI_ReadWriteByte(0xFF);
		SD_CS_1;
		SPI_ReadWriteByte(0xFF);
		retry = 0;
		do
		{
			r1 = SD_SendCommand(CMD55, 0, 0);
			if (r1 != R1_IDLE) return r1;
			r1 = SD_SendCommand(CMD41, ACMD41_HCS, 0);
			retry++;
			if (retry > 200) return r1;
		} while (r1 != 0);
		r1 = SD_SendCommand_NoDeassert(CMD58, 0, 0);
		if (r1 != R1_READY)
		{
			SD_CS_1;
			return r1;
		}
		buff[0] = SPI_ReadWriteByte(0xFF);
		buff[1] = SPI_ReadWriteByte(0xFF);
		buff[2] = SPI_ReadWriteByte(0xFF);
		buff[3] = SPI_ReadWriteByte(0xFF);
		SD_CS_1;
		SPI_ReadWriteByte(0xFF);
		if (buff[0] & OCR_CCS) SD_Type = SD_TYPE_V2HC;
		else SD_Type = SD_TYPE_V2;
		SPI_SetSpeed(SPI_SPEED_4);
	}
	return r1;
}

/* 0x000494F0 */
uint8_t SD_ReadSingleBlock(uint32_t sector, uint8_t *buffer)
{
	uint8_t r1;
	SPI_SetSpeed(SPI_SPEED_4);
	if (SD_Type != SD_TYPE_V2HC)
	{
		sector = sector << 9;
	}
	r1 = SD_SendCommand(CMD17, sector, 0);
	if (r1 != R1_READY) return r1;
	r1 = SD_ReceiveData(buffer, SD_BLOCK, RELEASE);
	if (r1 != 0) return r1;
	else return 0;
}

/* 0x00049534 */
uint8_t SD_ReceiveData(uint8_t *data, uint16_t len, uint8_t release)
{
	SD_CS_0;
	if (SD_GetResponse(TOKEN_DATA))
	{
		SD_CS_1;
		return 1;
	}
	while (len--)
	{
		*data = SPI_ReadWriteByte(0xFF);
		data++;
	}
	SPI_ReadWriteByte(0xFF);
	SPI_ReadWriteByte(0xFF);
	if (release == RELEASE)
	{
		SD_CS_1;
		SPI_ReadWriteByte(0xFF);
	}
	return 0;
}

/* 0x000495A0 */
uint8_t SD_SendCommand(uint8_t cmd, uint32_t arg, uint8_t crc)
{
	uint8_t r1;
	uint8_t Retry = 0;

	SD_CS_1;
	SPI_ReadWriteByte(0xff);
	SPI_ReadWriteByte(0xff);
	SPI_ReadWriteByte(0xff);
	SD_CS_0;
	SPI_ReadWriteByte(cmd | CMD_START);
	SPI_ReadWriteByte(arg >> 24);
	SPI_ReadWriteByte(arg >> 16);
	SPI_ReadWriteByte(arg >> 8);
	SPI_ReadWriteByte(arg);
	SPI_ReadWriteByte(crc);
	while ((r1 = SPI_ReadWriteByte(0xFF)) == 0xFF)
	{
		Retry++;
		if (Retry > 200) break;
	}
	SD_CS_1;
	SPI_ReadWriteByte(0xFF);
	return r1;
}

/* 0x00049638 */
uint8_t SD_SendCommand_NoDeassert(uint8_t cmd, uint32_t arg, uint8_t crc)
{
	uint8_t Retry = 0;
	uint8_t r1;

	SPI_ReadWriteByte(0xff);
	SPI_ReadWriteByte(0xff);
	SD_CS_0;
	SPI_ReadWriteByte(cmd | CMD_START);
	SPI_ReadWriteByte(arg >> 24);
	SPI_ReadWriteByte(arg >> 16);
	SPI_ReadWriteByte(arg >> 8);
	SPI_ReadWriteByte(arg);
	SPI_ReadWriteByte(crc);
	while ((r1 = SPI_ReadWriteByte(0xFF)) == 0xFF)
	{
		Retry++;
		if (Retry > 200) break;
	}
	return r1;
}

/* 0x00049700 */
uint8_t SD_WriteSingleBlock(uint32_t sector, const uint8_t *data)
{
	uint8_t r1;
	uint16_t i;
	uint16_t retry;

	if (SD_Type != SD_TYPE_V2HC)
	{
		sector = sector << 9;
	}
	r1 = SD_SendCommand(CMD24, sector, 0x00);
	if (r1 != R1_READY)
	{
		return r1;
	}
	SD_CS_0;
	SPI_ReadWriteByte(0xff);
	SPI_ReadWriteByte(0xff);
	SPI_ReadWriteByte(0xff);
	SPI_ReadWriteByte(TOKEN_DATA);
	for (i = 0; i < SD_BLOCK; i++)
	{
		SPI_ReadWriteByte(*data++);
	}
	SPI_ReadWriteByte(0xff);
	SPI_ReadWriteByte(0xff);
	r1 = SPI_ReadWriteByte(0xff);
	if ((r1 & DATA_RESP_MASK) != DATA_RESP_OK)
	{
		SD_CS_1;
		return r1;
	}
	retry = 0;
	while (!SPI_ReadWriteByte(0xff))
	{
		retry++;
		if (retry > 0xfffe)
		{
			SD_CS_1;
			return 1;
		}
	}
	SD_CS_1;
	SPI_ReadWriteByte(0xff);
	return 0;
}

/* 0x000497DC: setup of the legacy SPI block (a leftover: the card runs on SSP0). */
void SPI_InitLegacy(void)
{
	LPC_GPIO0->FIODIR2 |= 0x01;               /* P0.16 output */
	LPC_PINCON->PINSEL0 |= 0xC0000000;        /* P0.15 SCK */
	LPC_PINCON->PINSEL1 |= 0x3C;              /* P0.17 MISO, P0.18 MOSI */
	LPC_SPI->SPCCR = 0x40;
	LPC_SPI->SPCR = 0x20;                     /* master */
}

/* 0x00049818 */
void SPI_SetSpeed(uint8_t SpeedSet)
{
	LPC_SPI->SPCCR = 0xFE;
	switch (SpeedSet)
	{
	case SPI_SPEED_2:
		LPC_SSP0->CPSR = 2;
		break;
	case SPI_SPEED_4:
		LPC_SSP0->CPSR = 4;
		break;
	case SPI_SPEED_8:
		LPC_SSP0->CPSR = 8;
		break;
	case SPI_SPEED_16:
		LPC_SSP0->CPSR = 16;
		break;
	case SPI_SPEED_256:
		LPC_SSP0->CPSR = 250;
		break;
	}
}
