/* 0x48050 - auto test CSV: "Versione FW,V3.00" */
#include <stdint.h>

extern uint8_t g_csvLen;
extern char g_csvLine[];   /* 0x2007E878 */
extern void AutotestCsv_Append(void);

#define APPEND(c) g_csvLine[g_csvLen] = (c); g_csvLen++

void likely_AutotestCsv_Version(void)
{
	g_csvLen = 0;
	APPEND('V');
	APPEND('e');
	APPEND('r');
	APPEND('s');
	APPEND('i');
	APPEND('o');
	APPEND('n');
	APPEND('e');
	APPEND(' ');
	APPEND('F');
	APPEND('W');
	APPEND(',');
	APPEND('V');
	APPEND('3');
	APPEND('.');
	APPEND('0');
	APPEND('0');
	APPEND(0xd);
	APPEND(0xa);
	AutotestCsv_Append();
}
