/* Char-by-char CSV writer, first written as a tools\strexpand.py template (siblings: tools\autotestgen.py). */
/* 0x42F58 - auto test report (Italian CEI 0-21), over-frequency stage ph (81>S1 / 81>S2): set
 * and measured trip frequency and trip time */
#include <stdint.h>

#define u8  uint8_t
#define u16 uint16_t

extern uint8_t g_csvLen;
extern char g_csvLine[];   /* 0x2007E878 */
extern u8 likely_g_autoTestFreqLimits[16];             /* 0x10000DE8 DSP auto test limits (big-endian u16) */
extern u8 g_bcdScratch[4];              /* 0x10000E38 BCD scratch */
extern u16 likely_g_at81oS1Value, likely_g_at81oS1Time, likely_g_at81oS2Value, likely_g_at81oS2Time;   /* 0x2007C080 0x2007C082 0x2007C084 0x2007C086 measured f / t */
extern void BinToBcd16(u8 *dst, u16 *v);
extern void AutotestCsv_Append(void);

#define APPEND(c) g_csvLine[g_csvLen] = (c); g_csvLen++
#define HI(k) APPEND('0' + ((unsigned)g_bcdScratch[k] >> 4))
#define LO(k) APPEND((g_bcdScratch[k] & 0x0F) + '0')

void maybe_AutotestCsv_OverFreq(u8 ph)
{
	u16 v;

	g_csvLen = 0;
	APPEND('C');
	APPEND('h');
	APPEND('e');
	APPEND('c');
	APPEND('k');
	APPEND(' ');
	APPEND('S');
	APPEND('o');
	APPEND('v');
	APPEND('r');
	APPEND('a');
	APPEND('f');
	APPEND('r');
	APPEND('e');
	APPEND('q');
	APPEND('u');
	APPEND('e');
	APPEND('n');
	APPEND('z');
	APPEND('a');
	APPEND(' ');
	APPEND(ph + '0');
	APPEND(0xd);
	APPEND(0xa);
	APPEND(' ');
	APPEND(',');
	APPEND('V');
	APPEND('a');
	APPEND('l');
	APPEND('o');
	APPEND('r');
	APPEND('e');
	APPEND(' ');
	APPEND('i');
	APPEND('m');
	APPEND('p');
	APPEND('o');
	APPEND('s');
	APPEND('t');
	APPEND('a');
	APPEND('t');
	APPEND('o');
	APPEND(',');
	APPEND('V');
	APPEND('a');
	APPEND('l');
	APPEND('o');
	APPEND('r');
	APPEND('e');
	APPEND(' ');
	APPEND('m');
	APPEND('i');
	APPEND('s');
	APPEND('r');
	APPEND('a');
	APPEND('t');
	APPEND('o');
	APPEND(0xd);
	APPEND(0xa);
	APPEND('8');
	APPEND('1');
	APPEND('>');
	APPEND('S');
	APPEND(ph + '0');
	APPEND(':');
	APPEND(',');
	if (ph == 1)
		v = likely_g_autoTestFreqLimits[2] << 8 | likely_g_autoTestFreqLimits[3];
	else
		v = likely_g_autoTestFreqLimits[6] << 8 | likely_g_autoTestFreqLimits[7];
	BinToBcd16(g_bcdScratch, &v);
	HI(1);
	LO(1);
	APPEND('.');
	HI(0);
	LO(0);
	APPEND('H');
	APPEND('z');
	APPEND(',');
	if (ph == 1)
		BinToBcd16(g_bcdScratch, &likely_g_at81oS1Value);
	else
		BinToBcd16(g_bcdScratch, &likely_g_at81oS2Value);
	HI(1);
	LO(1);
	APPEND('.');
	HI(0);
	LO(0);
	APPEND('H');
	APPEND('z');
	APPEND(0xd);
	APPEND(0xa);
	APPEND('t');
	APPEND('e');
	APPEND('m');
	APPEND('p');
	APPEND('o');
	APPEND(' ');
	APPEND('d');
	APPEND('i');
	APPEND(' ');
	APPEND('s');
	APPEND('c');
	APPEND('a');
	APPEND('t');
	APPEND('t');
	APPEND('o');
	APPEND(',');
	if (ph == 1)
		v = likely_g_autoTestFreqLimits[4] << 8 | likely_g_autoTestFreqLimits[5];
	else
		v = 10;
	v = v * 10;
	BinToBcd16(g_bcdScratch, &v);
	if (g_bcdScratch[1] & 0xF0) {
		HI(1);
	}
	if (g_bcdScratch[1]) {
		LO(1);
	}
	HI(0);
	LO(0);
	APPEND('m');
	APPEND('s');
	APPEND(',');
	if (ph == 1)
		BinToBcd16(g_bcdScratch, &likely_g_at81oS1Time);
	else
		BinToBcd16(g_bcdScratch, &likely_g_at81oS2Time);
	if (g_bcdScratch[1] & 0xF0) {
		HI(1);
	}
	if (g_bcdScratch[1]) {
		LO(1);
	}
	HI(0);
	LO(0);
	APPEND('m');
	APPEND('s');
	APPEND(0xd);
	APPEND(0xa);
	APPEND('P');
	APPEND('a');
	APPEND('s');
	APPEND('s');
	APPEND(0xd);
	APPEND(0xa);
	APPEND(' ');
	APPEND(0xd);
	APPEND(0xa);
	AutotestCsv_Append();
}
