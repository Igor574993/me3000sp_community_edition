/* 0x48050 - auto test CSV: "Versione FW,V3.00" */
#include <stdint.h>
#include "me3k/autotest.h"
#include "me3k/events.h"



void AutotestCsv_Version(void)
{
	g_csvLen = 0;
	CSV_PUT('V');
	CSV_PUT('e');
	CSV_PUT('r');
	CSV_PUT('s');
	CSV_PUT('i');
	CSV_PUT('o');
	CSV_PUT('n');
	CSV_PUT('e');
	CSV_PUT(' ');
	CSV_PUT('F');
	CSV_PUT('W');
	CSV_PUT(',');
	CSV_PUT('V');
	CSV_PUT('3');
	CSV_PUT('.');
	CSV_PUT('0');
	CSV_PUT('0');
	CSV_PUT('\r');
	CSV_PUT('\n');
	AutotestCsv_Append();
}
