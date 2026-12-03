/* GTX5000S battery firmware update from the SD card (/ES3000firmware/GTX5000S_APP<ver>.bin),
 * sent over CAN2 (docs/battery_types.md "BMS firmware update"). Return codes: 0 ok,
 * 1 no file, 2 bad name, 3 open, 4 stat, 5 empty, 6 start refused, 7 / 8 finish refused. */
#include <stdint.h>
#include "me3k_enums.h"
#include "me3k/battery.h"
#include "me3k/lcd.h"
#include "me3k/util.h"
#include "me3k/as_built.h"
ME3K_AS_BUILT(uint8_t, BatUpg_ResendMissing_u8, BatUpg_ResendMissing, (void *fp, uint8_t tmo, uint8_t rounds));   /* defined returning int, tmo uint32_t; see me3k/as_built.h */

#define u8  uint8_t
#define u16 uint16_t
#define u32 uint32_t

typedef struct { u32 w[13]; } DIR_t;                    /* FatFs DIR, 0x34 bytes */
typedef struct { u8 b[0x228]; } FIL_t;                 /* FatFs FIL (with the 512-byte buffer) */
typedef struct {
	u32  fsize;
	u16  fdate, ftime;
	u8   fattrib;
	char altname[13];
	char fname[256];
} FILINFO_t;                                            /* 0x118 bytes */

extern int f_findfirst(DIR_t *dp, FILINFO_t *fno, const char *path, const char *pattern);
extern int f_open(FIL_t *fp, const char *path, u8 mode);
extern int f_lseek(FIL_t *fp, u32 ofs);
extern int f_stat(const char *path, FILINFO_t *fno);
extern int f_close(FIL_t *fp);
extern int memcmp(const void *a, const void *b, unsigned int n);
extern void MemCopy(void *dst, const void *src, unsigned int n);
extern int __2sprintf(char *buf, const char *fmt, ...);
extern void OSTimeDly(u16 ticks);
extern void likely_BatUpg_SendBlock(FIL_t *fp);

extern FILINFO_t g_bmsFileInfo;          /* 0x10005CD8 file found by f_findfirst */
extern struct { u16 unk0; u16 blocks; u16 block; u8 b6[0x84A - 6]; u8 verCheck; u8 modules; } g_batUpgState;   /* 0x10005474 */
extern u32 g_bmsFileSize;                /* 0x2007C364 file size */
extern u8 g_bmsUpdatePct;                 /* 0x2007C368 progress % */
extern u8 g_bmsUpdatePctShown;                 /* 0x2007C36D progress last shown */
extern const char *g_txtUpdating[][10];  /* 0x2007D958 [1] "Updating BMS" */
extern u8 g_language;
extern const char k_bmsAppPattern[];         /* 0x62DE6 "GTX5000S_APP*.bin" */

/* 0x1AA80 */
u8 BatUpg_FlashApp(void)
{
	FIL_t fil;
	DIR_t dir;
	FILINFO_t fno = {0};
	char path[40] = "/ES3000firmware/";
	char text[32];
	u8 r;
	int res;
	u8 st;
	u32 i = 0;

	g_bmsUpdatePct = 0;
	res = f_findfirst(&dir, &g_bmsFileInfo, "0:/ES3000firmware", k_bmsAppPattern);
	if (res) {
		r = 1;
		goto fail;
	}
	if (memcmp(g_bmsFileInfo.fname, k_bmsAppPattern, 12) != 0
	    || memcmp(&g_bmsFileInfo.fname[20], k_bmsAppPattern + 13, 4) != 0) {
		r = 2;
		goto fail;
	}
	MemCopy(&path[16], g_bmsFileInfo.fname, 25);
	res = f_open(&fil, path, FA_READ);
	if (res) {
		r = 3;
		goto fail;
	}
	f_lseek(&fil, 0);
	res = f_stat(path, &fno);
	if (res) {
		r = 4;
		goto fail;
	}
	g_bmsFileSize = fno.fsize;
	if (g_bmsFileSize == 0) {
		r = 5;
		goto fail;
	}
	st = BatUpg_Start();
	if (st) {
		r = 6;
		goto fail;
	}
	SoftDelay(200);
	for (i = 0; i < g_batUpgState.blocks; i++) {
		likely_BatUpg_SendBlock(&fil);
		g_batUpgState.block++;
		g_bmsUpdatePct = g_batUpgState.block * 100 / (g_batUpgState.blocks + 1) / 2;
		if (g_bmsUpdatePctShown != g_bmsUpdatePct) {
			g_bmsUpdatePctShown = g_bmsUpdatePct;
			__2sprintf(text, "%s(%d%%)", g_txtUpdating[1][g_language], g_bmsUpdatePct);
			LCD_DrawTextAligned(ALIGN_CENTER, 0, 2, text, 0);
		}
		SoftDelay(400);
	}
	r = BatUpg_ResendMissing_u8(&fil, 0x20, 10);
	if (r) {
		r = 7;
		goto fail;
	}
	r = BatUpg_SendCmd7FF(0, 800, 10);
	if (r) {
		r = 8;
		goto fail;
	}
	OSTimeDly(500);
	f_close(&fil);
	return r;
fail:
	f_close(&fil);
	return r;
}

extern const char k_bmsCorePattern[];         /* 0x62E0C "GTX5000S_CORE*.bin" */
extern u8 g_bmsUpdateRunning;   /* 0x1000041F */
extern u8 g_bmsFileVersion[4];              /* 0x2007C36E version of the found APP file: [0] letter, [1..3] BCD */
typedef struct { u8 b[0x5B]; u8 ver[4]; u8 rest[100 - 0x5F]; } BatModule_t;
extern BatModule_t g_batModules[];      /* 0x2007F5C8 per battery module, 100 bytes */

/* 0x1AC38 - core image, then check that every module reports the version of the APP file */
u8 BatUpg_FlashCore(void)
{
	FIL_t fil;
	DIR_t dir;
	FILINFO_t info;
	FILINFO_t fno = {0};
	u8 ok = 0;
	char path[44] = "/ES3000firmware/";
	char text[32];
	u8 r;
	int res;
	u8 st;
	u32 i = 0;
	u8 j = 0;

	res = f_findfirst(&dir, &info, "0:/ES3000firmware", k_bmsCorePattern);
	if (res) {
		r = 1;
		goto fail;
	}
	if (memcmp(info.fname, k_bmsCorePattern, 12) != 0
	    || memcmp(&info.fname[21], k_bmsCorePattern + 14, 4) != 0) {
		r = 2;
		goto fail;
	}
	MemCopy(&path[16], info.fname, 25);
	res = f_open(&fil, path, FA_READ);
	if (res) {
		r = 3;
		goto fail;
	}
	f_lseek(&fil, 0);
	res = f_stat(path, &fno);
	if (res) {
		r = 4;
		goto fail;
	}
	g_bmsFileSize = fno.fsize;
	if (g_bmsFileSize == 0) {
		r = 5;
		goto fail;
	}
	st = BatUpg_Start();
	if (st) {
		r = 6;
		goto fail;
	}
	SoftDelay(200);
	for (i = 0; i < g_batUpgState.blocks; i++) {
		likely_BatUpg_SendBlock(&fil);
		g_batUpgState.block++;
		g_bmsUpdatePct = g_batUpgState.block * 100 / (g_batUpgState.blocks + 1) / 2 + 50;
		if (g_bmsUpdatePctShown != g_bmsUpdatePct) {
			g_bmsUpdatePctShown = g_bmsUpdatePct;
			__2sprintf(text, "%s(%d%%)", g_txtUpdating[1][g_language], g_bmsUpdatePct);
			LCD_DrawTextAligned(ALIGN_CENTER, 0, 2, text, 0);
		}
		SoftDelay(400);
	}
	r = BatUpg_ResendMissing_u8(&fil, 0x20, 10);
	if (r) {
		r = 7;
		goto fail;
	}
	r = BatUpg_SendCmd7FF(1, 800, 10);
	if (r) {
		r = 8;
		goto fail;
	}
	g_bmsUpdateRunning = 0;
	g_batUpgState.verCheck = 1;
	OSTimeDly(6000);
	g_bmsFileVersion[0] = g_bmsFileInfo.fname[13];
	g_bmsFileVersion[1] = BcdToBin2((g_bmsFileInfo.fname[14] << 4) | (g_bmsFileInfo.fname[15] - '0'));
	g_bmsFileVersion[2] = BcdToBin2((g_bmsFileInfo.fname[16] << 4) | (g_bmsFileInfo.fname[17] - '0'));
	g_bmsFileVersion[3] = BcdToBin2((g_bmsFileInfo.fname[18] << 4) | (g_bmsFileInfo.fname[19] - '0'));
	for (j = 0; j < g_batUpgState.modules; j++) {
		if (g_bmsFileVersion[0] == g_batModules[j].ver[0] && g_bmsFileVersion[1] == g_batModules[j].ver[1]
		    && g_bmsFileVersion[2] == g_batModules[j].ver[2] && g_bmsFileVersion[3] == g_batModules[j].ver[3])
			ok++;
	}
	g_batUpgState.verCheck = 0;
	if (g_batUpgState.modules == ok)
		r = 0;
	else
		r = 1;
	OSTimeDly(500);
	f_close(&fil);
	return r;
fail:
	f_close(&fil);
	return r;
}
