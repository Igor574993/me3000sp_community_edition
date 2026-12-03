/* 0x2176C - System Information, 7 pages (key 1 next, 2 previous, 3 first, 4 refresh pages 4+):
 * SN / versions / Modbus address, country / service / work mode, logic interface / PF / QV / power
 * factor, CT-PV scale / CT direction, battery 1-3 (only page 6 for the user-defined battery). */
#include <stdint.h>
#include <stdio.h>
#include "menu.h"
#include "me3k_enums.h"
#include "me3k/battery.h"
#include "me3k/lcd.h"
#include "me3k/settings.h"
#include "me3k/system.h"
#include "me3k/ui.h"
#include "me3k/util.h"
#include "me3k/autotest.h"
#include "me3k/bms.h"

#define u8 uint8_t
#define u16 uint16_t

extern const char *g_txtSysInfo[][10];   /* 0x2007D430 */
extern const char *g_unk_2007ca08[][10];
extern const char *g_txtSysInit[][10];
extern const char *g_txtCtpvScale[][10];   /* 0x2007D1B0 */
extern const char *g_txtBatMaxChargeA[][10];   /* 0x2007C508 */
extern const char *g_txtBatVoltLimits[][10];   /* 0x2007C620 */

#define LINE(label) Info_LabelValue(label[g_language], buf, col, row++)

/* NO BIN MATCH, SAME EFFECT (maybe_SystemInfo_Page): callee-saved register assignment differs (original r4 row, r5 key, r6 col, r7..r10 a..d); 12 bytes larger */
void maybe_SystemInfo_Page(u8 key)
{
	char buf[28];
	u8 col = 1;
	u8 row = 1;
	int a, b, c, d;

	if (g_bms.type == BATTYPE_AMASS || g_bms.type == BATTYPE_PYLON || g_bms.type == BATTYPE_ALPHA || g_bms.type == BATTYPE_LG || g_bms.type == BATTYPE_GENERAL
	    || g_bms.type == BATTYPE_DOWELL)
		g_infoPageMax = 5;
	else
		g_infoPageMax = 6;
	switch (key) {
	case 1:
		if (g_infoPage < g_infoPageMax)
			g_infoPage++;
		else
			g_infoPage = 0;
		break;
	case 2:
		if (g_infoPage)
			g_infoPage--;
		else
			g_infoPage = g_infoPageMax;
		break;
	case 3:
		g_infoPage = 0;
		break;
	case 4:
		if (g_infoPage < 4)
			return;
		break;
	default:
		break;
	}
	LCD_Clear();
	Nop_24f80();
	if (g_infoPage < 4)
		sprintf(buf, "%s(%d)", g_txtMainMenu[2][g_language], g_infoPage + 1);
	else
		sprintf(buf, "%s(%d)", g_txtSysInfo[10][g_language], g_infoPage - 3);
	LCD_DrawTextAligned(ALIGN_CENTER, 0, 0, buf, 0);
	switch (g_infoPage) {
	case 0:
		MemZero(buf, 28);
		ProductSN_Copy(buf);
		LINE(g_txtSysInfo[1]);
		MemZero(buf, 28);
		CountryStdVersion_Text(buf);
		LINE(g_txtSysInfo[2]);
		MemZero(buf, 28);
		Info_DrawVersion16(buf);
		LINE(g_txtSysInfo[3]);
		MemZero(buf, 28);
		ModbusAddr_ToText(buf);
		LINE(g_txtSysInfo[4]);
		break;
	case 1:
		MemZero(buf, 28);
		Info_AppendCountry(buf);
		LINE(g_txtSysInfo[5]);
		MemZero(buf, 28);
		sprintf(buf, g_unk_2007ca08[2][g_language]);
		LINE(g_txtSysInit[2]);
		MemZero(buf, 28);
		Info_DrawEnabled5s(buf);
		LINE(g_txtSysInfo[7]);
		MemZero(buf, 28);
		WorkMode_AppendText(buf);
		LINE(g_txtSysInfo[8]);
		break;
	case 2:
		MemZero(buf, 28);
		LogicIf_AppendText(buf);
		LINE(g_txtSysInfo[9]);
		MemZero(buf, 28);
		Info_DrawPfTimeLine(buf);
		LINE(g_txtAutoTest[2]);
		MemZero(buf, 28);
		Info_DrawQvTimeLine(buf);
		LINE(g_txtAutoTest[3]);
		MemZero(buf, 28);
		Info_DrawPowerFactor(buf);
		LINE(g_txtSysInfo[6]);
		break;
	case 3:
		MemZero(buf, 28);
		Info_DrawCtpvScale(buf);
		LINE(g_txtCtpvScale[0]);
		MemZero(buf, 28);
		CtDir_Text(buf);
		LINE(g_txtCtpvScale[1]);
		break;
	case 4:
		MemZero(buf, 28);
		Bat_FormatName(buf);
		LINE(g_txtBatParam[0]);
		if (g_bms.type != BATTYPE_LG) {
			sprintf(buf, "%dAh", g_bms.capacity);
			LINE(g_txtBatParam[1]);
		}
#ifdef __CC_ARM
		sprintf(buf, "%d%%(off-grid) %d%%(on-grid)", g_bms.depthOffGrid, g_bms.depthOnGrid);
#else
		/* 28 characters + NUL for two 3-digit depths would overflow buf[28] (the menu allows 0..80) */
		snprintf(buf, sizeof(buf), "%d%%(off-grid) %d%%(on-grid)", g_bms.depthOffGrid, g_bms.depthOnGrid);
#endif
		LINE(g_txtBatParam[2]);
		a = g_bms.maxChargeA % 100;
		b = g_bms.maxChargeA / 100;
		c = g_bmsChgLimitActive % 100;
		d = g_bmsChgLimitActive / 100;
		sprintf(buf, "BMS:%d.%02dA SET:%d.%02dA", d, c, b, a);
		LINE(g_txtBatMaxChargeA[0]);
		break;
	case 5:
		a = g_bms.overVProt % 10;
		b = g_bms.overVProt / 10;
		sprintf(buf, "%d.%dV", b, a);
		LINE(g_txtBatMaxChargeA[1]);
		a = g_bms.maxChargeV % 10;
		b = g_bms.maxChargeV / 10;
		sprintf(buf, "%d.%dV", b, a);
		LINE(g_txtBatMaxChargeA[2]);
		a = g_bms.maxDischargeA % 100;
		b = g_bms.maxDischargeA / 100;
		c = g_bmsDischgLimitActive % 100;
		d = g_bmsDischgLimitActive / 100;
		sprintf(buf, "BMS:%d.%02dA SET:%d.%02dA", d, c, b, a);
		LINE(g_txtBatMaxChargeA[3]);
		a = g_bms.minDischargeV % 10;
		b = g_bms.minDischargeV / 10;
		sprintf(buf, "%d.%dV", b, a);
		LINE(g_txtBatMaxChargeA[5]);
		break;
	case 6:
		if (g_bms.type == BATTYPE_AMASS || g_bms.type == BATTYPE_PYLON || g_bms.type == BATTYPE_ALPHA || g_bms.type == BATTYPE_LG || g_bms.type == BATTYPE_GENERAL
		    || g_bms.type == BATTYPE_DOWELL) {
			Nop_1d1d8();
			Nop_1d1d8();
			Nop_1d1d8();
		} else {
			a = g_bms.lowVProt % 10;
			b = g_bms.lowVProt / 10;
			sprintf(buf, "%d.%dV", b, a);
			LINE(g_txtBatMaxChargeA[4]);
			a = g_bms.emptyV % 100;
			b = g_bms.emptyV / 100;
			sprintf(buf, "%d.%02dV", b, a);
			LINE(g_txtBatMaxChargeA[6]);
			a = g_bms.fullV % 100;
			b = g_bms.fullV / 100;
			sprintf(buf, "%d.%02dV", b, a);
			LINE(g_txtBatVoltLimits[0]);
		}
		break;
	default:
		g_infoPageMax = g_infoPage - 1;
		g_infoPage = 0;
		break;
	}
	if (g_infoPage == 1) {
		g_menu[0].back = Menu_BackToMain2;
		g_menu[0].ok = Menu_PasswordThen26b60;
		g_menu[0].down = g_menu[0].up = Menu_UpDownForward;
	} else {
		g_menu[0].back = Menu_BackToMain2;
		g_menu[0].ok = Menu_Nop;
		g_menu[0].down = g_menu[0].up = Menu_UpDownForward;
	}
}

