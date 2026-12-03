/* 0x45B58 - auto test CSV: "Data:,20YY-MM-DD" and "Ora:,HH:MM" lines from the clock (BCD) */
#include <stdint.h>
#include "me3k/autotest.h"
#include "me3k/events.h"
#include "me3k/clock.h"



void likely_AutotestCsv_DateTime(void)
{
	g_csvLen = 0;
	CSV_PUT('D');
	CSV_PUT('a');
	CSV_PUT('t');
	CSV_PUT('e');
	CSV_PUT(':');
	CSV_PUT(',');
	CSV_PUT('2');
	CSV_PUT('0');
	CSV_PUT('0' + (g_clockBcd[6] >> 4));
	CSV_PUT((g_clockBcd[6] & 0x0F) + '0');
	CSV_PUT('-');
	CSV_PUT('0' + (g_clockBcd[5] >> 4));
	CSV_PUT((g_clockBcd[5] & 0x0F) + '0');
	CSV_PUT('-');
	CSV_PUT('0' + (g_clockBcd[4] >> 4));
	CSV_PUT((g_clockBcd[4] & 0x0F) + '0');
	CSV_PUT(0xd);
	CSV_PUT(0xa);
	CSV_PUT('O');
	CSV_PUT('r');
	CSV_PUT('a');
	CSV_PUT(':');
	CSV_PUT(',');
	CSV_PUT('0' + (g_clockBcd[2] >> 4));
	CSV_PUT((g_clockBcd[2] & 0x0F) + '0');
	CSV_PUT(':');
	CSV_PUT('0' + (g_clockBcd[1] >> 4));
	CSV_PUT((g_clockBcd[1] & 0x0F) + '0');
	CSV_PUT(0xd);
	CSV_PUT(0xa);
	AutotestCsv_Append();
}
