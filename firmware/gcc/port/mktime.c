/* SPDX-License-Identifier: 0BSD */
/* mktime for the GCC build.
 *
 * The firmware calls mktime in two places (Clock_ToTimeT, BcdTime_ToTimeT) to turn the BCD
 * clock into seconds, and only compares or subtracts the results. The C library's mktime first
 * reads the TZ environment variable; that pulls its time-zone parser into the image (sscanf,
 * strtoul, getenv and their tables, about 6 KB) although there is no environment, so the
 * parser can never run and the result is always UTC.
 * This version gives the same seconds for the same calendar date and leaves the parser out.
 * It does not write back into the structure (the callers do not read it afterwards). */
#include <time.h>

time_t mktime(struct tm *t)
{
	static const unsigned short k_daysBefore[12] = { 0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334 };
	long year = t->tm_year + 1900L;
	long mon = t->tm_mon;
	long days;

	/* a month outside 0..11 moves the year, as in the library */
	year += mon / 12;
	mon %= 12;
	if (mon < 0)
	{
		mon += 12;
		year--;
	}
	days = (year - 1970) * 365L + (year - 1969) / 4 - (year - 1901) / 100 + (year - 1601) / 400;
	days += k_daysBefore[mon] + t->tm_mday - 1;
	if (mon > 1 && (year % 4 == 0 && (year % 100 != 0 || year % 400 == 0)))
		days++;
	return (time_t)days * 86400 + t->tm_hour * 3600L + t->tm_min * 60L + t->tm_sec;
}
