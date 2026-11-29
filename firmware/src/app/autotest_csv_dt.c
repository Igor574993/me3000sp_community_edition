/* 0x45B58 - auto test CSV: "Data:,20YY-MM-DD" and "Ora:,HH:MM" lines from the clock (BCD) */
#include <stdint.h>

extern uint8_t g_csvLen;
extern char g_csvLine[];   /* 0x2007E878 */
extern uint8_t g_clockBcd[7];   /* 0x2007C0A6 */
extern void AutotestCsv_Append(void);

#define APPEND(c) g_csvLine[g_csvLen] = (c); g_csvLen++

void likely_AutotestCsv_DateTime(void)
{
	g_csvLen = 0;
	APPEND('D');
	APPEND('a');
	APPEND('t');
	APPEND('e');
	APPEND(':');
	APPEND(',');
	APPEND('2');
	APPEND('0');
	APPEND('0' + (g_clockBcd[6] >> 4));
	APPEND((g_clockBcd[6] & 0x0F) + '0');
	APPEND('-');
	APPEND('0' + (g_clockBcd[5] >> 4));
	APPEND((g_clockBcd[5] & 0x0F) + '0');
	APPEND('-');
	APPEND('0' + (g_clockBcd[4] >> 4));
	APPEND((g_clockBcd[4] & 0x0F) + '0');
	APPEND(0xd);
	APPEND(0xa);
	APPEND('O');
	APPEND('r');
	APPEND('a');
	APPEND(':');
	APPEND(',');
	APPEND('0' + (g_clockBcd[2] >> 4));
	APPEND((g_clockBcd[2] & 0x0F) + '0');
	APPEND(':');
	APPEND('0' + (g_clockBcd[1] >> 4));
	APPEND((g_clockBcd[1] & 0x0F) + '0');
	APPEND(0xd);
	APPEND(0xa);
	AutotestCsv_Append();
}
