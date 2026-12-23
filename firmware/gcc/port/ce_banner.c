/* SPDX-License-Identifier: 0BSD */
/* Boot screen additions of the Community Edition (GCC build only, called from the
 * "System Initializing..." message): the edition name centred on text row 5, "based on Sofar
 * V3.64" on row 6 and "CE <version>  <build date>" right-aligned on the bottom row (8). The LCD has 27 text
 * columns and 9 rows. The screen stays as long as the original one (until Task08 opens the
 * home screen); nothing waits for the banner. */
#include <stdint.h>
#include "../version.h"
#include "me3k_enums.h"
#include "me3k/ce.h"
#include "me3k/lcd.h"
#include "ucos_ii.h"


/* The marker at the end of the image (see version.h; placed by the linker script, section
 * .ce_marker at 0x77FE0, the last 32 bytes of the image). Nothing in this image reads it: it is for the firmware that will be
 * asked to install this file, and for people. */
_Static_assert(sizeof(ME3K_CE_MARK_TEXT) <= ME3K_CE_MARK_LEN, "marker text too long for its 32 bytes");
const char k_ceMarker[ME3K_CE_MARK_LEN] __attribute__((section(".ce_marker"), used)) = ME3K_CE_MARK_TEXT;

/* "CE<version>" between the date and the time on the home screen (text row 8, from column 12;
 * the original has blanks there), for the first minute the home screen is drawn after a start: after
 * an update one look at the home screen shows that the new version runs. Afterwards the line is
 * Sofar's again. Called by Home_DrawDateLine after its glyphs (src/app/date_line.c); not in a debug
 * build, which shows "DBG" there all the time. */
_Static_assert(sizeof("CE" ME3K_CE_VERSION) - 1 <= 6, "CE version too long for the gap of the date line");
void CE_DateLineVersion(void)
{
	static uint32_t s_first;
	static uint8_t s_over;

	if (s_over)
		return;
	if (s_first == 0)
		s_first = (OSTime - 1) | 1;             /* never 0, never ahead of OSTime: "OSTime | 1" was, at an even tick, and the minute was over at once */
	if (OSTime - s_first >= 60UL * OS_TICKS_PER_SEC)
	{
		s_over = 1;
		return;
	}
	LCD_DrawText(12, 8, "CE" ME3K_CE_VERSION, 0);
}

/* the build date as "yyyy-mm-dd" (10 characters + NUL) from the compiler's "Mmm dd yyyy" */
void CE_BuildDate(char *out)
{
	static const char mon[] = "JanFebMarAprMayJunJulAugSepOctNovDec";
	const char *d = __DATE__;
	int i, n = 0, m = 1;

	for (i = 0; i < 12; i++)
		if (d[0] == mon[3 * i] && d[1] == mon[3 * i + 1] && d[2] == mon[3 * i + 2])
			m = i + 1;
	for (i = 7; i < 11; i++)
		out[n++] = d[i];
	out[n++] = '-';
	out[n++] = (char)('0' + m / 10);
	out[n++] = (char)('0' + m % 10);
	out[n++] = '-';
	out[n++] = d[4] == ' ' ? '0' : d[4];
	out[n++] = d[5];
	out[n] = 0;
}

/* The version is written "CE <version>" and the Sofar version it is built from is named on the
 * line below the edition name: a Community Edition number (1.5) is not a Sofar version (3.20,
 * 3.64) and was taken for one. */
void CE_DrawBootBanner(void)
{
	const char *v = ME3K_CE_VERSION, *d = ME3K_CE_DSP_VERSION;
	static const char based[] = "based on Sofar ";
	char buf[28];
	int n = 0, i;

	buf[n++] = 'C';
	buf[n++] = 'E';
	buf[n++] = ' ';
	while (*v && n < 12)
		buf[n++] = *v++;
	buf[n++] = ' ';
	buf[n++] = ' ';
	CE_BuildDate(buf + n);
	LCD_DrawTextAligned(ALIGN_CENTER, 0, 5, ME3K_CE_NAME, 0);
	LCD_DrawTextAligned(ALIGN_RIGHT, 0, 8, buf, 0);
	for (n = 0; based[n]; n++)                /* "based on Sofar V3.64" from "V364" */
		buf[n] = based[n];
	for (i = 0; d[i] && n < 26; i++)
	{
		if (i == 2)
			buf[n++] = '.';
		buf[n++] = d[i];
	}
	buf[n] = 0;
	LCD_DrawTextAligned(ALIGN_CENTER, 0, 6, buf, 0);
}
