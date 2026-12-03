/* Small helpers 0x1AF0C..0x1B923: BCD counters, byte sums, copy/fill, EEPROM record helpers and
 * value corrections. */
#include <stdint.h>
#include <time.h>
#include "me3k/eeprom.h"
#include "me3k/events.h"
#include "me3k/settings.h"
#include "me3k/util.h"

#define u8  uint8_t
#define u16 uint16_t


/* 0x1AF0C - add 1 to a little-endian BCD counter of n bytes */
u8 Bcd_IncN(u8 *p, u8 n)
{
	u8 c = 1;
	u8 v;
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
u8 BcdToBin2(u8 b)
{
	return (b & 0xF) + (b >> 4) * 10;
}

extern u8 likely_g_lastDateStamp[7];   /* 0x2007C0B4 */

/* 0x1AF68 - save 7 bytes to EEPROM 0x57 */
void Ee57_Save(void)
{
	Eeprom_Write(likely_g_lastDateStamp, 0x57, 7);
	Eeprom_Write(likely_g_lastDateStamp, 0x57 + 0x4000, 7);
}

/* 0x1AF88 - compare n bytes from the end; no return statement after the loop (r0 is then 0) */
int MemCmp(const u8 *a, const u8 *b, u16 n)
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
#ifndef __CC_ARM
	return 0;   /* armcc -O0 ends here with the loop counter (0) in r0; spelled out for other compilers */
#endif
}

/* 0x1AFD6 - copy n halfwords */
void MemCopyHalf(void *dst, const void *src, u16 n)
{
	u16 *d = dst;
	const u16 *s = src;

	while (n--)
	{
		*d = *s;
		d++;
		s++;
	}
}

/* 0x1AFEE - zero n bytes */
void MemZero(u8 *p, u16 n)
{
	u16 i;
	for (i = 0; i < n; i++)
		p[i] = 0;
}

/* 0x1B7EE - two's complement of the byte sum */
u8 ByteSum_Neg(const u8 *p, u16 n)
{
	u16 s = 0;
	u16 i;
	for (i = 0; i < n; i++)
		s += p[i];
	s = ~s;
	s = s + 1;
	return (u8)s;
}

/* 0x1B814 - byte sum plus 1 */
u8 ByteSum_Plus1(const u8 *p, u16 n)
{
	u8 s = 1;
	while (n--)
		s += *p++;
	return s;
}

typedef struct { u8 sum; u8 val; } Rec2_t;
extern Rec2_t g_eeRec107D, g_eeRec10BE, g_eventLogState;   /* 0x10001695 0x100016A0 0x10001684 */
extern u8 g_eventRingHead, g_yearRecIdx;   /* 0x2007C35C 0x2007C110 */

u16 EeRec1082_Addr(u16 v)
{
	if (g_eeRec107D.val < 10)
	{
		v = v + g_eeRec107D.val * 6;
		if (v >= 0x10BEu)
			v -= 60;
	}
	return v;
}

u16 EeRec10C3_Addr(u16 v)
{
	if (g_eeRec10BE.val < 10)
	{
		v = v + g_eeRec10BE.val * 6;
		if (v >= 0x10FFu)
			v -= 60;
	}
	return v;
}

u16 EventRec_Addr(u16 v)
{
	if (g_eventRingHead < 100)
	{
		v = v + g_eventRingHead * 10;
		if (v >= 0xA39)
			v -= 1000;
	}
	return v;
}

int EventRec_Offset(u8 x)
{
	int r;
	if (x < 100)
	{
		x += g_eventRingHead;
		if (x >= 100)
			x -= 100;
	}
	r = x << 3;
	return r;
}

u16 YearRec_Addr(u16 v)
{
	if (g_yearRecIdx < 20)
	{
		v = v + g_yearRecIdx * 4;
		if (v > 0x18E)
			v -= 80;
	}
	return v;
}

u16 EventLogRec_Addr(u16 v)
{
	if (g_eventLogState.val < 10)
	{
		v = v + g_eventLogState.val * 12;
		if (v >= 0x107Du)
			v -= 120;
	}
	return v;
}

/* 0x1B6B8 - BCD date/time {sec, min, hour, wday, mday, mon, year} -> struct tm */
typedef struct { u8 sec, min, hour, wday, mday, mon, year, pad; } BcdTime_t;

struct tm BcdTime_ToTm(BcdTime_t t)
{
	struct tm r;
	u8 d[12];
	d[0] = t.year >> 4;
	d[1] = t.year & 0xF;
	r.tm_year = 2000 + d[0] * 10 + d[1] - 1900;
	d[2] = t.mon >> 4;
	d[3] = t.mon & 0xF;
	r.tm_mon = d[3] + d[2] * 10 - 1;
	d[4] = t.mday >> 4;
	d[5] = t.mday & 0xF;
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
