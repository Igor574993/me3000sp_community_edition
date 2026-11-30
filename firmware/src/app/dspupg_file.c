/* 0x4F274 - DSP firmware update from a file on the SD card. Sends the start frame (55 AA 01 07
 * 0D 90 + 5 id bytes + sum) up to three times, then the id and the "EOF" probe, then the file:
 * bin != 0: binary image, sent as Intel-HEX records of 32 bytes from address 0x3E8000 (blocks
 *           of 0xFF are skipped); bin == 0: the file already is Intel-HEX text.
 * Returns 0 = done, 3 = file error, 4 = no start answer, 5 / 6 / 7 = handshake failed,
 * 8 = record not acknowledged (4 tries). */
#include <stdint.h>
#include "me3k_enums.h"

#define u8  uint8_t
#define u16 uint16_t
#define u32 uint32_t

typedef struct { u8 b[0xC]; u32 fsize; u8 rest[0x218]; } FIL_t;   /* FatFs FIL (512-byte buffer) */
extern int f_open(FIL_t *fp, const char *path, u8 mode);
extern int f_close(FIL_t *fp);
extern u8 File_ReadAll(FIL_t *fp, u8 *buf, u16 n);
extern void MemCopy16(void *dst, const void *src, u16 n);
extern u16 ByteSum(const u8 *p, u16 n);
extern u32 Uart1_Send(void *uart, u8 *buf, u8 n);
extern u8 DspUpg_RxAnswer(void);
extern void SoftDelay(u16 n);
extern void WDT_Feed(void);
extern int MemAllEqual(const u8 *p, u16 n, u8 v);
extern void HexCharsToNibbles(u8 i, u8 n);
extern void HexPairs_ToBytes(u8 dst, u8 src, u8 n);
extern void LCD_DrawTextAligned(u8 align, u8 col, u8 row, const char *s, u8 inv);
extern u8 g_dspUpgRx[];
extern u8 k_dspUpgEof[];
extern const char *g_txtUpdatingDsp2[10];     /* 0x2007D908 "Updating DSP2..." */
extern const char *g_txtUpdatingDsp1[10];     /* 0x2007D930 "Updating DSP1..." */
extern u8 g_language;
extern u32 g_fileStat;                 /* 0x2007EBA8 file size */
extern u8 g_dspUpgPacket[];                /* 0x100053BC record buffer */
extern u8 g_hexText[];                /* 0x100053EE hex text buffer */
#define UART1 ((void *)0x40010000)

/* LCD rows of the two progress texts. The Community Edition has them one row higher than
 * the original (3 and 4), to leave an empty row above its hint: see CE_Update_DrawHint in
 * gcc/port/ce_menu.c. Dsp_UpdateBothFromSd writes the results on the same rows. */
#ifndef __CC_ARM
#define DSP1_ROW 2
#define DSP2_ROW 3
#else
#define DSP1_ROW 3
#define DSP2_ROW 4
#endif

u8 DspUpg_SendFile(const u8 *id, const char *path, int bin)
{
	volatile int res;
	FIL_t file;
	volatile u32 sum;
	u8 pkt[16];
	volatile u32 addr;
	volatile u32 flag;
	u32 n;
	u8 retry;
	u32 remain;
	u16 sum16;
	u8 rr;
	u8 state;
	u8 i;

	retry = 0;
	addr = 0;
	flag = 0;
	state = 0;
	pkt[0] = 0x55;
	pkt[1] = 0xAA;
	pkt[2] = 1;
	pkt[3] = 7;
	pkt[4] = 0x0D;
	pkt[5] = 0x90;
	MemCopy16(&pkt[6], id, 5);
	sum = ByteSum(&pkt[2], 9);
	pkt[11] = sum;
	pkt[12] = sum >> 8;
	res = f_open(&file, path, FA_READ);
	if (res)
		return DSPUPG_ERR_FILE;
	Uart1_Send(UART1, pkt, 13);
	while (retry < 3) {
		if (DspUpg_RxAnswer() == 1) {
			retry = 3;
			break;
		}
		retry++;
		if (retry >= 3) {
			f_close(&file);
			return DSPUPG_ERR_NO_ANSWER;
		}
		Uart1_Send(UART1, pkt, 13);
	}
	retry = 0;
	if (g_dspUpgRx[1] == 2) {
		SoftDelay(10);
		Uart1_Send(UART1, (u8 *)id, 5);
		if (DspUpg_RxAnswer() != 0 && (g_dspUpgRx[1] == 1 || g_dspUpgRx[1] == 2)) {
			SoftDelay(10);
			Uart1_Send(UART1, k_dspUpgEof, 6);
			if (DspUpg_RxAnswer() != 0) {
				if (path[0x13] == 'S')
					LCD_DrawTextAligned(ALIGN_CENTER, 0, DSP2_ROW, g_txtUpdatingDsp2[g_language], 0);
				else
					LCD_DrawTextAligned(ALIGN_CENTER, 0, DSP1_ROW, g_txtUpdatingDsp1[g_language], 0);
				g_fileStat = file.fsize;
				remain = g_fileStat;
				addr = 0x3E8000;
				while (1) {
					WDT_Feed();
					if (bin != 0) {
						if (state == 2)
							break;
						if (flag == 0) {
							flag = 1;
							n = 2;
							g_dspUpgPacket[0] = 0x3A;
							g_dspUpgPacket[1] = n;
							g_dspUpgPacket[2] = 0;
							g_dspUpgPacket[3] = 0;
							g_dspUpgPacket[4] = 4;
							g_dspUpgPacket[5] = addr >> 24;
							g_dspUpgPacket[6] = addr >> 16;
							g_dspUpgPacket[7] = 0xBC;
						} else if (state == 1) {
							state = 2;
							n = 0;
							g_dspUpgPacket[0] = 0x3A;
							g_dspUpgPacket[1] = n;
							g_dspUpgPacket[2] = 0;
							g_dspUpgPacket[3] = 0;
							g_dspUpgPacket[4] = 1;
							g_dspUpgPacket[5] = 0xFF;
						} else {
							if (remain < 32) {
								n = remain;
								state = 1;
								if (n == 0)
									continue;
							} else {
								n = 32;
							}
							g_dspUpgPacket[0] = 0x3A;
							g_dspUpgPacket[1] = n;
							g_dspUpgPacket[2] = addr >> 8;
							g_dspUpgPacket[3] = addr;
							g_dspUpgPacket[4] = 0;
							rr = File_ReadAll(&file, g_dspUpgPacket + 5, n);
							if (rr == 1) {
								f_close(&file);
								return DSPUPG_ERR_FILE;
							}
							remain -= n;
							addr += 16;
							if ((u16)addr < 16)
								flag = 0;
							if (MemAllEqual(g_dspUpgPacket + 5, n, 0xFF))
								continue;
						}
						sum16 = 0;
						for (i = 1; i < n + 5; i++)
							sum16 += g_dspUpgPacket[i];
						sum16 = ~sum16;
						sum16++;
						g_dspUpgPacket[n + 5] = sum16;
						while (retry <= 3) {
							Uart1_Send(UART1, g_dspUpgPacket, n + 6);
							if (state == 2) {
								remain = 0;
								f_close(&file);
								return 0;
							}
							if (DspUpg_RxAnswer()) {
								retry = 0;
								break;
							}
							retry++;
							if (retry > 3) {
								f_close(&file);
								return DSPUPG_ERR_RECORD;
							}
						}
					} else {
						if (remain == 0)
							break;
						rr = File_ReadAll(&file, g_hexText, 3);
						if (rr == 1) {
							f_close(&file);
							return DSPUPG_ERR_FILE;
						}
						HexCharsToNibbles(1, 2);
						g_dspUpgPacket[0] = g_hexText[0];
						g_dspUpgPacket[1] = (g_hexText[1] << 4) + g_hexText[2];
						rr = File_ReadAll(&file, g_hexText + 3, (g_dspUpgPacket[1] + 5) * 2);
						if (rr == 1) {
							f_close(&file);
							return DSPUPG_ERR_FILE;
						}
						HexCharsToNibbles(3, (g_dspUpgPacket[1] + 4) * 2);
						HexPairs_ToBytes(2, 3, g_dspUpgPacket[1] + 4);
						while (retry <= 3) {
							Uart1_Send(UART1, g_dspUpgPacket, g_dspUpgPacket[1] + 6);
							if (DspUpg_RxAnswer()) {
								retry = 0;
								remain = remain - (g_dspUpgPacket[1] + 5) * 2 - 3;
								if (g_dspUpgPacket[4] == 1) {
									remain = 0;
									f_close(&file);
									return 0;
								}
								break;
							}
							retry++;
							if (retry > 3) {
								f_close(&file);
								return DSPUPG_ERR_RECORD;
							}
						}
					}
				}
				f_close(&file);
				return 0;
			} else {
				f_close(&file);
				return DSPUPG_ERR_HANDSHAKE_7;
			}
		}
	} else {
		f_close(&file);
		return DSPUPG_ERR_HANDSHAKE_5;
	}
	f_close(&file);
	return DSPUPG_ERR_HANDSHAKE_6;
}
