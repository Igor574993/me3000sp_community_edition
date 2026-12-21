/* Small helpers 0x1AF0C..0x1B923: BCD counters, byte sums, copy/fill, EEPROM record helpers and
 * value corrections. */
#include <stdint.h>
#include <time.h>
#include "me3k/eeprom.h"
#include "me3k/events.h"
#include "me3k/settings.h"
#include "me3k/util.h"
#include "me3k/energy.h"
#include "me3k/clock.h"

/* 0x1AF0C - add 1 to a little-endian BCD counter of n bytes */
uint8_t Bcd_IncN(uint8_t *p, uint8_t n)
{
	uint8_t c = 1;
	uint8_t v;
	while (n--)
	{
		v = *p + c;
		if ((v & 0x0F) >= 10)
			v += 6;
		if ((v & 0xF0) >= 0xA0)
		{
			v += 0x60;
			c = 1;
		}
		else
			c = 0;
		*p++ = v;
		if (!c)
			break;
	}
	return c;
}

/* 0x1AF52 - BCD byte to binary (a second copy of BcdToBin) */
uint8_t BcdToBin2(uint8_t b)
{
	return (b & 0xF) + (b >> 4) * 10;
}

/* 0x1AF68 - save 7 bytes to EEPROM 0x57 */
void LastDateStamp_Save(void)
{
	Eeprom_Write(g_lastDateStamp, EE_DATE_STAMP, 7);
	Eeprom_Write(g_lastDateStamp, EE_DATE_STAMP + EE_MIRROR, 7);
}

/* 0x1AF88 - compare n bytes from the end; no return statement after the loop (r0 is then 0) */
int MemCmp(const uint8_t *a, const uint8_t *b, uint16_t n)
{
	a += n;
	b += n;
	while (n--)
	{
		a--;
		b--;
		if (*a != *b)
		{
			if (*a > *b)
				return 1;
			else
				return -1;
		}
	}
	return 0;   /* armcc -O0 ends here with the loop counter (0) in r0; spelled out for other compilers */
}

/* 0x1AFD6 - copy n halfwords */
void MemCopyHalf(void *dst, const void *src, uint16_t n)
{
	uint16_t *d = dst;
	const uint16_t *s = src;

	while (n--)
	{
		*d = *s;
		d++;
		s++;
	}
}

/* 0x1AFEE - zero n bytes */
void MemZero(uint8_t *p, uint16_t n)
{
	uint16_t i;
	for (i = 0; i < n; i++)
		p[i] = 0;
}

/* 0x1B7EE - two's complement of the byte sum */
uint8_t ByteSum_Neg(const uint8_t *p, uint16_t n)
{
	uint16_t s = 0;
	uint16_t i;
	for (i = 0; i < n; i++)
		s += p[i];
	s = ~s;
	s = s + 1;
	return (uint8_t)s;
}

/* 0x1B814 - byte sum plus 1 */
uint8_t ByteSum_Plus1(const uint8_t *p, uint16_t n)
{
	uint8_t s = 1;
	while (n--)
		s += *p++;
	return s;
}

uint16_t ClrProdLog_Addr(uint16_t v)
{
	if (g_clrProdLog.head < EELOG_SLOTS)
	{
		v = v + g_clrProdLog.head * 6;
		if (v >= EE_CLRPROD_LOG_END)
			v -= 60;
	}
	return v;
}

uint16_t ClrEventsLog_Addr(uint16_t v)
{
	if (g_clrEventsLog.head < EELOG_SLOTS)
	{
		v = v + g_clrEventsLog.head * 6;
		if (v >= EE_CLREVENTS_LOG_END)
			v -= 60;
	}
	return v;
}

uint16_t EventRec_Addr(uint16_t v)
{
	if (g_eventRingHead < EVENTREC_COUNT)
	{
		v = v + g_eventRingHead * EVENTREC_EE_SIZE;
		if (v >= EE_EVENT_RING_END)
			v -= EVENTREC_COUNT * EVENTREC_EE_SIZE;
	}
	return v;
}

int EventRec_Offset(uint8_t x)
{
	int r;
	if (x < EVENTREC_COUNT)
	{
		x += g_eventRingHead;
		if (x >= EVENTREC_COUNT)
			x -= EVENTREC_COUNT;
	}
	r = x << 3;
	return r;
}

uint16_t YearRec_Addr(uint16_t v)
{
	if (g_yearRecIdx < 20)
	{
		v = v + g_yearRecIdx * 4;
		if (v > 0x18E)
			v -= 80;
	}
	return v;
}

uint16_t EventLogRec_Addr(uint16_t v)
{
	if (g_eventLogState.count < 10)
	{
		v = v + g_eventLogState.count * 12;
		if (v >= EE_EVENT_LOG_END)
			v -= 120;
	}
	return v;
}

/* 0x1B6B8 - BCD date/time {sec, min, hour, wday, mday, mon, year} -> struct tm */

struct tm BcdTime_ToTm(BcdTime_t t)
{
	struct tm r;
	uint8_t d[12];
	d[0] = t.year >> 4;
	d[1] = t.year & 0xF;
	r.tm_year = 2000 + d[0] * 10 + d[1] - 1900;
	d[2] = t.month >> 4;
	d[3] = t.month & 0xF;
	r.tm_mon = d[3] + d[2] * 10 - 1;
	d[4] = t.day >> 4;
	d[5] = t.day & 0xF;
	r.tm_mday = d[5] + d[4] * 10;
	d[6] = t.hour >> 4;
	d[7] = t.hour & 0xF;
	r.tm_hour = d[7] + d[6] * 10;
	d[8] = t.min >> 4;
	d[9] = t.min & 0xF;
	r.tm_min = d[9] + d[8] * 10;
	d[10] = t.sec >> 4;
	d[11] = t.sec & 0xF;
	r.tm_sec = d[11] + d[10] * 10;
	return r;
}

/* 0x1B7C8 - BCD date/time -> time_t */
time_t BcdTime_ToTimeT(BcdTime_t t)
{
	time_t s;
	struct tm a;
	a = BcdTime_ToTm(t);
	s = mktime(&a);
	return s;
}
