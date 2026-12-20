/* 0x481E4 - append the text in g_csvLine to /Italy/Autotest/NNNN.csv (NNNN = the BCD of the
 * autotest counter g_autoTestCount), creating the folders and the file as needed. Returns the
 * FatFs result. */
#include <stdint.h>
#include <string.h>
#include "me3k_enums.h"
#include "me3k/autotest.h"
#include "me3k/util.h"
#include "me3k/events.h"
#include "me3k/fs.h"
#include "me3k/ce.h"

static int AutotestCsv_AppendBody(void);

/* CE_MODIFIED: the append with the scheduler locked when the card is free (gcc/port/ce_menu.c,
 * CE_Card_Lock); otherwise as before (original: the body below was this function) */
int AutotestCsv_Append(void)
{
	int locked = CE_Card_Lock();
	int res = AutotestCsv_AppendBody();

	if (locked)
		CE_Card_Unlock();
	return res;
}

static int AutotestCsv_AppendBody(void)
{
	char path[28];
	char dir[20];
	int res;
	uint32_t len;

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
