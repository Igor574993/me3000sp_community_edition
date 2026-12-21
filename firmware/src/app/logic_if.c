/* 0x1CE84 - logic interface (DRM) inputs read through the ADC (g_adcMv[1..4], < 200 mV = active):
 * sets the two power limits in percent, g_logicIfExportPct and g_logicIfImportPct (100 = no limit).
 * The master DSP caps the charge power at g_logicIfImportPct percent of the rated power (traced in its
 * code, docs/dsp.md) and has a second cap of the same kind from g_logicIfExportPct. Countries 2, 27, 45, 49, 100..105 use the AS/NZS 4777 table
 * (both limits), country 0 a 4-step table on g_logicIfExportPct, a group of European countries only
 * DRM0-style 3 %, every other country clears both limits and g_logicIfState. */
#include <stdint.h>
#include "me3k/energy.h"
#include "me3k/events.h"
#include "me3k/settings.h"
#include "me3k/system.h"

void LogicIf_Update(void)
{
	if (COUNTRY_IS_AS4777(g_countryCode)) {
		if (g_adcMv[1] < 200)
			g_logicIfImportPct = 3;
		else if (g_adcMv[2] < 200)
			g_logicIfImportPct = 40;
		else if (g_adcMv[3] < 200)
			g_logicIfImportPct = 61;
		else if (g_adcMv[4] < 200)
			g_logicIfImportPct = 100;
		if (g_adcMv[1] > 200 && g_adcMv[1] < 1000)
			g_logicIfExportPct = 3;
		else if (g_adcMv[2] > 200 && g_adcMv[2] < 960)
			g_logicIfExportPct = 48;
		else if (g_adcMv[3] > 200 && g_adcMv[3] < 900)
			g_logicIfExportPct = 67;
		else if (g_adcMv[4] > 200 && g_adcMv[4] < 900)
			g_logicIfExportPct = 100;
		if (g_adcMv[1] > 1000 && g_adcMv[2] > 1000 && g_adcMv[3] > 1000 && g_adcMv[4] > 1000)
			g_logicIfExportPct = g_logicIfImportPct = 100;
	} else if (g_countryCode == COUNTRY_GERMANY_VDE4105) {
		if (g_adcMv[1] < 200)
			g_logicIfExportPct = 3;
		else if (g_adcMv[2] < 200)
			g_logicIfExportPct = 27;
		else if (g_adcMv[3] < 200)
			g_logicIfExportPct = 55;
		else if (g_adcMv[4] < 200)
			g_logicIfExportPct = 100;
		else
			g_logicIfImportPct = g_logicIfExportPct = 100;
	} else if (g_countryCode == COUNTRY_TURKEY || g_countryCode == COUNTRY_GREECE_CONTINENT
	           || g_countryCode == COUNTRY_NETHERLANDS || g_countryCode == COUNTRY_BELGIUM
	           || g_countryCode == COUNTRY_UK_G99 || g_countryCode == COUNTRY_FRANCE
	           || g_countryCode == COUNTRY_POLAND || g_countryCode == COUNTRY_UK_G98
	           || g_countryCode == COUNTRY_GREECE_ISLAND || g_countryCode == COUNTRY_EUROPE_GENERAL
	           || g_countryCode == COUNTRY_SLOVAKIA_VSD || g_countryCode == COUNTRY_SLOVAKIA_SSE
	           || g_countryCode == COUNTRY_SLOVAKIA_ZSD || g_countryCode == COUNTRY_UKRAINE
	           || g_countryCode == COUNTRY_EU_EN50549) {
		if (g_adcMv[1] < 200)
			g_logicIfExportPct = 3;
		else
			g_logicIfImportPct = g_logicIfExportPct = 100;
	} else {
		g_logicIfImportPct = g_logicIfExportPct = 100;
		g_logicIfState = LOGICIF_RUN;
	}
}
