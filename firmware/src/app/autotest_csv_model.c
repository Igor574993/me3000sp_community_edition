/* 0x47588 - auto test CSV: "Modello:,<rated power>W" from the DSP model index g_dspModelIdx */
#include <stdint.h>

extern uint8_t g_csvLen;
extern char g_csvLine[];   /* 0x2007E878 */
extern void AutotestCsv_Append(void);

#define APPEND(c) g_csvLine[g_csvLen] = (c); g_csvLen++
#define APPEND4(a, b, c, d) APPEND(a); APPEND(b); APPEND(c); APPEND(d)
extern uint16_t g_dspModelIdx;   /* 0x2007C100 */

void likely_AutotestCsv_Model(void)
{
	g_csvLen = 0;
	APPEND('M');
	APPEND('o');
	APPEND('d');
	APPEND('e');
	APPEND('l');
	APPEND('l');
	APPEND('o');
	APPEND(':');
	APPEND(',');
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
	APPEND('W');
	APPEND(0xd);
	APPEND(0xa);
	AutotestCsv_Append();
}
