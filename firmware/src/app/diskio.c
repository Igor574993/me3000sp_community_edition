/* FatFs low-level disk interface for the SD card (0x54170..0x54223; the functions are in
 * alphabetical order: initialize, ioctl, read, status, write). */
#include <stdint.h>

typedef uint8_t  BYTE;
typedef uint16_t WORD;
typedef uint32_t DWORD;
typedef BYTE     DSTATUS;

typedef enum {
	RES_OK = 0,
	RES_ERROR,
	RES_WRPRT,
	RES_NOTRDY,
	RES_PARERR
} DRESULT;

#define STA_NOINIT          0x01

#define CTRL_SYNC           0
#define GET_SECTOR_COUNT    1
#define GET_SECTOR_SIZE     2
#define GET_BLOCK_SIZE      3
#define CTRL_ERASE_SECTOR   4

extern BYTE SD_Init(void);
extern BYTE SD_ReadSingleBlock(DWORD sector, BYTE *buffer);
extern BYTE SD_WriteSingleBlock(DWORD sector, const BYTE *data);

extern DSTATUS Stat;                       /* 0x10000878 */

/* 0x00054170 */
DSTATUS disk_initialize(BYTE drv)
{
	Stat = STA_NOINIT;
	if (SD_Init() == 0)
	{
		Stat = 0;
	}
	return Stat;
}

/* 0x00054190 */
DRESULT disk_ioctl(BYTE drv, BYTE ctrl, void *buff)
{
	switch (ctrl)
	{
	case CTRL_SYNC:
		break;
	case GET_SECTOR_SIZE:
		*(WORD *)buff = 512;
		break;
	case GET_SECTOR_COUNT:
		*(WORD *)buff = 0;
		break;
	case GET_BLOCK_SIZE:
		*(WORD *)buff = 512;
		break;
	case CTRL_ERASE_SECTOR:
		break;
	}
	if (Stat == 0)
		return RES_OK;
	else
		return RES_ERROR;
}

/* 0x000541D0 */
DRESULT disk_read(BYTE drv, BYTE *buff, DWORD sector, BYTE count)
{
	int i;
	int res = 0;

	for (i = 0; i < count; i++)
	{
		res = SD_ReadSingleBlock(sector + i, buff + (i << 9));
		if (res != 0) break;
	}
	if (res != 0)
	{
		Stat = STA_NOINIT;
		return RES_ERROR;
	}
	return RES_OK;
}

/* 0x00054218 */
DSTATUS disk_status(BYTE drv)
{
	return Stat;
}

/* 0x00054224 */
DRESULT disk_write(BYTE drv, const BYTE *buff, DWORD sector, BYTE count)
{
	int i;
	int res = 0;

	for (i = 0; i < count; i++)
	{
		res = SD_WriteSingleBlock(sector + i, buff + (i << 9));
		if (res != 0) break;
	}
	if (res != 0)
	{
		Stat = STA_NOINIT;
		return RES_ERROR;
	}
	return RES_OK;
}
