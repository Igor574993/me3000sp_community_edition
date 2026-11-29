/* 0x4740C - event CSV record: "hh:mm:ss," + n bytes of s + "," then LogPending_Flush (when the
 * line fits in the 200-byte buffer); guarded by g_logBusy */
#include <stdint.h>

#define u8 uint8_t

void __svc(0) OS_Svc(int op);
#define OS_ENTER_CRITICAL()  OS_Svc(2)
#define OS_EXIT_CRITICAL()   OS_Svc(3)

extern u8 g_logBusy;
extern struct { u8 b0; struct { u8 pending : 1; u8 f1 : 7; } b1; } g_sysFlags;
extern u8 g_csvLen;
extern char g_csvLine[];   /* 0x2007E878 */
extern u8 g_clockBcd[7];   /* 0x2007C0A6 */
extern void LogPending_Flush(void);
#ifndef __CC_ARM
extern int CE_EventLog_Enter(void);     /* gcc/port/ce_menu.c */
extern void CE_EventLog_Leave(void);
#endif

#define APPEND(c) g_csvLine[g_csvLen] = (c); g_csvLen++

void likely_EventCsv_Add(const u8 *s, u8 n)
{
	u8 i;

#ifndef __CC_ARM
	/* Bug of the original: the guard below returns when the flag is 0, and nothing ever sets
	 * it, so the event log on the SD card was never written. In the Community Edition the
	 * log is a setting (Community Extras, SD Card Event Log; off by default), and the guard
	 * does what it was meant to do. See gcc/port/ce_menu.c for the rules of the hook. */
	if (!CE_EventLog_Enter())
		return;
	OS_ENTER_CRITICAL();
	if (g_logBusy != 0) {
		OS_EXIT_CRITICAL();
		CE_EventLog_Leave();
		return;
	}
	g_logBusy = 1;
	OS_EXIT_CRITICAL();
#else
	OS_ENTER_CRITICAL();
	if (g_logBusy == 0) {
		OS_EXIT_CRITICAL();
		return;
	}
	g_logBusy = 1;
	OS_EXIT_CRITICAL();
#endif
	g_sysFlags.b1.pending = 1;
	g_csvLen = 0;
	if (g_csvLen + n < 200) {
		APPEND('0' + (g_clockBcd[2] >> 4));
		APPEND((g_clockBcd[2] & 0x0F) + '0');
		APPEND(':');
		APPEND('0' + (g_clockBcd[1] >> 4));
		APPEND((g_clockBcd[1] & 0x0F) + '0');
		APPEND(':');
		APPEND('0' + (g_clockBcd[0] >> 4));
		APPEND((g_clockBcd[0] & 0x0F) + '0');
		APPEND(',');
		for (i = 0; i < n; i++) {
			APPEND(s[i]);
		}
		APPEND(',');
		LogPending_Flush();
	}
	g_logBusy = 0;
#ifndef __CC_ARM
	CE_EventLog_Leave();
#endif
}
