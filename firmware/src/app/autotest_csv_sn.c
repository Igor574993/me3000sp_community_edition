/* 0x47D48 - auto test CSV: "Numero di serie:,<serial number>" and an empty line */
#include <stdint.h>

extern uint8_t g_csvLen;
extern char g_csvLine[];   /* 0x2007E878 */
extern uint8_t g_productSN[];
extern void AutotestCsv_Append(void);

#define APPEND(c) g_csvLine[g_csvLen] = (c); g_csvLen++

void likely_AutotestCsv_Serial(void)
{
	g_csvLen = 0;
	APPEND('N');
	APPEND('u');
	APPEND('m');
	APPEND('e');
	APPEND('r');
	APPEND('o');
	APPEND(' ');
	APPEND('d');
	APPEND('i');
	APPEND(' ');
	APPEND('s');
	APPEND('e');
	APPEND('r');
	APPEND('i');
	APPEND('e');
	APPEND(':');
	APPEND(',');
	APPEND(g_productSN[0]);
	APPEND(g_productSN[1]);
	APPEND(g_productSN[2]);
	APPEND(g_productSN[3]);
	APPEND(g_productSN[4]);
	APPEND(g_productSN[5]);
	APPEND(g_productSN[6]);
	APPEND(g_productSN[7]);
	APPEND(g_productSN[8]);
	APPEND(g_productSN[9]);
	APPEND(g_productSN[10]);
	APPEND(g_productSN[11]);
	APPEND(g_productSN[12]);
	APPEND(g_productSN[13]);
	APPEND(0xd);
	APPEND(0xa);
	APPEND(' ');
	APPEND(0xd);
	APPEND(0xa);
	AutotestCsv_Append();
}
