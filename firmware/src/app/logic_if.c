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
	if (g_countryCode == 2 || g_countryCode == 27 || g_countryCode == 45 || g_countryCode == 49
	    || g_countryCode == 100 || g_countryCode == 101 || g_countryCode == 102
	    || g_countryCode == 103 || g_countryCode == 104 || g_countryCode == 105) {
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
	} else if (g_countryCode == 0) {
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
	} else if (g_countryCode == 4 || g_countryCode == 6 || g_countryCode == 7 || g_countryCode == 8
	           || g_countryCode == 9 || g_countryCode == 11 || g_countryCode == 12
	           || g_countryCode == 16 || g_countryCode == 17 || g_countryCode == 22
	           || g_countryCode == 29 || g_countryCode == 30 || g_countryCode == 31
	           || g_countryCode == 33 || g_countryCode == 43) {
		if (g_adcMv[1] < 200)
			g_logicIfExportPct = 3;
		else
			g_logicIfImportPct = g_logicIfExportPct = 100;
	} else {
		g_logicIfImportPct = g_logicIfExportPct = 100;
		g_logicIfState = 0x55;
	}
}
