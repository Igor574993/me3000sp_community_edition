/* include/me3k/fs.h - the FatFs calls of the application (src/fatfs, R0.13a) and its FatFs objects.
 * As the application was built: results as int (ff.h's FRESULT is a one-byte enum with this
 * compiler's short enums; the values are the same), FIL / DIR / FATFS as buffers of FatFs's
 * sizes (nothing reads inside them, except the file size). FILINFO has its full layout
 * (FF_USE_LFN 1, FF_LFN_BUF 255, FF_SFN_BUF 12). */
#ifndef ME3K_FS_H
#define ME3K_FS_H

#include <stdint.h>

typedef struct {                                /* FatFs FIL, with its 512-byte buffer */
	uint8_t b0[0xC];
	uint32_t fsize;                             /* +0x0C the file's size (obj.objsize) */
	uint8_t rest[0x218];
} FIL_t;
typedef struct { uint32_t w[13]; } DIR_t;       /* FatFs DIR, 0x34 bytes */
typedef struct { uint8_t b[0x230]; } FATFS_t;   /* FatFs FATFS */
typedef struct {                                /* FatFs FILINFO, 0x118 bytes */
	uint32_t fsize;
	uint16_t fdate;
	uint16_t ftime;
	uint8_t fattrib;
	char altname[13];
	char fname[256];
} FILINFO_t;

int f_mount(FATFS_t *fs, const char *path, uint8_t opt);
int f_open(FIL_t *fp, const char *path, uint8_t mode);
int f_close(FIL_t *fp);
int f_read(FIL_t *fp, void *buf, uint32_t btr, uint32_t *br);
int f_write(FIL_t *fp, const void *buf, uint32_t btw, uint32_t *bw);
int f_lseek(FIL_t *fp, uint32_t ofs);
int f_stat(const char *path, FILINFO_t *fno);
int f_mkdir(const char *path);
int f_opendir(DIR_t *dp, const char *path);
int f_findfirst(DIR_t *dp, FILINFO_t *fno, const char *path, const char *pattern);

extern FATFS_t g_sdFatFs;        /* 0x2007E940 the SD card */
extern DIR_t g_sdDir;            /* 0x2007EB74 the SD card's root folder */
extern FILINFO_t g_fileStat;     /* 0x2007EBA8 the last f_stat (fsize is used) */
extern FIL_t g_logFile;          /* 0x2007ECC0 the CSV logs */
extern FILINFO_t g_bmsFileInfo;  /* 0x10005CD8 the BMS update file found */

/* src/app/ee_misc.c: read n bytes of an open file into buf; 0 = all of them */
uint8_t File_ReadAll(FIL_t *fp, uint8_t *buf, uint16_t n);

/* src/app/diskio.c: the SD card's status (STA_NOINIT ...), DSTATUS there */
extern uint8_t Stat;                    /* 0x10000878 */

#endif
