/* 0x48E8C - yearly energy CSV "/20yy/20yy_SF.csv": create it with the header and 12 month rows
 * when missing, then add the six values of e to the current month's row (7-digit fields, 3
 * decimals) and make sure the next month's row exists */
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
extern u8 BcdToBin(u8 b);
extern FIL_t g_logFile;
extern u32 g_logBr;
extern u32 g_fileBytesWritten;               /* 0x2007C34C bytes written */
extern FILINFO_t g_fileStat;   /* 0x2007EBA8 */
extern u8 g_csvYearOpen;                /* 0x2007C357 yearly file open */
extern u8 g_clockBcd[7];   /* 0x2007C0A6 */

typedef struct { u32 v[6]; } Energy6_t;  /* pv, sell, buy, load, charge, discharge */

/* NOT 1:1 (likely_EnergyCsv_AddYear): 14 bytes: in the digit store of both 2-digit loops (d = '0' + v % 10; buf[1 - k] = d) the scratch registers r0 / r1 / r2 are permuted (movs r1,#10; sdiv r2; mls r1 ... instead of movs r0,#10; sdiv r1; mls r0 ...); same operations and the same byte stored to the same address - tools/regmap.py PROVEN */
int likely_EnergyCsv_AddYear(Energy6_t e)
{
	char path[20];
	char head[44];
	char dir[20];
	char row[52];
	u8 tmp[8];
	u8 i;
	int res;
	u8 len;
	u8 k;
	u16 mon;
	u8 hlen;
	u16 n;
	int v;
	int made;

	ME3K_COPY_LIT(path, "/2013/2013_SF.csv");
	ME3K_COPY_LIT(head, "month,pv,sell,buy,load,charge,discharge\r\n");
	memset(dir, 0, sizeof(dir));
	v = 0;
	made = 0;
	len = 52;
	hlen = strlen(head);
	path[3] = '0' + (g_clockBcd[6] >> 4);
	path[4] = (g_clockBcd[6] & 0x0F) + '0';
	path[8] = path[3];
	path[9] = path[4];
	mon = BcdToBin(g_clockBcd[5]) - 1;
	res = f_stat(path, &g_fileStat);
	if (res == 0) {
		res = f_open(&g_logFile, path, FA_READ | FA_WRITE);
		if (res == 0)
			g_csvYearOpen = 1;
		else
			goto end;
	} else {
		memcpy(dir, path, 4);
		dir[4] = path[4];
		res = f_mkdir(dir);
		if (res == FR_OK || res == FR_EXIST)
			made = 1;
		else
			goto end;
	}
	if (made) {
		res = f_open(&g_logFile, path, FA_WRITE | FA_CREATE_ALWAYS);
		if (res == 0) {
			g_csvYearOpen = 1;
			res = f_write(&g_logFile, head, hlen, &g_fileBytesWritten);
			if (res)
				goto end;
			memset(row, ' ', len);
			for (i = 0; i < 6; i++) {
				row[2 + i * 8] = ',';
				row[2 + i * 8 + 1] = '0';
			}
			row[len - 2] = '\r';
			row[len - 1] = '\n';
			for (i = 0; i < 12; i++) {
				n = i + 1;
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
	if (g_csvYearOpen) {
		res = f_lseek(&g_logFile, mon * len + hlen);
		if (res)
			goto end;
		res = f_read(&g_logFile, row, len, &g_logBr);
		if (res == 0) {
			for (i = 0; i < 6; i++) {
				memcpy(tmp, &row[2 + i * 8 + 1], 7);
				v = DecStrToInt(tmp, 7);
				v += e.v[i];
				FormatFixed((char *)tmp, 7, v, 3);
				memcpy(&row[2 + i * 8 + 1], tmp, 7);
				res = f_lseek(&g_logFile, mon * len + hlen);
				if (res)
					goto end;
				res = f_write(&g_logFile, row, len, &g_fileBytesWritten);
				if (res)
					goto end;
			}
		}
		mon++;
		if (mon < 12) {
			res = f_lseek(&g_logFile, mon * len + hlen);
			if (res)
				goto end;
			memset(row, ' ', len);
			for (i = 0; i < 6; i++) {
				row[2 + i * 8] = ',';
				row[2 + i * 8 + 1] = '0';
			}
			row[len - 2] = '\r';
			row[len - 1] = '\n';
			n = mon + 1;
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

