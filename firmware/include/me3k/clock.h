/* include/me3k/clock.h - clock chip, soft clock, dates and run time.
 * The prototypes of the functions defined in the files named below, with the types of their
 * definitions. Each C file includes the headers of the functions it defines, so the compiler
 * checks prototype and definition. A new function gets its prototype here, not an extern
 * declaration in the C files that call it. At the end: the global data of the subsystem with
 * plain C types, by address (most of it has no C definition: the build places it at its
 * address in the original image, config/symbols.txt). */
#ifndef ME3K_CLOCK_H
#define ME3K_CLOCK_H

#include <stdint.h>

/* The clock chip: g_rtcType, the I2C address bytes and the registers that are used */
enum {
	RTCTYPE_DS1307     = 0,      /* DS1307 style, the chip itself not identified; functions Rtc_ReadRegs, Rtc_WriteRegs, Rtc0_* */
	RTCTYPE_PCF8563    = 1,      /* PCF8563 layout; functions Rtc_WriteReg, Pcf8563_ReadTime, Rtc1_* */

	RTC0_I2C_WRITE     = 0xD0,
	RTC0_I2C_READ      = 0xD1,
	RTC0_REG_SEC       = 0,      /* then min, hour, week day, day, month, year */
	RTC0_SEC_STOP      = 0x80,   /* in RTC0_REG_SEC: the oscillator stands */
	RTC0_REG_CONTROL   = 7,
	RTC0_RAM_MARKER    = 0x20,   /* 3 bytes (Rtc0_WriteMarker) */

	RTC1_I2C_WRITE     = 0xA2,
	RTC1_I2C_READ      = 0xA3,
	RTC1_REG_CONTROL1  = 0,
	RTC1_CONTROL1_STOP = 0x20,   /* the clock stands */
	RTC1_REG_CONTROL2  = 1,
	RTC1_REG_SEC       = 2,
	RTC1_REG_MIN       = 3,
	RTC1_REG_HOUR      = 4,
	RTC1_REG_DAY       = 5,
	RTC1_REG_WDAY      = 6,
	RTC1_REG_MONTH     = 7,
	RTC1_REG_YEAR      = 8,
	RTC1_REG_TIMER_CTL = 0x0E,
	RTC1_REG_TIMER     = 0x0F
};

/* ---- src/app/date_dow.c ---- */
/* day of the week 1..7 from a BCD year, a binary month and a BCD day */
uint8_t Bcd_DayOfWeek(uint8_t yBcd, uint8_t mon, uint8_t dBcd);

/* ---- src/app/ee_misc.c ---- */
/* save the run clock, EEPROM 0x65 / 0x4065, big-endian */
void RunClock_Save(void);
/* run clock, EEPROM 0x65 (mirror 0x4065), big-endian */
void RunClock_Load(void);
/* write n bytes to the RTC chip (I2C 0xD0) from register reg on; 0 ok */
uint8_t Rtc_WriteRegs(uint8_t *src, uint8_t reg, uint8_t n);
/* set the RTC time from a BCD time (sec min hour wday day month year) */
uint8_t Rtc_SetTime(uint8_t *t);
/* read the RTC until two reads agree (10 tries); a valid time goes to the BCD clock */
uint8_t Rtc_ReadClock(void);
/* read the RTC registers 0x20..0x22 twice; when they agree read the time until two reads agree (10 tries) ... */
uint8_t Rtc_ReadClockChecked(void);
/* read the RTC (3 tries, 10 ms apart) into the BCD clock; weekday recomputed. */
uint8_t Rtc_LoadClock(void);

/* ---- src/app/ee_u32.c ---- */
void ChargeTime_Load(void);

/* ---- src/app/gen_simple.c ---- */
void Rtc1_Reset(void);
void Rtc1_Init(void);
void Rtc_LoadClockCall(void);

/* ---- src/app/gen_simple3.c ---- */
void Rtc1_ResetRegs(void);
void Rtc1_InitRegs(void);
/* clock chip register 0 (control) = 0x20; returns Rtc_WriteReg's result (a tail call in the original; ... */
uint8_t Rtc_ClearReg20(void);

/* ---- src/app/i2c_soft2.c ---- */
/* ACK: SDA low, one SCL pulse */
void I2cRtc_Ack(void);
/* read a byte, MSB first */
int I2cRtc_ReadByte(void);
/* NACK: SDA high, one SCL pulse */
void I2cRtc_Nack(void);
/* write a byte, MSB first, then clock the ACK bit (not checked: returns 0) */
uint8_t I2cRtc_WriteByte(uint8_t b);
/* START: SDA falls while SCL is high */
void I2cRtc_Start(void);
/* STOP: SDA rises while SCL is high */
void I2cRtc_Stop(void);
/* STOP, delay, START */
void I2cRtc_Restart(void);

/* ---- src/app/lcd.c ---- */
/* clock chip register 0 (control) = 0; returns Rtc_WriteReg's result (a tail call; Rtc_SetTime tests it). */
uint8_t Rtc_ClearReg0(void);

/* ---- src/app/misc_small.c ---- */
/* write the BCD clock g_clockBcd to the RTC (registers 0..6) */
void Rtc_WriteClock(void);
/* every third call: Rtc0_WriteRam89, Rtc0_WriteMarker and write the clock to the RTC */
void Rtc_SyncEvery3(void);
void Rtc_SetFromClock(void);
/* write register reg of the RTC chip (I2C address 0xA2); 0 ok */
uint8_t Rtc_WriteReg(uint8_t val, uint8_t reg);

/* ---- src/app/rtc_clock.c ---- */
/* save the clock to EEPROM (both copies) */
void Clock_SaveEeprom(void);
/* reset the clock to the default */
void Clock_Default(void);
/* set the clock (day of week recomputed) */
void Clock_Set(void);
/* read the clock chip */
void RtcChip_Read(void);
/* read the clock chip at start-up; fall back to the EEPROM copies, then the default */
void Clock_LoadAtStart(void);

/* ---- src/app/runtime_clock.c ---- */
/* called once per second. */
void RunClock_TickSecond(void);

/* ---- src/app/soft_clock.c ---- */
void SoftClock_Tick(void);

/* ---- src/app/checks_defaults.c ---- */
uint8_t Bcd_IsLeapYear(uint8_t x);
/* days in a month (BCD); in this file because it keeps r2/r3 over the call */
uint8_t Bcd_DaysInMonth(uint8_t year, uint8_t mon);

/* ---- src/app/counters.c ---- */
/* 1 when a BCD {sec, min, hour, wday, mday, mon, year} is invalid */
uint8_t BcdTime_Invalid(const void *time);
void RunTime_Clear(void);
/* run time: seconds / minutes / counter */
void RunTime_Tick(void);
/* save the run time counter (EEPROM 0x6D) */
void RunTime_Save(void);
void ChargeTime_Tick(void);
void ChargeTime_Save(void);

/* ---- src/app/counter_resets.c ---- */
void ChargeTime_Clear(void);

/* ---- src/app/events_defaults.c ---- */
/* copy the BCD date/time without the week day: {sec, min, hour, mday, mon, year} */
void BcdTime_CopyNoWday(uint8_t *p);
/* clear bit 7 of RTC register 0 (start the oscillator) */
void Rtc_StartOsc(void);
void Rtc0_WriteMarker(void);
/* set bit 7 of RTC register 0 */
void Rtc_StopOsc(void);
void Rtc0_WriteRam89(void);

/* ---- src/app/sys_helpers.c ---- */
void LastDateStamp_SetNow(void);

/* ---- src/app/sys_misc2.c ---- */
/* read n bytes from the RTC chip (I2C 0xD0) from register reg on; 0 ok */
uint8_t Rtc_ReadRegs(uint8_t *dst, uint8_t reg, uint8_t n);

/* g_runClock: a free-running counter (no 24 h wrap) and the date it belongs to; ILink_Exchange
 * compares month / day with the clock. +0..+3 are saved big-endian to EEPROM 0x65 (RunClock_Save). */
typedef union {
	uint8_t b[5];
	struct {
		uint8_t month;      /* +0 BCD */
		uint8_t day;        /* +1 BCD */
		uint8_t hours;      /* +2 */
		uint8_t minutes;    /* +3 */
		uint8_t seconds;    /* +4 */
	};
} RunClock_t;

/* a BCD date and time as the clock chip delivers it and g_clockBcd holds it (7 bytes) */
typedef union {
	uint8_t b[7];
	struct { uint8_t sec, min, hour, wday, day, month, year; };
} BcdClock_t;
/* the same with a pad byte (8 bytes), as BcdTime_ToTimeT, Pcf8563_ReadTime's callers and
 * Tou_ActivePower's caller pass it */
typedef union {
	uint8_t b[8];
	struct { uint8_t sec, min, hour, wday, day, month, year, pad; };
} BcdTime_t;

/* g_chargeTime / g_runTime: time counters, EEPROM 0x69 / 0x6D: the minutes are record byte 0, the
 * hours bytes 1..3; the seconds are not saved */
typedef struct { uint8_t sec, min; uint16_t r2; uint32_t hours; } RunTime_t;

/* ---- data (RAM / flash addresses and notes from config/symbols.txt) ---- */
/* days per month (BCD); days per month [leap][month] */
extern const uint8_t k_daysInMonth[2][13];   /* 0x59EB4 */
/* days per month (BCD), [1..12] */
extern const uint8_t k_bcdDaysInMonth[];   /* 0x5A0FE */
/* const uint8_t[] day-of-week month offsets; indexed by month 1..12 */
extern const uint8_t g_dowMonthOffset[];   /* 0x5A111 */
extern uint8_t g_rtcReadBuf[14];   /* 0x10000E28 two reads of the clock chip, compared */
/* date / time editor digits; edited date/time digits */
extern uint8_t g_dateEditDigits[12];   /* 0x10005114 */
/* BCD min:sec saved at EEPROM 0x7FFC */
extern uint16_t g_clockMinSecEe;   /* 0x2007C09E */
extern BcdClock_t g_clockBcd;   /* 0x2007C0A6 BCD clock {sec, min, hour, wday, mday, month, year} */
extern BcdClock_t g_clockSaved;   /* 0x2007C0AD copy of the clock taken when the date editor opens */
extern uint8_t g_lastDateStamp[7];   /* 0x2007C0B4 BCD date / time of the last day roll-over, EEPROM 0x57 */
extern RunClock_t g_runClock;   /* 0x2007C0C2 run clock (RunClock_t above) */
extern RunTime_t g_chargeTime;   /* 0x2007C0C8 time in the state Charge, EEPROM 0x69; Modbus 0x244/0x245 (Sofar: "total generation time"); hours < 24: the country can be set */
extern RunTime_t g_runTime;   /* 0x2007C0D0 running time, EEPROM 0x6D */
/* RTC type: 0 internal, 1 external chip; RTC chip type: 0 or 1 */
extern uint8_t g_rtcType;   /* 0x2007C187 */

#endif
