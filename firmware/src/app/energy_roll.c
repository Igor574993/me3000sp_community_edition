/* 0x52EC4 - energy statistics rollover. last = BCD date of the previous update
 * (year << 24 | month << 16 | x << 8 | day). When the date changed, the running counters
 * maybe_g_energyPending[0..7] are added to the total block and, as far as still in the same period, to
 * the year / month / week blocks of g_energyStats (10 words each: 8 counters, date stamp,
 * checksum); a block whose period ended is cleared instead. Every block is saved to the EEPROM
 * (0x2228.., mirror 0x6228..). Then the running counters are cleared. */
#include <stdint.h>

#define u8  uint8_t
#define u16 uint16_t
#define u32 uint32_t

typedef struct { u16 y, m, d, dow; } Date_t;
extern u8 g_clockBcd[7];              /* 0x2007C0A6 clock, BCD: [3] hour? [4] day [5] month [6] year */
extern u32 g_energyStats[50];
extern u32 maybe_g_energyPending[8];   /* 0x100052CC */
extern u32 SumWords(const u32 *p, int8_t n);
extern int Eeprom_Write(const void *src, u16 addr, u16 len);
extern void MemFill(void *p, u8 v, u16 n);
extern u8 Bcd_DayOfWeek(u8 y, u8 m, u8 d);
extern int Days_Between(Date_t a, Date_t b);

#define STAMP (g_clockBcd[6] << 24 | g_clockBcd[5] << 16 | g_clockBcd[3] << 8 | g_clockBcd[4])
#define BIN(x) (((x) & 0x0F) + ((x) >> 4) * 10)
#define ADD8(k) \
	g_energyStats[k + 0] += maybe_g_energyPending[0]; \
	g_energyStats[k + 1] += maybe_g_energyPending[1]; \
	g_energyStats[k + 2] += maybe_g_energyPending[2]; \
	g_energyStats[k + 3] += maybe_g_energyPending[3]; \
	g_energyStats[k + 4] += maybe_g_energyPending[4]; \
	g_energyStats[k + 5] += maybe_g_energyPending[5]; \
	g_energyStats[k + 6] += maybe_g_energyPending[6]; \
	g_energyStats[k + 7] += maybe_g_energyPending[7]
#define SAVE(k, ee) \
	g_energyStats[k + 8] = STAMP; \
	g_energyStats[k + 9] = SumWords(&g_energyStats[k], 9); \
	Eeprom_Write(&g_energyStats[k], ee, 40); \
	Eeprom_Write(&g_energyStats[k], ee + 0x4000, 40)
#define CLEAR(k) MemFill(&g_energyStats[k], 0, 32)

/* NO BIN MATCH, SAME EFFECT (EnergyStats_RollOver): 88 bytes larger: in the s[k] += t[i] runs the original keeps the sum in r1 and reloads the base into r0 (add r1,r0; ldr r0,=E; str r1; the next load reuses r0), 5.06u7 uses add r0,r1 and a mov r0,r1 per statement */
void EnergyStats_RollOver(u32 last)
{
	u8 t[7];                 /* previous date, laid out like the clock: [3] x, [4] day, [5] month, [6] year */
	Date_t prev, now;
	int days;

	t[6] = last >> 24;
	t[5] = last >> 16;
	t[3] = last >> 8;
	t[4] = last;
	if (t[6] != g_clockBcd[6] || t[5] != g_clockBcd[5] || t[4] != g_clockBcd[4]) {
		if (t[6] != g_clockBcd[6]) {
			ADD8(40);
			SAVE(40, 0x22A0);
			CLEAR(30);
			SAVE(30, 0x2278);
			CLEAR(20);
			SAVE(20, 0x2250);
		} else if (t[5] != g_clockBcd[5]) {
			ADD8(40);
			SAVE(40, 0x22A0);
			ADD8(30);
			SAVE(30, 0x2278);
			CLEAR(20);
			SAVE(20, 0x2250);
		} else if (t[4] != g_clockBcd[4]) {
			ADD8(40);
			SAVE(40, 0x22A0);
			ADD8(30);
			SAVE(30, 0x2278);
			ADD8(20);
			SAVE(20, 0x2250);
		}
		now.y = BIN(g_clockBcd[6]);
		now.m = BIN(g_clockBcd[5]);
		now.d = BIN(g_clockBcd[4]);
		now.dow = Bcd_DayOfWeek(g_clockBcd[6], g_clockBcd[5], g_clockBcd[4]);
		prev.y = BIN(t[6]);
		prev.m = BIN(t[5]);
		prev.d = BIN(t[4]);
		prev.dow = Bcd_DayOfWeek(t[6], t[5], t[4]);
		days = Days_Between(prev, now);
		if ((days > 0 && prev.dow > now.dow) || days > 6) {
			CLEAR(10);
			SAVE(10, 0x2228);
		} else {
			ADD8(10);
			SAVE(10, 0x2228);
		}
		MemFill(maybe_g_energyPending, 0, 32);
	}
}
