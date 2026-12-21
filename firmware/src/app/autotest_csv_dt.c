/* 0x45B58 - auto test CSV: "Data:,20YY-MM-DD" and "Ora:,HH:MM" lines from the clock (BCD) */
#include <stdint.h>
#include "me3k/autotest.h"
#include "me3k/events.h"
#include "me3k/clock.h"



void AutotestCsv_DateTime(void)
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
	CSV_PUT('0' + (g_clockBcd.year >> 4));
	CSV_PUT((g_clockBcd.year & 0x0F) + '0');
	CSV_PUT('-');
	CSV_PUT('0' + (g_clockBcd.month >> 4));
	CSV_PUT((g_clockBcd.month & 0x0F) + '0');
	CSV_PUT('-');
	CSV_PUT('0' + (g_clockBcd.day >> 4));
	CSV_PUT((g_clockBcd.day & 0x0F) + '0');
	CSV_PUT('\r');
	CSV_PUT('\n');
	CSV_PUT('O');
	CSV_PUT('r');
	CSV_PUT('a');
	CSV_PUT(':');
	CSV_PUT(',');
	CSV_PUT('0' + (g_clockBcd.hour >> 4));
	CSV_PUT((g_clockBcd.hour & 0x0F) + '0');
	CSV_PUT(':');
	CSV_PUT('0' + (g_clockBcd.min >> 4));
	CSV_PUT((g_clockBcd.min & 0x0F) + '0');
	CSV_PUT('\r');
	CSV_PUT('\n');
	AutotestCsv_Append();
}
