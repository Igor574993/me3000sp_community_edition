/* GTX5000S battery firmware update from the SD card (/ES3000firmware/GTX5000S_APP<ver>.bin),
 * sent over CAN2 (docs/battery_types.md "BMS firmware update"). Return codes: 0 ok,
 * 1 no file, 2 bad name, 3 open, 4 stat, 5 empty, 6 start refused, 7 / 8 finish refused. */
#include <stdint.h>
#include "me3k_enums.h"
#include "me3k/battery.h"
#include "me3k/lcd.h"
#include <string.h>
#include "me3k/util.h"
#include "me3k/as_built.h"
#include "me3k/settings.h"
#include "me3k/ui.h"
#include "me3k/os.h"
#include "me3k/fs.h"
ME3K_AS_BUILT(uint8_t, BatUpg_ResendMissing_u8, BatUpg_ResendMissing, (void *fp, uint8_t tmo, uint8_t rounds));   /* defined returning int, tmo uint32_t; see me3k/as_built.h */

/* 0x1AA80 */
uint8_t BatUpg_FlashApp(void)
{
	FIL_t fil = {0};   /* CE_MODIFIED: f_close at "fail" also runs when it was never opened (original: not set) */
	DIR_t dir;
	FILINFO_t fno = {0};
	char path[44] = "/ES3000firmware/";   /* CE_MODIFIED: 40 in the original; 16 + 25 bytes are copied */
	char text[32];
	uint8_t r;
	int res;
	uint8_t st;
	uint32_t i = 0;

	g_bmsUpdatePct = 0;
	res = f_findfirst(&dir, &g_bmsFileInfo, "0:/ES3000firmware", k_bmsAppPattern);
	if (res) {
		r = BATUPG_ERR_NO_FILE;
		goto fail;
	}
	if (memcmp(g_bmsFileInfo.fname, k_bmsAppPattern, 12) != 0
	    || memcmp(&g_bmsFileInfo.fname[20], k_bmsAppPattern + 13, 4) != 0) {
		r = BATUPG_ERR_NAME;
		goto fail;
	}
	MemCopy(&path[16], g_bmsFileInfo.fname, 25);
	res = f_open(&fil, path, FA_READ);
	if (res) {
		r = BATUPG_ERR_OPEN;
		goto fail;
	}
	f_lseek(&fil, 0);
	res = f_stat(path, &fno);
	if (res) {
		r = BATUPG_ERR_STAT;
		goto fail;
	}
	g_bmsFileSize = fno.fsize;
	if (g_bmsFileSize == 0) {
		r = BATUPG_ERR_EMPTY;
		goto fail;
	}
	st = BatUpg_Start();
	if (st) {
		r = BATUPG_ERR_START;
		goto fail;
	}
	SoftDelay(200);
	for (i = 0; i < g_batUpgState.blocks; i++) {
		BatUpg_SendBlock(&fil);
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
		r = BATUPG_ERR_MISSING;
		goto fail;
	}
	r = BatUpg_SendCmd7FF(BATUPG_IMG_APP, 800, 10);
	if (r) {
		r = BATUPG_ERR_FINISH;
		goto fail;
	}
	OSTimeDly(500);
	f_close(&fil);
	return r;
fail:
	f_close(&fil);
	return r;
}

/* 0x1AC38 - core image, then check that every module reports the version of the APP file */
uint8_t BatUpg_FlashCore(void)
{
	FIL_t fil = {0};   /* CE_MODIFIED: f_close at "fail" also runs when it was never opened (original: not set) */
	DIR_t dir;
	FILINFO_t info;
	FILINFO_t fno = {0};
	uint8_t ok = 0;
	char path[44] = "/ES3000firmware/";
	char text[32];
	uint8_t r;
	int res;
	uint8_t st;
	uint32_t i = 0;
	uint8_t j = 0;

	res = f_findfirst(&dir, &info, "0:/ES3000firmware", k_bmsCorePattern);
	if (res) {
		r = BATUPG_ERR_NO_FILE;
		goto fail;
	}
	if (memcmp(info.fname, k_bmsCorePattern, 12) != 0
	    || memcmp(&info.fname[21], k_bmsCorePattern + 14, 4) != 0) {
		r = BATUPG_ERR_NAME;
		goto fail;
	}
	MemCopy(&path[16], info.fname, 25);
	res = f_open(&fil, path, FA_READ);
	if (res) {
		r = BATUPG_ERR_OPEN;
		goto fail;
	}
	f_lseek(&fil, 0);
	res = f_stat(path, &fno);
	if (res) {
		r = BATUPG_ERR_STAT;
		goto fail;
	}
	g_bmsFileSize = fno.fsize;
	if (g_bmsFileSize == 0) {
		r = BATUPG_ERR_EMPTY;
		goto fail;
	}
	st = BatUpg_Start();
	if (st) {
		r = BATUPG_ERR_START;
		goto fail;
	}
	SoftDelay(200);
	for (i = 0; i < g_batUpgState.blocks; i++) {
		BatUpg_SendBlock(&fil);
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
		r = BATUPG_ERR_MISSING;
		goto fail;
	}
	r = BatUpg_SendCmd7FF(BATUPG_IMG_CORE, 800, 10);
	if (r) {
		r = BATUPG_ERR_FINISH;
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
		r = BATUPG_ERR_VERSION;
	OSTimeDly(500);
	f_close(&fil);
	return r;
fail:
	f_close(&fil);
	return r;
}
