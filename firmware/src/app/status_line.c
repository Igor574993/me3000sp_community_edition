/* 0x20B84 - home screen status line: "Communicate Fail" while the DSP link is down, else the state
 * text (state 0 with a countdown: the '*' in the text replaced by the seconds), and a '*' mark in
 * row 1 while bit 7 of g_dspParam39 is set */
#include <stdint.h>
#include <stdio.h>
#include "me3k_enums.h"

#define u8 uint8_t

extern struct { struct { u8 f0 : 5; u8 linkOk : 1; u8 f6 : 2; } b0; } g_sysFlags;
extern struct { uint16_t state; u8 b2[0x3E]; uint16_t x40; } g_invStatus;   /* 0x100014D6 */
extern u8 g_language;
extern u8 g_bcdScratch[2], g_rtcReadBuf[2];   /* 0x10000E28 0x10000E38 */
extern u8 g_dspParam39;   /* 0x2007C18C */
extern const char *g_txtStatusMsgs[][10], *g_txtEps[][10];   /* 0x2007DFC0 0x2007DB38 */
extern void LCD_DrawTextAligned(u8 align, u8 col, u8 row, const char *s, u8 inv);
extern void BinToBcd16(u8 *dst, u8 *v);

#ifndef __CC_ARM
extern int CE_Home_StatusText(void), CE_Row1InUse(void);
#endif
void Home_DrawStatus(void)
{
	char buf[32];
	u8 i;

#ifndef __CC_ARM
	/* Community Edition: "Standby (low cell)" while a cell protection holds the inverter in
	 * standby (gcc/port/ce_menu.c) */
	if (CE_Home_StatusText())
		return;
#endif
	LCD_DrawTextAligned(ALIGN_CENTER, 0, 0, "                   ", 0);
	if (!g_sysFlags.b0.linkOk) {
		LCD_DrawTextAligned(ALIGN_CENTER, 0, 0, g_txtStatusMsgs[1][g_language], 0);
		return;
	}
	switch (g_invStatus.state) {
	case INVSTATE_STANDBY:
		if (g_invStatus.x40 == 0) {
			LCD_DrawTextAligned(ALIGN_CENTER, 0, 0, g_txtEps[1][g_language], 0);
		} else {
			g_bcdScratch[0] = g_invStatus.x40;
			g_bcdScratch[1] = g_invStatus.x40 >> 8;
			BinToBcd16(g_rtcReadBuf, g_bcdScratch);
			sprintf(buf, "%s", g_txtEps[2][g_language]);
			for (i = 0; i < 26; i++) {
				if (buf[i] == '*')
					break;
			}
			if (g_rtcReadBuf[1] & 0xF) {
				buf[i] = (g_rtcReadBuf[1] & 0xF) + '0';
				buf[i + 1] = '0' + (g_rtcReadBuf[0] >> 4);
			} else {
				buf[i] = ' ';
				if (g_rtcReadBuf[0] & 0xF0)
					buf[i + 1] = '0' + (g_rtcReadBuf[0] >> 4);
				else
					buf[i + 1] = ' ';
			}
			buf[i + 2] = (g_rtcReadBuf[0] & 0xF) + '0';
			LCD_DrawTextAligned(ALIGN_CENTER, 0, 0, buf, 0);
		}
		break;
	case INVSTATE_CHECK_CHARGE: LCD_DrawTextAligned(ALIGN_CENTER, 0, 0, g_txtEps[3][g_language], 0); break;
	case INVSTATE_CHARGE: LCD_DrawTextAligned(ALIGN_CENTER, 0, 0, g_txtEps[4][g_language], 0); break;
	case INVSTATE_CHECK_DISCHARGE: LCD_DrawTextAligned(ALIGN_CENTER, 0, 0, g_txtEps[5][g_language], 0); break;
	case INVSTATE_DISCHARGE: LCD_DrawTextAligned(ALIGN_CENTER, 0, 0, g_txtEps[6][g_language], 0); break;
	case INVSTATE_EPS: LCD_DrawTextAligned(ALIGN_CENTER, 0, 0, g_txtEps[7][g_language], 0); break;
	case INVSTATE_FAULT: LCD_DrawTextAligned(ALIGN_CENTER, 0, 0, g_txtEps[8][g_language], 0); break;
	case INVSTATE_PERMANENT: LCD_DrawTextAligned(ALIGN_CENTER, 0, 0, g_txtEps[9][g_language], 0); break;
	}
#ifndef __CC_ARM
	/* Community Edition: row 1 shows its own text (pause, Resume, a reason); the mark below would
	 * overwrite its middle character with every refresh */
	if (CE_Row1InUse())
		return;
#endif
	if ((g_dspParam39 & 0x80) == 0x80)
		LCD_DrawTextAligned(ALIGN_CENTER, 0, 1, "*", 0);
	else
		LCD_DrawTextAligned(ALIGN_CENTER, 0, 1, " ", 0);
}
