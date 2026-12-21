/* 0x20824 - collect the 8-byte records of g_eventRecs whose first byte is one of the ids in
 * g_activeEventCodes[0..count-1] (1..0xA9) into g_activeEventRecs, count = g_activeEvents[1];
 * the table is searched in the order given by EventRec_Offset(0..99). Under g_mtx3. */
#include <stdint.h>
#include "me3k/events.h"
#include "me3k/ui.h"
#include "me3k/util.h"
#include "me3k/as_built.h"
#include "me3k/settings.h"
#include "me3k/os.h"
ME3K_AS_BUILT(uint8_t, EventRec_Offset_u8, EventRec_Offset, (uint8_t x));   /* defined returning int; see me3k/as_built.h */

void ActiveEvents_Collect(void)
{
	uint8_t err;
	uint8_t i;
	uint8_t n = 0;
	uint8_t idx;
	uint8_t j;

	OSMutexPend(g_mtx3, 0, &err);
	for (i = 0; i < g_activeEvents.count; i++) {
		if (g_activeEventCodes[i] > 0 && g_activeEventCodes[i] < EVENT_CODE_NONE) {
			for (j = 0; j < EVENTREC_COUNT; j++) {
				idx = EventRec_Offset_u8(j);
				if (g_eventRecs[idx] == g_activeEventCodes[i]) {
					MemCopy16(g_activeEventRecs[n], &g_eventRecs[idx], EVENTREC_SIZE);
					n++;
					if (g_activeEvents.count == n) {
						OSMutexPost(g_mtx3);
						return;
					}
					break;
				}
			}
		}
	}
	OSMutexPost(g_mtx3);
}

/* 0x2133C - version of the grid standard for the country: "V2.60", "V2.80", "V2.00" or "V1.00" */

void CountryStdVersion_Text(uint8_t *buf)
{
	if (g_countryCode == COUNTRY_GERMANY_VDE4105 || g_countryCode == COUNTRY_GERMANY_BDEW
	    || g_countryCode == COUNTRY_GERMANY_VDE0126 || g_countryCode == COUNTRY_BRAZIL
	    || g_countryCode == COUNTRY_BRAZIL_LV || g_countryCode == COUNTRY_BRAZIL_230 || g_countryCode == COUNTRY_BRAZIL_254) {
		buf[0] = 'V';
		buf[1] = '2';
		buf[2] = '.';
		buf[3] = '6';
		buf[4] = '0';
	} else if (g_countryCode == COUNTRY_BELGIUM || g_countryCode == COUNTRY_EU_EN50549) {
		buf[0] = 'V';
		buf[1] = '2';
		buf[2] = '.';
		buf[3] = '8';
		buf[4] = '0';
	} else if (g_countryCode == COUNTRY_CEI021_INTERNAL) {
		buf[0] = 'V';
		buf[1] = '2';
		buf[2] = '.';
		buf[3] = '0';
		buf[4] = '0';
	} else {
		buf[0] = 'V';
		buf[1] = '1';
		buf[2] = '.';
		buf[3] = '0';
		buf[4] = '0';
	}
}
