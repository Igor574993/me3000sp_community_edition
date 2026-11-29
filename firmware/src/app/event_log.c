/* Event log header in EEPROM (0x1000: checksum, count, ...; records from 0x1005). */
#include <stdint.h>

#define u8  uint8_t
#define u16 uint16_t

typedef struct {
	u8 sum;          /* +0x00 checksum of bytes 1..16 */
	u8 count;        /* +0x01 */
	u8 _2[3];
	u8 rec[6];       /* +0x05 record being written */
	u8 time[6];      /* +0x0B its time stamp */
} EventLog_t;

extern EventLog_t g_eventLogState;   /* 0x10001684 */
extern int Eeprom_Read(void *dst, u16 addr, u16 len);
extern void Eeprom_Write(const void *src, u16 addr, u16 len);
extern void Eeprom_Fill(u16 addr, u16 len, u8 val);
extern u16 EventLogRec_Addr(u16 v);   /* 0x1B8F8 */
extern u8 ByteSum_Plus1(const u8 *p, u16 n);
extern void __aeabi_memclr(void *p, unsigned n);
extern void BcdTime_CopyNoWday(u8 *t), EeRec1684_Save(void);

/* 0x4D8F4 - time stamp the current record and write it */
void EventLog_StampWrite(void)
{
	u16 a;
	BcdTime_CopyNoWday(g_eventLogState.time);
	a = EventLogRec_Addr(0x1005);
	Eeprom_Write(g_eventLogState.rec, a, 12);
	EeRec1684_Save();
}

/* 0x4D91C - clear the event log */
void EventLog_Clear(void)
{
	__aeabi_memclr(&g_eventLogState, 0x11);
	g_eventLogState.count = 0;
	Eeprom_Fill(0x1000, 0x7D, 0);
	EeRec1684_Save();
}

/* 0x4D944 - load the event log header; clear it when it is invalid */
void EventLog_LoadHeader(void)
{
	u16 a;
	Eeprom_Read(&g_eventLogState, 0x1000, 5);
	a = EventLogRec_Addr(0x1005);
	Eeprom_Read(g_eventLogState.rec, a, 12);
	if (g_eventLogState.count >= 10 || ByteSum_Plus1(&g_eventLogState.count, 16) != g_eventLogState.sum)
		EventLog_Clear();
}
extern void Bcd_IncN(u8 *p, u8 n), MemFill(void *p, u8 v, unsigned n);

/* 0x4D98C - start a new event record (ring of 10) */
void EventLog_NewRecord(void)
{
	u16 a;
	Bcd_IncN(g_eventLogState._2, 3);
	if (g_eventLogState.count)
		g_eventLogState.count--;
	else
		g_eventLogState.count = 9;
	Eeprom_Write(&g_eventLogState.count, 0x1001, 4);
	BcdTime_CopyNoWday(g_eventLogState.rec);
	MemFill(g_eventLogState.time, 0, 6);
	a = EventLogRec_Addr(0x1005);
	Eeprom_Write(g_eventLogState.rec, a, 12);
	EeRec1684_Save();
}