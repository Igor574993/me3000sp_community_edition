/* 0x27DB8 - time / power digit editor (4 rows of hh:mm digits, power digits at 8..11 and
 * 20..23): Up (g_key 4) / Down (8) on digit g_menuSel with the BCD-time limits (hour tens 0..2,
 * units 0..3 after a 2, minute tens 0..5); a power digit after a leading 3 is forced to 0 */
#include <stdint.h>
#include "menu.h"
#include "me3k_enums.h"

#define u8  uint8_t

extern int8_t g_touEditDigits[24];   /* 0x10005F44 */
extern void TouEdit_DrawRows(void);

#define D g_touEditDigits
#define S g_menuSel

#define DIGIT_UPDOWN(hi) \
	switch (g_key) { \
	case KEY_UP: \
		D[S]++; \
		if (D[S] > (hi)) \
			D[S] = 0; \
		break; \
	case KEY_DOWN: \
		D[S]--; \
		if (D[S] < 0) \
			D[S] = (hi); \
		break; \
	default: \
		break; \
	}
#define DIGIT_ZERO() \
	switch (g_key) { \
	case KEY_UP: \
		D[S] = 0; \
		break; \
	case KEY_DOWN: \
		D[S] = 0; \
		break; \
	default: \
		D[S] = 0; \
		break; \
	}

/* NOT 1:1 (maybe_TimeDigitEdit_Key): 36 bytes: in 7 constant stores D[S] = c the value and base registers are swapped (movs r0,#c; ldr r1,=D ... strb r0,[r1,r2] instead of movs r1 / ldr r0 / strb r1,[r0,r2]); same value to the same element, each following path reloads its registers */
void maybe_TimeDigitEdit_Key(void)
{
	if (S == 0 || S == 4 || S == 12 || S == 16) {
		switch (g_key) {
		case KEY_UP:
			D[S]++;
			if (D[S] > 2)
				D[S] = 0;
			break;
		case KEY_DOWN:
			if (D[S] < 1)
				D[S] = 2;
			else
				D[S]--;
			break;
		default:
			break;
		}
	} else if (S == 1 || S == 5 || S == 13 || S == 17) {
		switch (g_key) {
		case KEY_UP:
			if ((u8)D[S - 1] == 0 || (u8)D[S - 1] == 1) {
				D[S]++;
				if (D[S] > 9)
					D[S] = 0;
			} else {
				D[S]++;
				if (D[S] > 3)
					D[S] = 0;
			}
			break;
		case KEY_DOWN:
			if ((u8)D[S - 1] == 0 || (u8)D[S - 1] == 1) {
				D[S]--;
				if (D[S] < 0)
					D[S] = 9;
			} else {
				D[S]--;
				if (D[S] < 0)
					D[S] = 3;
			}
			break;
		default:
			break;
		}
	} else if (S == 2 || S == 6 || S == 14 || S == 18) {
		switch (g_key) {
		case KEY_UP:
			D[S]++;
			if (D[S] > 5)
				D[S] = 0;
			break;
		case KEY_DOWN:
			if (D[S] < 1)
				D[S] = 5;
			else
				D[S]--;
			break;
		default:
			break;
		}
	} else if (S == 3 || S == 7 || S == 15 || S == 19) {
		DIGIT_UPDOWN(9)
	} else if (S == 8 || S == 20) {
		DIGIT_UPDOWN(3)
	} else if (S == 9 || S == 21) {
		if (D[S - 1] >= 3) {
			DIGIT_ZERO()
		} else {
			DIGIT_UPDOWN(9)
		}
	} else if (S == 10 || S == 22) {
		if (D[S - 2] >= 3) {
			DIGIT_ZERO()
		} else {
			DIGIT_UPDOWN(9)
		}
	} else if (S == 11 || S == 23) {
		if (D[S - 3] >= 3) {
			DIGIT_ZERO()
		} else {
			DIGIT_UPDOWN(9)
		}
	}
	TouEdit_DrawRows();
}

