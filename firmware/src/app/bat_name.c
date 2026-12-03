/* 0x1FBEC: battery brand + firmware version text ("PYLON V1.2.3", "AZZURRO ZSX ...") for the
 * information screen. */
#include <stdint.h>
#include <stdio.h>
#include "me3k_enums.h"
#include "me3k/battery.h"

#define u8  uint8_t
#define u16 uint16_t

typedef struct {
	u16 type;          /* +0x00 battery type */
	u8 b02[0x1A];
	u16 f1c;           /* +0x1C BMS software version (type != 0) */
	u8 b1e[0x1C];
	u16 f3a;           /* +0x3A version (type 0) */
	u8 b3c[4];
	u8 b40, b41, b42, b43;   /* +0x40 GTX5000S upgrade version: letter + 3 numbers */
} BmsName_t;
extern BmsName_t g_bms;
extern u8 g_batUpgradeAvail;
extern char g_bmsMfrName[9];
extern char g_productSN[];
extern u8 g_oemTrina;
extern u8 g_language;
extern const char *g_batNamesAzzurro[][2];   /* 0x2007C3D0 AZZURRO battery names */
extern const char *g_batNamesDefault[][2];   /* 0x2007C408 default battery names */
extern const char *g_batNamesTrina[][2];   /* 0x2007C440 Trina battery names */

#define LANG01 (g_language > 1 ? 1 : g_language)

void Bat_FormatName(char *out)
{
	u8 i;
	u8 a = 0, b = 0, c = 0;
	char ver[12];
	if (g_bms.type == BATTYPE_AMASS && g_batUpgradeAvail == 1)
	{
		sprintf(ver, " %c%02d%02d%02d", g_bms.b40, g_bms.b41, g_bms.b42, g_bms.b43);
	}
	else
	{
		if (g_bms.type == BATTYPE_AMASS)
		{
			a = g_bms.f3a / 10000;
			b = g_bms.f3a % 10000 / 1000;
			c = g_bms.f3a % 1000;
		}
		else
		{
			a = g_bms.f1c / 10000;
			b = g_bms.f1c % 10000 / 1000;
			c = g_bms.f1c % 1000;
		}
		if (a || b || c)
			sprintf(ver, " V%d.%d.%d", a, b, c);
		else
			sprintf(ver, "");
	}
	if (g_bms.type == BATTYPE_AMASS)
	{
		g_bmsMfrName[8] = 0;
		if (g_productSN[0] == 'Z')
			sprintf(out, "%s%s", g_batNamesAzzurro[0][0], ver);
		else
		{
			for (i = 0; i < 8; i++)
			{
				if (g_bmsMfrName[i] == 0)
					g_bmsMfrName[i] = 0;
			}
			sprintf(out, "%s%s", g_bmsMfrName, ver);
		}
	}
	else if (g_bms.type == BATTYPE_GENERAL)
	{
		g_bmsMfrName[8] = 0;
		sprintf(out, "%s%s", g_bmsMfrName, ver);
		for (i = 0; i < 8; i++)
		{
			if (out[7 - i] == ' ')
				out[7 - i] = 0;
			else
				break;
		}
	}
	else if (g_oemTrina == 1)
		sprintf(out, "%s%s", g_batNamesTrina[g_bms.type][LANG01], ver);
	else if (g_productSN[0] == 'Z')
		sprintf(out, "%s%s", g_batNamesAzzurro[g_bms.type][LANG01], ver);
	else
		sprintf(out, "%s%s", g_batNamesDefault[g_bms.type][LANG01], ver);
}
