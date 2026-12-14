/* Small ASCII number helpers used by the CSV log writers and the DSP firmware updater. */
#include <stdint.h>
#include "me3k/util.h"

/* 0x1A9B8 - decimal value of n characters, skipping '.' and ' ' */
int DecStrToInt(const uint8_t *s, uint8_t n)
{
	int v = 0;
	uint8_t i = 0;

	for (; i < n; i++) {
		if (s[i] != '.' && s[i] != ' ')
			v = 10 * v + (s[i] - '0');
	}
	return v;
}

/* 0x1A9E4 - convert n hex digits ('0'-'9', 'A'-'F') of g_hexText[] in place to 0..15 */
void HexCharsToNibbles(uint8_t i, uint8_t n)
{
	uint8_t k;

	for (k = 0; k < n; k++) {
		if (g_hexText[i] <= '9')
			g_hexText[i] = g_hexText[i] - '0';
		else
			g_hexText[i] = g_hexText[i] - 0x37;
		i++;
	}
}
