/* 0x47D48 - auto test CSV: "Numero di serie:,<serial number>" and an empty line */
#include <stdint.h>
#include "me3k/autotest.h"
#include "me3k/events.h"
#include "me3k/settings.h"



void AutotestCsv_Serial(void)
{
	g_csvLen = 0;
	CSV_PUT('N');
	CSV_PUT('u');
	CSV_PUT('m');
	CSV_PUT('e');
	CSV_PUT('r');
	CSV_PUT('o');
	CSV_PUT(' ');
	CSV_PUT('d');
	CSV_PUT('i');
	CSV_PUT(' ');
	CSV_PUT('s');
	CSV_PUT('e');
	CSV_PUT('r');
	CSV_PUT('i');
	CSV_PUT('e');
	CSV_PUT(':');
	CSV_PUT(',');
	CSV_PUT(g_productSN[0]);
	CSV_PUT(g_productSN[1]);
	CSV_PUT(g_productSN[2]);
	CSV_PUT(g_productSN[3]);
	CSV_PUT(g_productSN[4]);
	CSV_PUT(g_productSN[5]);
	CSV_PUT(g_productSN[6]);
	CSV_PUT(g_productSN[7]);
	CSV_PUT(g_productSN[8]);
	CSV_PUT(g_productSN[9]);
	CSV_PUT(g_productSN[10]);
	CSV_PUT(g_productSN[11]);
	CSV_PUT(g_productSN[12]);
	CSV_PUT(g_productSN[13]);
	CSV_PUT('\r');
	CSV_PUT('\n');
	CSV_PUT(' ');
	CSV_PUT('\r');
	CSV_PUT('\n');
	AutotestCsv_Append();
}
