/* 0x1FBEC: battery brand + firmware version text ("PYLON V1.2.3", "AZZURRO ZSX ...") for the
 * information screen. */
#include <stdint.h>
#include <stdio.h>
#include "me3k_enums.h"
#include "me3k/battery.h"
#include "me3k/settings.h"
#include "me3k/ui.h"
#include "me3k/bms.h"

#define LANG01 (g_language > LANG_ENGLISH ? LANG_ENGLISH : g_language)

void Bat_FormatName(char *out)
{
	uint8_t i;
	uint8_t a = 0, b = 0, c = 0;
	char ver[12];
	if (g_bms.type == BATTYPE_AMASS && g_batUpgradeAvail == 1)
	{
		sprintf(ver, " %c%02d%02d%02d", g_bms.b40, g_bms.b41, g_bms.b42, g_bms.b43);
	}
	else
	{
		if (g_bms.type == BATTYPE_AMASS)
		{
			a = g_bms.x3a / 10000;
			b = g_bms.x3a % 10000 / 1000;
			c = g_bms.x3a % 1000;
		}
		else
		{
			a = g_bms.bmsCapacity / 10000;
			b = g_bms.bmsCapacity % 10000 / 1000;
			c = g_bms.bmsCapacity % 1000;
		}
		if (a || b || c)
			sprintf(ver, " V%d.%d.%d", a, b, c);
		else
			sprintf(ver, "");
	}
	if (g_bms.type == BATTYPE_AMASS)
	{
		g_bmsMfrName[8] = 0;
		if (g_productSN[0] == SERIAL_AZZURRO)
			sprintf(out, "%s%s", g_batNamesAzzurro[BATTYPE_AMASS][LANG_CHINESE], ver);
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
	else if (g_productSN[0] == SERIAL_AZZURRO)
		sprintf(out, "%s%s", g_batNamesAzzurro[g_bms.type][LANG01], ver);
	else
		sprintf(out, "%s%s", g_batNamesDefault[g_bms.type][LANG01], ver);
}
