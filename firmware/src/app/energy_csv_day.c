/* 0x48B18 - daily energy CSV "/20yy/Daily/yy-mm-dd_SF.csv": create it (and the folders) with the
 * header and 24 hour rows when missing, then add the six values of e to the current hour's row
 * (6-digit fields, 3 decimals) and make sure the next hour's row exists */
#include <stdint.h>
#include <string.h>
#include "me3k_enums.h"
#ifndef ME3K_COPY_LIT   /* copy a string literal into a buffer of sizeof(d) bytes: armcc reads past
 * the literal like the original; gcc\compat.h zero-fills the rest instead (never read) */
#define ME3K_COPY_LIT(d, s) memcpy(d, s, sizeof(d))
#endif

#define u8  uint8_t
#define u16 uint16_t
#define u32 uint32_t

typedef struct { u8 b[0x228]; } FIL_t;
typedef struct { u8 b[0x20]; } FILINFO_t;
extern int f_open(FIL_t *fp, const char *path, u8 mode);
extern int f_lseek(FIL_t *fp, u32 ofs);
extern int f_read(FIL_t *fp, void *buf, u32 btr, u32 *br);
extern int f_write(FIL_t *fp, const void *buf, u32 btw, u32 *bw);
extern int f_close(FIL_t *fp);
extern int f_stat(const char *path, FILINFO_t *fno);
extern int f_mkdir(const char *path);
extern int DecStrToInt(const u8 *s, u8 n);
extern u8 FormatFixed(char *buf, int size, int v, int dec);
extern int BcdToBin(u8 b);         /* the original sees an int result (uxth after the call) */
extern FIL_t g_logFile;
extern u32 g_logBr;
extern u32 g_fileBytesWritten;               /* 0x2007C34C bytes written */
extern FILINFO_t g_fileStat;   /* 0x2007EBA8 */
extern u8 g_csvDayOpen;                /* 0x2007C355 daily file open */
extern u8 g_clockBcd[7];   /* 0x2007C0A6 */

typedef struct { u32 v[6]; } Energy6_t;  /* pv, sell, buy, load, charge, discharge */

/* NOT 1:1 (likely_EnergyCsv_AddDay): 14 bytes: the same digit-store register permutation as likely_EnergyCsv_AddYear (movs r1,#10; sdiv r2; mls r1 ... instead of movs r0,#10; sdiv r1; mls r0 ...) in both 2-digit loops - tools/regmap.py PROVEN */
int likely_EnergyCsv_AddDay(Energy6_t e)
{
	char path[28];
	char head[44];
	char dir[20];
	char row[46];
	u8 tmp[8];
	u8 i;
	int res;
	u8 len;
	u16 mon;
	u8 k;
	u8 hlen;
	u16 n;
	int made;
	int v;

	ME3K_COPY_LIT(path, "/2013/Daily/13-11-11_SF.csv");
	ME3K_COPY_LIT(head, "hour,pv,sell,buy,load,charge,discharge\r\n");
	memset(dir, 0, sizeof(dir));
	made = 0;
	v = 0;
	len = 46;
	hlen = strlen(head);
	path[3] = '0' + (g_clockBcd[6] >> 4);
	path[4] = (g_clockBcd[6] & 0x0F) + '0';
	path[12] = path[3];
	path[13] = path[4];
	path[15] = '0' + (g_clockBcd[5] >> 4);
	path[16] = (g_clockBcd[5] & 0x0F) + '0';
	path[18] = '0' + (g_clockBcd[4] >> 4);
	path[19] = (g_clockBcd[4] & 0x0F) + '0';
	mon = BcdToBin(g_clockBcd[2]);
	res = f_stat(path, &g_fileStat);
	if (res == 0) {
		res = f_open(&g_logFile, path, FA_READ | FA_WRITE);
		if (res == 0)
			g_csvDayOpen = 1;
		else
			goto end;
	} else {
		memcpy(dir, path, 4);
		dir[4] = path[4];
		res = f_mkdir(dir);
		if (res == FR_OK || res == FR_EXIST) {
			memcpy(dir, path, 11);
			res = f_mkdir(dir);
			if (res == FR_OK || res == FR_EXIST)
				made = 1;
			else
				goto end;
		} else {
			goto end;
		}
	}
	if (made) {
		res = f_open(&g_logFile, path, FA_WRITE | FA_CREATE_ALWAYS);
		if (res == 0) {
			g_csvDayOpen = 1;
			res = f_write(&g_logFile, head, hlen, &g_fileBytesWritten);
			if (res)
				goto end;
			memset(row, ' ', len);
			for (i = 0; i < 6; i++) {
				row[2 + i * 7] = ',';
				row[2 + i * 7 + 1] = '0';
			}
			row[len - 2] = '\r';
			row[len - 1] = '\n';
			for (i = 0; i < 24; i++) {
				n = i;
				for (k = 0; k < 2; k++) {
					{ u8 d = n % 10 + '0'; row[1 - k] = d; }
					n = n / 10;
				}
				res = f_write(&g_logFile, row, len, &g_fileBytesWritten);
				if (res)
					goto end;
			}
		} else {
			goto end;
		}
	}
	if (g_csvDayOpen) {
		res = f_lseek(&g_logFile, mon * len + hlen);
		if (res)
			goto end;
		res = f_read(&g_logFile, row, len, &g_logBr);
		if (res == 0) {
			for (i = 0; i < 6; i++) {
				memcpy(tmp, &row[2 + i * 7 + 1], 6);
				v = DecStrToInt(tmp, 6);
				v += e.v[i];
				FormatFixed((char *)tmp, 6, v, 3);
				memcpy(&row[2 + i * 7 + 1], tmp, 6);
				res = f_lseek(&g_logFile, mon * len + hlen);
				if (res)
					goto end;
				res = f_write(&g_logFile, row, len, &g_fileBytesWritten);
				if (res)
					goto end;
			}
		}
		mon++;
		if (mon < 24) {
			res = f_lseek(&g_logFile, mon * len + hlen);
			if (res)
				goto end;
			memset(row, ' ', len);
			for (i = 0; i < 6; i++) {
				row[2 + i * 7] = ',';
				row[2 + i * 7 + 1] = '0';
			}
			row[len - 2] = '\r';
			row[len - 1] = '\n';
			n = mon & 0xFFFF;
			for (k = 0; k < 2; k++) {
				{ u8 d = n % 10 + '0'; row[1 - k] = d; }
				n = n / 10;
			}
			res = f_write(&g_logFile, row, len, &g_fileBytesWritten);
			if (res)
				goto end;
		}
	}
end:
	res = f_close(&g_logFile);
	return res;
}

