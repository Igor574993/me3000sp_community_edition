/* Setting lines and messages 0x20B34..0x20FFF: versions, PF / QV time, CTpv scale, power factor;
 * the password, success and failure messages. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "me3k_enums.h"
#include "me3k/dsplink.h"
#include "me3k/lcd.h"
#include "me3k/ui.h"
#include "me3k/util.h"
#include "me3k/energy.h"
#include "me3k/settings.h"
#include "me3k/system.h"

/* 0x20B34 - "dd.dd" from the 4 version characters (EEPROM 0x16) */
void Info_DrawVersion16(uint8_t *p)
{
	p[0] = g_versionEe16[0];
	p[1] = g_versionEe16[1];
	p[2] = '.';
	p[3] = g_versionEe16[2];
	p[4] = g_versionEe16[3];
}

/* 0x20B58 */
void Msg_InputPassword(void)
{
	uint8_t row = 3;
	LCD_Clear();
	LCD_DrawTextAligned(ALIGN_CENTER, 0, row, g_txtInputPassword[g_language], 0);
}

/* 0x20DEC - PF time setting line "DFLT:0.000s  SET:d.ddds" */
void Info_DrawPfTimeLine(char *buf)
{
	BinToBcd16(g_bcdScratch, &g_pfTime);
	if (g_language == LANG_CHINESE)
		strcat(buf, "\xC4\xAC\xC8\xCF:0.000s \xC9\xE8\xD6\xC3: .   s");
	else
		strcat(buf, "DFLT:0.000s  SET: .   s");
	buf[0x11] = '0' + ((g_bcdScratch[1] & 0xF0) >> 4);
	buf[0x13] = (g_bcdScratch[1] & 0xF) + '0';
	buf[0x14] = '0' + ((g_bcdScratch[0] & 0xF0) >> 4);
	buf[0x15] = (g_bcdScratch[0] & 0xF) + '0';
}

/* 0x20E7C - CTPV scale "d.dd" */
void Info_DrawCtpvScale(char *buf)
{
	int lo, hi;
	lo = g_ctpvScale % 100;
	hi = g_ctpvScale / 100;
	sprintf(buf, "%d.%0.2d", hi, lo);
}

/* 0x20EB4 */
void Msg_PasswordLine(void)
{
	uint8_t row = 3;
	LCD_DrawText(0, row, g_txtPwdIncorrect[g_language], 0);
}

/* 0x20ED8 - power factor setting (DSP parameter 0x36) as "100%" / "Leading 95%" */
void Info_DrawPowerFactor(char *buf)
{
	int16_t v, w;
	uint8_t data[DSPPARAM_SIZE_LONG];   /* CE_MODIFIED: an own buffer, see BatSet_SendToDsp (original: g_dspParamBuf) */

	/* CE_MODIFIED: "--" when the table could not be read (original: whatever the shared buffer held) */
	if (DspParam_Read(DSPPARAM_REACTIVE, data)) {
		sprintf(buf, "--");
		return;
	}
	v = (data[2] << 8) | data[3];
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

/* 0x20F74 - QV time setting line "DFLT:  3.0s  SET:  d.0s" */
void Info_DrawQvTimeLine(char *buf)
{
	BinToBcd16(g_bcdScratch, &g_qvTime);
	if (g_language == LANG_CHINESE)
		strcat(buf, "\xC4\xAC\xC8\xCF:  3.0s \xC9\xE8\xD6\xC3:   .0s");
	else
		strcat(buf, "DFLT:  3.0s  SET:   .0s");
	if (g_qvTime / 10)
		buf[0x12] = g_qvTime / 10 + '0';
	buf[0x13] = g_qvTime % 10 + '0';
}

/* 0x2171C: clone of Info_DrawVersion16 (tools/clonegen.py) */
void Info_DrawFwVersion(uint8_t *p)
{
	p[0] = k_fwVersion[0];
	p[1] = k_fwVersion[1];
	p[2] = '.';
	p[3] = k_fwVersion[2];
	p[4] = k_fwVersion[3];
}

/* 0x21740: clone of Msg_InputPassword (tools/clonegen.py) */
void Msg_SetOk(void)
{
	uint8_t row = 3;
	LCD_Clear();
	LCD_DrawTextAligned(ALIGN_CENTER, 0, row, g_txtSuccess[g_language], 0);
}

/* 0x21EE0: clone of Msg_InputPassword (tools/clonegen.py) */
void Msg_SetDisabled(void)
{
	uint8_t row = 3;
	LCD_Clear();
	LCD_DrawTextAligned(ALIGN_CENTER, 0, row, g_txtFail[g_language], 0);
}

