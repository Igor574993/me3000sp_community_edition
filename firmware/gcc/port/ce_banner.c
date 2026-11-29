/* Boot screen additions of the Community Edition (GCC build only, called from the
 * "System Initializing..." message): the edition name centred on text row 5 and
 * "v<version> <build date>" right-aligned on the bottom row (8). The LCD has 27 text
 * columns and 9 rows. The screen stays as long as the original one (until Task08 opens the
 * home screen); nothing waits for the banner. */
#include <stdint.h>
#include "../version.h"

extern void LCD_DrawTextAligned(uint8_t mode, uint8_t col, uint8_t row, const char *s, uint8_t inv);

void CE_DrawBootBanner(void)
{
	static const char mon[] = "JanFebMarAprMayJunJulAugSepOctNovDec";
	const char *d = __DATE__;                 /* "Mmm dd yyyy" */
	const char *v = ME3K_CE_VERSION;
	char buf[28];
	int i, n = 0, m = 1;

	for (i = 0; i < 12; i++)
		if (d[0] == mon[3 * i] && d[1] == mon[3 * i + 1] && d[2] == mon[3 * i + 2])
			m = i + 1;
	buf[n++] = 'v';
	while (*v && n < 12)
		buf[n++] = *v++;
	buf[n++] = ' ';
	for (i = 7; i < 11; i++)                  /* yyyy-mm-dd */
		buf[n++] = d[i];
	buf[n++] = '-';
	buf[n++] = (char)('0' + m / 10);
	buf[n++] = (char)('0' + m % 10);
	buf[n++] = '-';
	buf[n++] = d[4] == ' ' ? '0' : d[4];
	buf[n++] = d[5];
	buf[n] = 0;
	LCD_DrawTextAligned(1, 0, 5, ME3K_CE_NAME, 0);
	LCD_DrawTextAligned(2, 0, 8, buf, 0);
}
