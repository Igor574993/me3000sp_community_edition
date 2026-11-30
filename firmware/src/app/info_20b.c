/* Menu / information text helpers 0x20B34..0x20FFF. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "me3k_enums.h"

#define u8  uint8_t
#define u16 uint16_t
#define s16 int16_t

extern void LCD_Clear(void);
extern void LCD_DrawTextAligned(u8 mode, u8 col, u8 row, const char *s, u8 inv);
extern u8 LCD_DrawText(u8 col, u8 row, const char *s, u8 inv);
extern void BinToBcd16(u8 *dst, void *v);
extern u8 DspParam_Read(u8 id, u8 *buf);
extern void Screen_Home(void);

extern u8 g_language;
extern u8 g_versionEe16[4];   /* 0x2007C102 */
extern u8 g_bcdScratch[2];   /* 0x10000E38 */

/* 0x20B34 - "dd.dd" from the 4 version characters (EEPROM 0x16) */
void Info_DrawVersion16(u8 *p)
{
	p[0] = g_versionEe16[0];
	p[1] = g_versionEe16[1];
	p[2] = '.';
	p[3] = g_versionEe16[2];
	p[4] = g_versionEe16[3];
}

extern const char *g_txtInputPassword[];   /* 0x2007DCF0 "      Input Password!      " */

/* 0x20B58 */
void Msg_InputPassword(void)
{
	u8 row = 3;
	LCD_Clear();
	LCD_DrawTextAligned(ALIGN_CENTER, 0, row, g_txtInputPassword[g_language], 0);
}

extern u16 g_pfTime;

/* 0x20DEC - PF time setting line "DFLT:0.000s  SET:d.ddds" */
void Info_DrawPfTimeLine(char *buf)
{
	BinToBcd16(g_bcdScratch, &g_pfTime);
	if (g_language == 0)
		strcat(buf, "\xC4\xAC\xC8\xCF:0.000s \xC9\xE8\xD6\xC3: .   s");
	else
		strcat(buf, "DFLT:0.000s  SET: .   s");
	buf[0x11] = '0' + ((g_bcdScratch[1] & 0xF0) >> 4);
	buf[0x13] = (g_bcdScratch[1] & 0xF) + '0';
	buf[0x14] = '0' + ((g_bcdScratch[0] & 0xF0) >> 4);
	buf[0x15] = (g_bcdScratch[0] & 0xF) + '0';
}

extern u16 g_ctpvScale;

/* 0x20E7C - CTPV scale "d.dd" */
void Info_DrawCtpvScale(char *buf)
{
	int lo, hi;
	lo = g_ctpvScale % 100;
	hi = g_ctpvScale / 100;
	sprintf(buf, "%d.%0.2d", hi, lo);
}

extern const char *g_unk_2007dd18[];

/* 0x20EB4 */
void Msg_PasswordLine(void)
{
	u8 row = 3;
	LCD_DrawText(0, row, g_unk_2007dd18[g_language], 0);
}

extern u8 g_dspParamBuf[];
extern const char *g_txtLeadLag[][10];   /* 0x2007DE08 "Leading" / "Lagging" */

/* 0x20ED8 - power factor setting (DSP parameter 0x36) as "100%" / "Leading 95%" */
void Info_DrawPowerFactor(char *buf)
{
	s16 v, w;
	DspParam_Read(0x36, g_dspParamBuf);
	v = (g_dspParamBuf[2] << 8) | g_dspParamBuf[3];
	if (v > 100)
		v = 100;
	else if (v < -100)
		v = -100;
	if (v == 100 || v == -100)
		sprintf(buf, "100%%");
	else if (v > 0)
		sprintf(buf, "%s %d%%", g_txtLeadLag[0][g_language], v);
	else
	{
		w = -v;
		sprintf(buf, "%s %d%%", g_txtLeadLag[1][g_language], w);
	}
}

/* 0x20F6C */
void Home_Open(void)
{
	Screen_Home();
}

extern u8 g_qvTime;

/* 0x20F74 - QV time setting line "DFLT:  3.0s  SET:  d.0s" */
void Info_DrawQvTimeLine(char *buf)
{
	BinToBcd16(g_bcdScratch, &g_qvTime);
	if (g_language == 0)
		strcat(buf, "\xC4\xAC\xC8\xCF:  3.0s \xC9\xE8\xD6\xC3:   .0s");
	else
		strcat(buf, "DFLT:  3.0s  SET:   .0s");
	if (g_qvTime / 10)
		buf[0x12] = g_qvTime / 10 + '0';
	buf[0x13] = g_qvTime % 10 + '0';
}

/* 0x2171C: clone of Info_DrawVersion16 (tools/clonegen.py) */
extern u8 k_fwVersion[4];   /* 0x59DE0 */
void Info_DrawFwVersion(u8 *p)
{
	p[0] = k_fwVersion[0];
	p[1] = k_fwVersion[1];
	p[2] = '.';
	p[3] = k_fwVersion[2];
	p[4] = k_fwVersion[3];
}

/* 0x21740: clone of Msg_InputPassword (tools/clonegen.py) */
extern const char *g_txtSuccess[];   /* 0x2007DCC8 "      Input Password!      " */
void Msg_SetOk(void)
{
	u8 row = 3;
	LCD_Clear();
	LCD_DrawTextAligned(ALIGN_CENTER, 0, row, g_txtSuccess[g_language], 0);
}

/* 0x21EE0: clone of Msg_InputPassword (tools/clonegen.py) */
extern const char *g_txtFail[];   /* 0x2007DD40 "      Input Password!      " */
void Msg_SetDisabled(void)
{
	u8 row = 3;
	LCD_Clear();
	LCD_DrawTextAligned(ALIGN_CENTER, 0, row, g_txtFail[g_language], 0);
}

