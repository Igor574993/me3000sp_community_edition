/* Event log header in EEPROM (0x1000: checksum, count, ...; records from 0x1005). */
#include <stdint.h>
#include "me3k/clock.h"
#include "me3k/eeprom.h"
#include "me3k/events.h"
#include "me3k/settings.h"
#include "me3k/util.h"

/* 0x4D8F4 - time stamp the current record and write it */
void EventLog_StampWrite(void)
{
	uint16_t a;
	BcdTime_CopyNoWday(g_eventLogState.time);
	a = EventLogRec_Addr(EE_EVENT_LOG_RECS);
	Eeprom_Write(g_eventLogState.rec, a, 12);
	EventLogState_Save();
}

/* 0x4D91C - clear the event log */
void EventLog_Clear(void)
{
	__aeabi_memclr(&g_eventLogState, 0x11);
	g_eventLogState.count = 0;
	Eeprom_Fill(EE_EVENT_LOG, 0x7D, 0);
	EventLogState_Save();
}

/* 0x4D944 - load the event log header; clear it when it is invalid */
void EventLog_LoadHeader(void)
{
	uint16_t a;
	Eeprom_Read(&g_eventLogState, EE_EVENT_LOG, 5);
	a = EventLogRec_Addr(EE_EVENT_LOG_RECS);
	Eeprom_Read(g_eventLogState.rec, a, 12);
	if (g_eventLogState.count >= EELOG_SLOTS || ByteSum_Plus1(&g_eventLogState.count, 16) != g_eventLogState.sum)
		EventLog_Clear();
}

/* 0x4D98C - start a new event record (ring of 10) */
void EventLog_NewRecord(void)
{
	uint16_t a;
	Bcd_IncN(g_eventLogState.r2, 3);
	if (g_eventLogState.count)
		g_eventLogState.count--;
	else
		g_eventLogState.count = EELOG_SLOTS - 1;
	Eeprom_Write(&g_eventLogState.count, EE_EVENT_LOG + 1, 4);
	BcdTime_CopyNoWday(g_eventLogState.rec);
	MemFill(g_eventLogState.time, 0, 6);
	a = EventLogRec_Addr(EE_EVENT_LOG_RECS);
	Eeprom_Write(g_eventLogState.rec, a, 12);
	EventLogState_Save();
}