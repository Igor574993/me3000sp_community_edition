/* 0x478A4 - end the auto test CSV line (" \r\n") and append it to the file */
#include <stdint.h>

extern uint8_t g_csvLen;
extern char g_csvLine[];   /* 0x2007E878 */
extern void AutotestCsv_Append(void);

void likely_AutotestCsv_EndLine(void)
{
	g_csvLen = 0;
	g_csvLine[g_csvLen] = ' ';
	g_csvLen++;
	g_csvLine[g_csvLen] = '\r';
	g_csvLen++;
	g_csvLine[g_csvLen] = '\n';
	g_csvLen++;
	AutotestCsv_Append();
}
