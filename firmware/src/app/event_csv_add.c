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

#define APPEND(c) g_csvLine[g_csvLen] = (c); g_csvLen++

void likely_EventCsv_Add(const u8 *s, u8 n)
{
	u8 i;

	OS_ENTER_CRITICAL();
	if (g_logBusy == 0) {
		OS_EXIT_CRITICAL();
		return;
	}
	g_logBusy = 1;
	OS_EXIT_CRITICAL();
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
}
