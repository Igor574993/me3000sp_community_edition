/* 0x47588 - auto test CSV: "Modello:,<rated power>W" from the DSP model index g_dspModelIdx */
#include <stdint.h>
#include "me3k/autotest.h"
#include "me3k/dsplink.h"
#include "me3k/events.h"


#define APPEND4(a, b, c, d) CSV_PUT(a); CSV_PUT(b); CSV_PUT(c); CSV_PUT(d)

void AutotestCsv_Model(void)
{
	g_csvLen = 0;
	CSV_PUT('M');
	CSV_PUT('o');
	CSV_PUT('d');
	CSV_PUT('e');
	CSV_PUT('l');
	CSV_PUT('l');
	CSV_PUT('o');
	CSV_PUT(':');
	CSV_PUT(',');
	if (g_dspModelIdx == 0) {
		APPEND4('3', '0', '0', '0');
	} else if (g_dspModelIdx == 1) {
		APPEND4('3', '6', '8', '0');
	} else if (g_dspModelIdx == 2) {
		APPEND4('4', '0', '0', '0');
	} else if (g_dspModelIdx == 3) {
		APPEND4('4', '6', '0', '0');
	} else if (g_dspModelIdx == 4) {
		APPEND4('5', '0', '0', '0');
	} else {
		APPEND4('6', '0', '0', '0');
	}
	CSV_PUT('W');
	CSV_PUT('\r');
	CSV_PUT('\n');
	AutotestCsv_Append();
}
