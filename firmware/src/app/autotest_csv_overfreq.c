/* Char-by-char CSV writer, first written as a tools\strexpand.py template (siblings: tools\autotestgen.py). */
/* 0x42F58 - auto test report (Italian CEI 0-21), over-frequency stage ph (81>S1 / 81>S2): set
 * and measured trip frequency and trip time */
#include <stdint.h>
#include "me3k/autotest.h"
#include "me3k/util.h"
#include "me3k/events.h"


void AutotestCsv_OverFreq(uint8_t ph)
{
	uint16_t v;

	g_csvLen = 0;
	CSV_PUT('C');
	CSV_PUT('h');
	CSV_PUT('e');
	CSV_PUT('c');
	CSV_PUT('k');
	CSV_PUT(' ');
	CSV_PUT('S');
	CSV_PUT('o');
	CSV_PUT('v');
	CSV_PUT('r');
	CSV_PUT('a');
	CSV_PUT('f');
	CSV_PUT('r');
	CSV_PUT('e');
	CSV_PUT('q');
	CSV_PUT('u');
	CSV_PUT('e');
	CSV_PUT('n');
	CSV_PUT('z');
	CSV_PUT('a');
	CSV_PUT(' ');
	CSV_PUT(ph + '0');
	CSV_PUT('\r');
	CSV_PUT('\n');
	CSV_PUT(' ');
	CSV_PUT(',');
	CSV_PUT('V');
	CSV_PUT('a');
	CSV_PUT('l');
	CSV_PUT('o');
	CSV_PUT('r');
	CSV_PUT('e');
	CSV_PUT(' ');
	CSV_PUT('i');
	CSV_PUT('m');
	CSV_PUT('p');
	CSV_PUT('o');
	CSV_PUT('s');
	CSV_PUT('t');
	CSV_PUT('a');
	CSV_PUT('t');
	CSV_PUT('o');
	CSV_PUT(',');
	CSV_PUT('V');
	CSV_PUT('a');
	CSV_PUT('l');
	CSV_PUT('o');
	CSV_PUT('r');
	CSV_PUT('e');
	CSV_PUT(' ');
	CSV_PUT('m');
	CSV_PUT('i');
	CSV_PUT('s');
	CSV_PUT('r');
	CSV_PUT('a');
	CSV_PUT('t');
	CSV_PUT('o');
	CSV_PUT('\r');
	CSV_PUT('\n');
	CSV_PUT('8');
	CSV_PUT('1');
	CSV_PUT('>');
	CSV_PUT('S');
	CSV_PUT(ph + '0');
	CSV_PUT(':');
	CSV_PUT(',');
	if (ph == 1)
		v = g_autoTestFreqLimits[ATLIM_OVER_S1] << 8 | g_autoTestFreqLimits[ATLIM_OVER_S1 + 1];
	else
		v = g_autoTestFreqLimits[ATLIM_OVER_S2] << 8 | g_autoTestFreqLimits[ATLIM_OVER_S2 + 1];
	BinToBcd16(g_bcdScratch, &v);
	CSV_BCD_HI(1);
	CSV_BCD_LO(1);
	CSV_PUT('.');
	CSV_BCD_HI(0);
	CSV_BCD_LO(0);
	CSV_PUT('H');
	CSV_PUT('z');
	CSV_PUT(',');
	if (ph == 1)
		BinToBcd16(g_bcdScratch, &g_at81oS1Value);
	else
		BinToBcd16(g_bcdScratch, &g_at81oS2Value);
	CSV_BCD_HI(1);
	CSV_BCD_LO(1);
	CSV_PUT('.');
	CSV_BCD_HI(0);
	CSV_BCD_LO(0);
	CSV_PUT('H');
	CSV_PUT('z');
	CSV_PUT('\r');
	CSV_PUT('\n');
	CSV_PUT('t');
	CSV_PUT('e');
	CSV_PUT('m');
	CSV_PUT('p');
	CSV_PUT('o');
	CSV_PUT(' ');
	CSV_PUT('d');
	CSV_PUT('i');
	CSV_PUT(' ');
	CSV_PUT('s');
	CSV_PUT('c');
	CSV_PUT('a');
	CSV_PUT('t');
	CSV_PUT('t');
	CSV_PUT('o');
	CSV_PUT(',');
	if (ph == 1)
		v = g_autoTestFreqLimits[ATLIM_OVER_S1_TIME] << 8 | g_autoTestFreqLimits[ATLIM_OVER_S1_TIME + 1];
	else
		v = 10;
	v = v * 10;
	BinToBcd16(g_bcdScratch, &v);
	if (g_bcdScratch[1] & 0xF0) {
		CSV_BCD_HI(1);
	}
	if (g_bcdScratch[1]) {
		CSV_BCD_LO(1);
	}
	CSV_BCD_HI(0);
	CSV_BCD_LO(0);
	CSV_PUT('m');
	CSV_PUT('s');
	CSV_PUT(',');
	if (ph == 1)
		BinToBcd16(g_bcdScratch, &g_at81oS1Time);
	else
		BinToBcd16(g_bcdScratch, &g_at81oS2Time);
	if (g_bcdScratch[1] & 0xF0) {
		CSV_BCD_HI(1);
	}
	if (g_bcdScratch[1]) {
		CSV_BCD_LO(1);
	}
	CSV_BCD_HI(0);
	CSV_BCD_LO(0);
	CSV_PUT('m');
	CSV_PUT('s');
	CSV_PUT('\r');
	CSV_PUT('\n');
	CSV_PUT('P');
	CSV_PUT('a');
	CSV_PUT('s');
	CSV_PUT('s');
	CSV_PUT('\r');
	CSV_PUT('\n');
	CSV_PUT(' ');
	CSV_PUT('\r');
	CSV_PUT('\n');
	AutotestCsv_Append();
}
