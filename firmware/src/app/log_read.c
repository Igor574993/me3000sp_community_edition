/* Readers for the CSV energy logs on the SD card (Sofar FC 0x60). Each file is a header line
 * followed by fixed-width records; the value field of each record is returned big-endian. */
#include <stdint.h>
#include <string.h>
#include "me3k_enums.h"
#include "me3k/events.h"
#include "me3k/util.h"
#ifndef ME3K_COPY_LIT   /* copy a string literal into a buffer of sizeof(d) bytes: armcc reads past
 * the literal like the original; gcc\compat.h zero-fills the rest instead (never read) */
#define ME3K_COPY_LIT(d, s) memcpy(d, s, sizeof(d))
#endif

#define u8  uint8_t
#define u16 uint16_t
#define u32 uint32_t

typedef struct { u8 b[0x228]; } FIL_t;
extern int f_open(FIL_t *fp, const char *path, u8 mode);
extern int f_lseek(FIL_t *fp, u32 ofs);
extern int f_read(FIL_t *fp, void *buf, u32 btr, u32 *br);
extern int f_close(FIL_t *fp);
extern unsigned int strlen(const char *s);
extern FIL_t g_logFile;             /* log file */
extern u32 g_logBr;               /* bytes read */

/* 0x478F8 - /20yy/Monthly/20yy-mm_SF.csv: the 31 daily PV values of month q[1] of year q[0] */
u8 Log_ReadMonthFile(u8 *q, u8 *out)
{
	char path[32];
	char head[44];
	u8 rec[48];
	u8 num[8];
	int res;
	u8 i;
	u32 len;
	int v;
	u8 hlen;

	ME3K_COPY_LIT(path, "/2013/Monthly/2013-11_SF.csv");
	ME3K_COPY_LIT(head, "date,pv,sell,buy,load,charge,discharge\r\n");
	v = 0;
	len = 46;
	hlen = strlen(head);
	path[3] = '0' + (q[0] >> 4);
	path[4] = (q[0] & 0xF) + '0';
	path[16] = path[3];
	path[17] = path[4];
	path[19] = '0' + (q[1] >> 4);
	path[20] = (q[1] & 0xF) + '0';
#ifndef __CC_ARM
	/* Bug of the original, fixed in the Community Edition: mode 10 is FA_CREATE_ALWAYS |
	 * FA_WRITE. It emptied the log file that was asked for, and the reads below were refused
	 * because the file was not open for reading. 1 = FA_READ. */
	res = f_open(&g_logFile, path, FA_READ);
#else
	res = f_open(&g_logFile, path, FA_WRITE | FA_CREATE_ALWAYS);
#endif
	if (res)
		goto end;
	for (i = 0; i < 31; i++) {
		res = f_lseek(&g_logFile, i * len + hlen);
		if (res)
			goto end;
		res = f_read(&g_logFile, rec, len, &g_logBr);
		if (res == 0) {
			memcpy(num, &rec[3], 6);
			v = DecStrToInt(num, 6);
			out[i * 2] = v >> 8;
			out[1 + i * 2] = v;
		}
	}
end:
	res = f_close(&g_logFile);
	return 0;
}

/* 0x47A34 - /20yy/Daily/yy-mm-dd_SF.csv: the 24 hourly PV values of day q[2] */
u8 Log_ReadDayFile(u8 *q, u8 *out)
{
	char path[28];
	char head[44];
	u8 rec[48];
	u8 num[8];
	int res;
	u8 i;
	u32 len;
	int v;
	u8 hlen;

	ME3K_COPY_LIT(path, "/2013/Daily/13-11-11_SF.csv");
	ME3K_COPY_LIT(head, "hour,pv,sell,buy,load,charge,discharge\r\n");
	v = 0;
	len = 46;
	hlen = strlen(head);
	path[3] = '0' + (q[0] >> 4);
	path[4] = (q[0] & 0xF) + '0';
	path[12] = path[3];
	path[13] = path[4];
	path[15] = '0' + (q[1] >> 4);
	path[16] = (q[1] & 0xF) + '0';
	path[18] = '0' + (q[2] >> 4);
	path[19] = (q[2] & 0xF) + '0';
#ifndef __CC_ARM
	/* Bug of the original, fixed in the Community Edition: mode 10 is FA_CREATE_ALWAYS |
	 * FA_WRITE. It emptied the log file that was asked for, and the reads below were refused
	 * because the file was not open for reading. 1 = FA_READ. */
	res = f_open(&g_logFile, path, FA_READ);
#else
	res = f_open(&g_logFile, path, FA_WRITE | FA_CREATE_ALWAYS);
#endif
	if (res)
		goto end;
	for (i = 0; i < 24; i++) {
		res = f_lseek(&g_logFile, i * len + hlen);
		if (res)
			goto end;
		res = f_read(&g_logFile, rec, len, &g_logBr);
		if (res == 0) {
			memcpy(num, &rec[3], 6);
			v = DecStrToInt(num, 6);
			out[i * 2] = v >> 8;
			out[1 + i * 2] = v;
		}
	}
end:
	res = f_close(&g_logFile);
	return 0;
}

/* 0x47B80 - /20yy/20yy_SF.csv: the 12 monthly PV values (7 digits, 32-bit big-endian) */
u8 Log_ReadYearFile(u8 *q, u8 *out)
{
	char path[20];
	char head[44];
	u8 rec[52];
	u8 num[8];
	u8 i;
	int v;
	int res;
	u32 len;
	u8 hlen;

	ME3K_COPY_LIT(path, "/2013/2013_SF.csv");
	ME3K_COPY_LIT(head, "month,pv,sell,buy,load,charge,discharge\r\n");
	v = 0;
	len = 52;
	hlen = strlen(head);
	path[3] = '0' + (q[0] >> 4);
	path[4] = (q[0] & 0xF) + '0';
	path[8] = path[3];
	path[9] = path[4];
#ifndef __CC_ARM
	/* Bug of the original, fixed in the Community Edition: mode 10 is FA_CREATE_ALWAYS |
	 * FA_WRITE. It emptied the log file that was asked for, and the reads below were refused
	 * because the file was not open for reading. 1 = FA_READ. */
	res = f_open(&g_logFile, path, FA_READ);
#else
	res = f_open(&g_logFile, path, FA_WRITE | FA_CREATE_ALWAYS);
#endif
	if (res)
		goto end;
	for (i = 0; i < 12; i++) {
		res = f_lseek(&g_logFile, i * len + hlen);
		if (res)
			goto end;
		res = f_read(&g_logFile, rec, len, &g_logBr);
		if (res == 0) {
			memcpy(num, &rec[3], 7);
			v = DecStrToInt(num, 7);
			out[i * 4] = v >> 24;
			out[1 + i * 4] = v >> 16;
			out[2 + i * 4] = v >> 8;
			out[3 + i * 4] = v;
		}
	}
end:
	res = f_close(&g_logFile);
	return 0;
}

extern u8 g_logBuf[512];           /* file read buffer */

/* 0x47CC0 - read the first 512 bytes of a file and convert n 4-digit fields (5 bytes apart) */
u8 Log_ReadFields4(u8 *out, const char *path, u8 n)
{
	u8 b[4];
	u8 i;
	int res;
	u16 v = 0;
	res = f_open(&g_logFile, path, FA_READ);
	if (res)
		return 1;
	res = f_read(&g_logFile, g_logBuf, 512, &g_logBr);
	if (res)
		return 1;
	for (i = 0; i < n; i++) {
		memcpy(b, &g_logBuf[i * 5], 4);
		v = DecStrToInt(b, 4);
		out[i * 2] = (unsigned)v >> 8;
		out[1 + i * 2] = v;
	}
	res = f_close(&g_logFile);
	return 0;
}
