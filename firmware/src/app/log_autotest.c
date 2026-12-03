/* 0x481E4 - append the text in g_csvLine to /Italy/Autotest/NNNN.csv (NNNN = the BCD of the
 * autotest counter g_autoTestCount), creating the folders and the file as needed. Returns the
 * FatFs result. */
#include <stdint.h>
#include <string.h>
#include "me3k_enums.h"
#include "me3k/autotest.h"
#include "me3k/util.h"
#ifndef ME3K_COPY_LIT   /* copy a string literal into a buffer of sizeof(d) bytes: armcc reads past
 * the literal like the original; gcc\compat.h zero-fills the rest instead (never read) */
#define ME3K_COPY_LIT(d, s) memcpy(d, s, sizeof(d))
#endif

#define u8  uint8_t
#define u16 uint16_t
#define u32 uint32_t

typedef struct { u8 b[0x228]; } FIL_t;
typedef struct { u32 fsize; u8 rest[0x118 - 4]; } FILINFO_t;
extern int f_open(FIL_t *fp, const char *path, u8 mode);
extern int f_lseek(FIL_t *fp, u32 ofs);
extern int f_write(FIL_t *fp, const void *buf, u32 btw, u32 *bw);
extern int f_close(FIL_t *fp);
extern int f_stat(const char *path, FILINFO_t *fno);
extern int f_mkdir(const char *path);
extern FIL_t g_logFile;
extern FILINFO_t g_fileStat;   /* 0x2007EBA8 */
extern char g_csvLine[];   /* 0x2007E878 */
extern u32 g_fileBytesWritten;   /* 0x2007C34C */
extern u16 g_autoTestCount;               /* 0x2007C098 autotest counter */
extern u8 g_bcdScratch[2];   /* 0x10000E38 */

int AutotestCsv_Append(void)
{
	char path[28];
	char dir[20];
	int res;
	u32 len;

	ME3K_COPY_LIT(path, "/Italy/Autotest/0001.csv");
	memset(dir, 0, sizeof(dir));
	BinToBcd16(g_bcdScratch, &g_autoTestCount);
	path[16] = '0' + ((g_bcdScratch[1] & 0xF0) >> 4);
	path[17] = (g_bcdScratch[1] & 0xF) + '0';
	path[18] = '0' + ((g_bcdScratch[0] & 0xF0) >> 4);
	path[19] = (g_bcdScratch[0] & 0xF) + '0';
	res = f_stat(path, &g_fileStat);
	if (res == 0) {
		res = f_open(&g_logFile, path, FA_READ | FA_WRITE);
		if (res)
			return res;
	} else {
		memcpy(dir, path, 6);
		res = f_mkdir(dir);
		if (res == FR_OK || res == FR_EXIST) {
			memcpy(dir, path, 15);
			res = f_mkdir(dir);
			if (res == FR_OK || res == FR_EXIST) {
				res = f_open(&g_logFile, path, FA_WRITE | FA_CREATE_ALWAYS);
				if (res)
					return res;
			} else {
				return res;
			}
		} else {
			return res;
		}
	}
	res = f_lseek(&g_logFile, g_fileStat.fsize);
	if (res == 0) {
		len = strlen(g_csvLine);
		res = f_write(&g_logFile, g_csvLine, len, &g_fileBytesWritten);
		if (res)
			return res;
	} else {
		return res;
	}
	res = f_close(&g_logFile);
	if (res)
		return res;
	return res;
}
