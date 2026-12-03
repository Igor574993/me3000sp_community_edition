/* 0x478A4 - end the auto test CSV line (" \r\n") and append it to the file */
#include <stdint.h>
#include "me3k/autotest.h"
#include "me3k/events.h"

extern char g_csvLine[];   /* 0x2007E878 */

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
