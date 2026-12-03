/* 0x20824 - collect the 8-byte records of g_eventRecs whose first byte is one of the ids in
 * g_activeEventCodes[0..count-1] (1..0xA9) into g_activeEventRecs, count = maybe_g_activeEvents[1];
 * the table is searched in the order given by EventRec_Offset(0..99). Under g_mtx3. */
#include <stdint.h>
#include "me3k/events.h"
#include "me3k/ui.h"
#include "me3k/util.h"
#include "me3k/as_built.h"
ME3K_AS_BUILT(uint8_t, EventRec_Offset_u8, EventRec_Offset, (uint8_t x));   /* defined returning int; see me3k/as_built.h */

#define u8  uint8_t
#define u16 uint16_t

typedef struct os_event OS_EVENT;
extern void OSMutexPend(OS_EVENT *pevent, u16 timeout, u8 *err);
extern u8 OSMutexPost(OS_EVENT *pevent);
extern OS_EVENT *g_mtx3;
extern u8 g_activeEventCodes[];   /* 0x1000147C */
extern u8 g_eventRecs[];   /* 0x10000FCC */
extern u8 g_activeEventRecs[];   /* 0x100012EC */
extern u8 maybe_g_activeEvents[];   /* 0x2007C358 */

void ActiveEvents_Collect(void)
{
	u8 err;
	u8 i;
	u8 n = 0;
	u8 idx;
	u8 j;

	OSMutexPend(g_mtx3, 0, &err);
	for (i = 0; i < maybe_g_activeEvents[1]; i++) {
		if (g_activeEventCodes[i] > 0 && g_activeEventCodes[i] < 0xAA) {
			for (j = 0; j < 100; j++) {
				idx = EventRec_Offset_u8(j);
				if (g_eventRecs[idx] == g_activeEventCodes[i]) {
					MemCopy16(&g_activeEventRecs[n * 8], &g_eventRecs[idx], 8);
					n++;
					if (maybe_g_activeEvents[1] == n) {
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
extern u8 g_countryCode;

void CountryStdVersion_Text(u8 *buf)
{
	if (g_countryCode == 0 || g_countryCode == 13 || g_countryCode == 14 || g_countryCode == 28
	    || g_countryCode == 34 || g_countryCode == 105 || g_countryCode == 106) {
		buf[0] = 'V';
		buf[1] = '2';
		buf[2] = '.';
		buf[3] = '6';
		buf[4] = '0';
	} else if (g_countryCode == 8 || g_countryCode == 43) {
		buf[0] = 'V';
		buf[1] = '2';
		buf[2] = '.';
		buf[3] = '8';
		buf[4] = '0';
	} else if (g_countryCode == 1) {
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
