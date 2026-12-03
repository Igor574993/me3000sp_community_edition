/* 0x48678 - event snapshot: append the last measurement line (g_csvLine) and the 4-entry
 * history ring g_lastReadings to /20yy/Event/Ev_yy-mm-dd.csv (created with the PSN and header
 * lines when missing) */
#include <stdint.h>
#include <string.h>
#include "me3k_enums.h"
#include "me3k/events.h"
#ifndef ME3K_COPY_LIT   /* copy a string literal into a buffer of sizeof(d) bytes: armcc reads past
 * the literal like the original; gcc\compat.h zero-fills the rest instead (never read) */
#define ME3K_COPY_LIT(d, s) memcpy(d, s, sizeof(d))
#endif

#define u8  uint8_t
#define u16 uint16_t
#define u32 uint32_t

typedef struct { u8 b[0x228]; } FIL_t;
typedef struct { u32 fsize; u8 b[0x1C]; } FILINFO_t;
extern int f_open(FIL_t *fp, const char *path, u8 mode);
extern int f_lseek(FIL_t *fp, u32 ofs);
extern int f_write(FIL_t *fp, const void *buf, u32 btw, u32 *bw);
extern int f_close(FIL_t *fp);
extern int f_stat(const char *path, FILINFO_t *fno);
extern int f_mkdir(const char *path);
extern void MemCopy(void *dst, const void *src, u16 n);
extern int sprintf(char *s, const char *fmt, ...);
extern FIL_t g_logFile;
extern u32 g_fileBytesWritten;   /* 0x2007C34C */
extern FILINFO_t g_fileStat;   /* 0x2007EBA8 */
extern u8 g_clockBcd[7];   /* 0x2007C0A6 */
extern u8 g_productSN[14];
extern u8 g_csvLen;
extern char g_csvLine[];   /* 0x2007E878 */
extern struct { int16_t v[4][14]; u8 idx; } g_lastReadings;   /* 0x100015F6 */

#define R g_lastReadings.v[k]

/* NO BIN MATCH, SAME EFFECT (maybe_EventCsv_Snapshot): register order of the sprintf vararg loads (arguments 5..8) differs; 8 bytes shorter */
int maybe_EventCsv_Snapshot(void)
{
	char path[28];
	char head[64];
	char dir[28];
	int k;                    /* also holds strlen(head) */
	int res;
	u8 i;
	u8 fixed;
	u8 len;

	ME3K_COPY_LIT(path, "/2013/Event/Ev_13-01-01.csv");
	ME3K_COPY_LIT(head, ",Vg,Fg,Io,Vbus,Vmid,Ibb,Vbat,Ibat,Tinv,Tbat,SOC,DCI,Ibcl,Ibdl\r\n");
	memset(dir, 0, sizeof(dir));
	path[3] = '0' + (g_clockBcd[6] >> 4);
	path[4] = (g_clockBcd[6] & 0xF) + '0';
	path[15] = path[3];
	path[16] = path[4];
	path[18] = '0' + (g_clockBcd[5] >> 4);
	path[19] = (g_clockBcd[5] & 0xF) + '0';
	path[21] = '0' + (g_clockBcd[4] >> 4);
	path[22] = (g_clockBcd[4] & 0xF) + '0';
	res = f_stat(path, &g_fileStat);
	if (res == 0) {
		res = f_open(&g_logFile, path, FA_READ | FA_WRITE);
		if (res != 0)
			return res;
	} else {
		memcpy(dir, path, 4);
		dir[4] = path[4];
		res = f_mkdir(dir);
		if (res == FR_OK || res == FR_EXIST) {
			memcpy(dir, path, 11);
			res = f_mkdir(dir);
			if (res == FR_OK || res == FR_EXIST) {
				res = f_open(&g_logFile, path, FA_WRITE | FA_CREATE_ALWAYS);
				if (res)
					return res;
				MemCopy(&dir[4], g_productSN, 14);
				dir[0] = 'P';
				dir[1] = 'S';
				dir[2] = 'N';
				dir[3] = ',';
				res = f_write(&g_logFile, dir, 18, &g_fileBytesWritten);
				if (res)
					return res;
				k = strlen(head);
				res = f_write(&g_logFile, head, k, &g_fileBytesWritten);
				if (res)
					return res;
#ifndef __CC_ARM
				/* Bug of the original (never seen, the writer never ran): the seek below uses
				 * the size from f_stat, which failed for a new file and left an old value. The
				 * first line of a day was written over the header. The size of a new file is
				 * what was just written. */
				g_fileStat.fsize = 18 + k;
#endif
			} else {
				return res;
			}
		} else {
			return res;
		}
	}
	res = f_lseek(&g_logFile, g_fileStat.fsize);
	if (res == 0) {
		fixed = 0;
		if (g_csvLine[g_csvLen - 2] == '_') {
			g_csvLine[g_csvLen - 2] = ',';
			g_csvLen--;
			fixed = 1;
		}
		res = f_write(&g_logFile, g_csvLine, g_csvLen, &g_fileBytesWritten);
		if (res)
			return res;
		for (i = 0, k = g_lastReadings.idx; i < 4; i++, k = (u8)((g_lastReadings.idx + i) % 4)) {
			if (!fixed && i != 3)
				continue;
			if (i == 0 || !fixed)
				len = sprintf(g_csvLine, "%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d\r\n",
					R[0], R[1], R[2], R[3], R[4], R[5], R[6], R[7], R[8], R[9], R[10], R[11], R[12], R[13]);
			else
				len = sprintf(g_csvLine, ",,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d\r\n",
					R[0], R[1], R[2], R[3], R[4], R[5], R[6], R[7], R[8], R[9], R[10], R[11], R[12], R[13]);
			res = f_write(&g_logFile, g_csvLine, len, &g_fileBytesWritten);
			if (res)
				return res;
		}
		res = f_close(&g_logFile);
		if (res)
			return res;
		return res;
	} else {
		return res;
	}
}

