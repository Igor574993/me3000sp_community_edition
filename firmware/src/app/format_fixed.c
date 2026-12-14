/* 0x37564 - format v with dec decimals ("%d" then the point inserted, leading zeros added);
 * "---" when it does not fit in size; returns the length */
#include <stdint.h>
#include <stdio.h>
#include "me3k/util.h"

uint8_t FormatFixed(char *buf, int size, int v, int dec)
{
	uint8_t i;
	uint8_t n;
	int neg;
	int a;
	a = v;
	if (a < 0) {
		a = -a;
		neg = 1;
	} else {
		neg = 0;
	}
	n = snprintf(buf, size, "%d", a);
	if (!neg) {
		if (n < size) {
			if (dec > 0) {
				if (dec < n) {
					for (i = 0; i < dec; i++)
						buf[n - i] = buf[n - i - 1];
					buf[n - dec] = '.';
					n++;
				} else {
					for (i = 0; i < n; i++)
						buf[dec + 1 - i] = buf[n - i - 1];
					for (i = 0; dec + 2 - n > i; i++)
						buf[i] = '0';
					buf[1] = '.';
					n = dec + 2;
				}
			}
		} else {
			buf[0] = '-';
			buf[1] = '-';
			buf[2] = '-';
			n = 3;
		}
	} else {
		if (size - 1 > n) {
			for (i = 0; i < n; i++)
				buf[n - i] = buf[n - i - 1];
			buf[0] = '-';
			n++;
			if (dec > 0) {
				if (n - 1 > dec) {
					for (i = 0; i < dec; i++)
						buf[n - i] = buf[n - 1 - i];
					buf[n - dec] = '.';
					n++;
				} else {
					for (i = 0; n - 1 > i; i++)
						buf[dec + 2 - i] = buf[dec - i];
					for (i = 0; dec + 3 - n > i; i++)
						buf[i + 1] = '0';
					buf[2] = '.';
					n = dec + 3;
				}
			}
		} else {
			buf[0] = '-';
			buf[1] = '-';
			buf[2] = '-';
			n = 3;
		}
	}
	return n;
}
