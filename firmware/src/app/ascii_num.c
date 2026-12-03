/* Small ASCII number helpers used by the CSV log writers and the DSP firmware updater. */
#include <stdint.h>
#include "me3k/util.h"

#define u8  uint8_t

extern u8 g_hexText[];     /* 0x100053EE maybe_g_energyPending + 0x122: hex text being converted */

/* 0x1A9B8 - decimal value of n characters, skipping '.' and ' ' */
int DecStrToInt(const u8 *s, u8 n)
{
	int v = 0;
	u8 i = 0;

	for (; i < n; i++) {
		if (s[i] != '.' && s[i] != ' ')
			v = 10 * v + (s[i] - '0');
	}
	return v;
}

/* 0x1A9E4 - convert n hex digits ('0'-'9', 'A'-'F') of g_hexText[] in place to 0..15 */
void HexCharsToNibbles(u8 i, u8 n)
{
	u8 k;

	for (k = 0; k < n; k++) {
		if (g_hexText[i] <= '9')
			g_hexText[i] = g_hexText[i] - '0';
		else
			g_hexText[i] = g_hexText[i] - 0x37;
		i++;
	}
}
