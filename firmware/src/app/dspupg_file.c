/* 0x4F274 - DSP firmware update from a file on the SD card. Sends the start frame (55 AA 01 07
 * 0D 90 + 5 id bytes + sum) up to three times, then the id and the "EOF" probe, then the file:
 * bin != 0: binary image, sent as Intel-HEX records of 32 bytes from address 0x3E8000 (blocks
 *           of 0xFF are skipped); bin == 0: the file already is Intel-HEX text.
 * Returns 0 = done, 3 = file error, 4 = no start answer, 5 / 6 / 7 = handshake failed,
 * 8 = record not acknowledged (4 tries). */
#include <stdint.h>
#include "me3k_enums.h"
#include "me3k/ce.h"
#include "me3k/dsplink.h"
#include "me3k/lcd.h"
#include "me3k/util.h"
#include "me3k/settings.h"
#include "me3k/ui.h"
#include "me3k/fs.h"
#include "me3k/hw.h"
#include "LPC17xx.h"


/* CE_MODIFIED: LCD rows of the two progress texts. The Community Edition has them one row higher than
 * the original (3 and 4), to leave an empty row above its hint: see CE_Update_DrawHint in
 * gcc/port/ce_menu.c. Dsp_UpdateBothFromSd writes the results on the same rows. */
#define DSP1_ROW 2
#define DSP2_ROW 3

uint8_t DspUpg_SendFile(const uint8_t *id, const char *path, int bin)
{
	volatile int res;
	FIL_t file;
	volatile uint32_t sum;
	uint8_t pkt[16];
	volatile uint32_t addr;
	volatile uint32_t flag;
	uint32_t n;
	uint8_t retry;
	uint32_t remain;
	uint16_t sum16;
	uint8_t rr;
	uint8_t state;
	uint8_t i;

	retry = 0;
	addr = 0;
	flag = 0;
	state = DSPUPG_ST_DATA;
	pkt[0] = DSPLINK_HEAD_0;
	pkt[1] = DSPLINK_HEAD_1;
	pkt[2] = DSPLINK_ADDRESS;
	pkt[3] = 7;
	pkt[4] = 0x0D;
	pkt[5] = DSPLINK_UPDATE;
	MemCopy16(&pkt[6], id, 5);
	sum = ByteSum(&pkt[2], 9);
	pkt[11] = sum;
	pkt[12] = sum >> 8;
	res = f_open(&file, path, FA_READ);
	if (res)
		return DSPUPG_ERR_FILE;
	Uart1_Send((LPC_UART_TypeDef *)LPC_UART1, pkt, 13);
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
		Uart1_Send((LPC_UART_TypeDef *)LPC_UART1, pkt, 13);
	}
	retry = 0;
	if (g_dspUpgRx[1] == 2) {
		SoftDelay(10);
		Uart1_Send((LPC_UART_TypeDef *)LPC_UART1, (uint8_t *)id, 5);
		if (DspUpg_RxAnswer() != 0 && (g_dspUpgRx[1] == 1 || g_dspUpgRx[1] == 2)) {
			SoftDelay(10);
			Uart1_Send((LPC_UART_TypeDef *)LPC_UART1, (uint8_t *)k_dspUpgEof, 6);
			if (DspUpg_RxAnswer() != 0) {
				if (path[0x13] == 'S')
					LCD_DrawTextAligned(ALIGN_CENTER, 0, DSP2_ROW, g_txtUpdatingDsp2[g_language], 0);
				else
					LCD_DrawTextAligned(ALIGN_CENTER, 0, DSP1_ROW, g_txtUpdatingDsp1[g_language], 0);
				g_fileStat.fsize = file.fsize;
				remain = g_fileStat.fsize;
				addr = DSPUPG_START_ADDR;
				while (1) {
					CE_WdtFeed();   /* CE_MODIFIED: interrupts kept out (gcc/port/ce_menu.c, CE_WdtFeed); original: WDT_Feed() */
					if (bin != 0) {
						if (state == DSPUPG_ST_EOF_SENT)
							break;
						if (flag == 0) {
							flag = 1;
							n = 2;
							g_dspUpgPacket[0] = ':';
							g_dspUpgPacket[1] = n;
							g_dspUpgPacket[2] = 0;
							g_dspUpgPacket[3] = 0;
							g_dspUpgPacket[4] = HEXREC_EXT_ADDR;
							g_dspUpgPacket[5] = addr >> 24;
							g_dspUpgPacket[6] = addr >> 16;
							g_dspUpgPacket[7] = 0xBC;
						} else if (state == DSPUPG_ST_SEND_EOF) {
							state = DSPUPG_ST_EOF_SENT;
							n = 0;
							g_dspUpgPacket[0] = ':';
							g_dspUpgPacket[1] = n;
							g_dspUpgPacket[2] = 0;
							g_dspUpgPacket[3] = 0;
							g_dspUpgPacket[4] = HEXREC_EOF;
							g_dspUpgPacket[5] = 0xFF;
						} else {
							if (remain < DSPUPG_DATA_BYTES) {
								n = remain;
								state = DSPUPG_ST_SEND_EOF;
								if (n == 0)
									continue;
							} else {
								n = DSPUPG_DATA_BYTES;
							}
							g_dspUpgPacket[0] = ':';
							g_dspUpgPacket[1] = n;
							g_dspUpgPacket[2] = addr >> 8;
							g_dspUpgPacket[3] = addr;
							g_dspUpgPacket[4] = HEXREC_DATA;
							rr = File_ReadAll(&file, g_dspUpgPacket + 5, n);
							if (rr == 1) {
								f_close(&file);
								return DSPUPG_ERR_FILE;
							}
							remain -= n;
							addr += 16;
							if ((uint16_t)addr < 16)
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
							Uart1_Send((LPC_UART_TypeDef *)LPC_UART1, g_dspUpgPacket, n + 6);
							if (state == DSPUPG_ST_EOF_SENT) {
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
							Uart1_Send((LPC_UART_TypeDef *)LPC_UART1, g_dspUpgPacket, g_dspUpgPacket[1] + 6);
							if (DspUpg_RxAnswer()) {
								retry = 0;
								remain = remain - (g_dspUpgPacket[1] + 5) * 2 - 3;
								if (g_dspUpgPacket[4] == HEXREC_EOF) {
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
