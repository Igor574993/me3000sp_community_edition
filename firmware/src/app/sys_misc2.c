/* SD log flush, factory block, FatFs time stamp and TIMER1 setup. */
#include <stdint.h>
#include <time.h>
#include "lpc17xx_timer.h"

#define u8  uint8_t
#define u16 uint16_t
#define u32 uint32_t

void __svc(0) OS_Svc(int op);
#define OS_ENTER_CRITICAL() OS_Svc(2)
#define OS_EXIT_CRITICAL()  OS_Svc(3)

extern struct { struct { u8 f0 : 6; u8 sdOk : 1; u8 f7 : 1; } b0; struct { u8 pending : 1; u8 failed : 1; u8 f2 : 6; } b1; } g_sysFlags;
extern u8 maybe_EventCsv_Snapshot(void);
extern void CsvLine_Clear(void);   /* 0x4927C */

/* 0x496AC - a log record is pending (g_sysFlags.b1 bit 0): write it (maybe_EventCsv_Snapshot); on failure
 * mark the SD card failed (bit 1), else clear both flags and CsvLine_Clear */
void LogPending_Flush(void)
{
	if (g_sysFlags.b1.pending) {
		if (maybe_EventCsv_Snapshot()) {
			OS_ENTER_CRITICAL();
			g_sysFlags.b1.failed = 1;
			OS_EXIT_CRITICAL();
		} else {
			OS_ENTER_CRITICAL();
			g_sysFlags.b1.pending = 0;
			g_sysFlags.b1.failed = 0;
			OS_EXIT_CRITICAL();
			CsvLine_Clear();
		}
	}
}

extern u8 g_fc38Len;   /* 0x2007C0A4 */
extern u8 g_fc38Data[100];   /* 0x10000E48 */
extern void MemFill(void *p, u8 v, u16 n);
extern void Eeprom_Write(const void *src, u16 addr, u16 len);

/* 0x427F8 - default for the FC 0x38 block: length 2, data 0C 38, rest 0; saved at 0xB00 */
void Fc38Block_Default(void)
{
	g_fc38Len = 2;
	g_fc38Data[0] = 0x0C;
	g_fc38Data[1] = 0x38;
	MemFill(&g_fc38Data[2], 0, 98);
	Eeprom_Write(&g_fc38Len, 0xB00, 1);
	Eeprom_Write(&g_fc38Len, 0x4B00, 1);
	Eeprom_Write(g_fc38Data, 0xB01, 100);
	Eeprom_Write(g_fc38Data, 0x4B01, 100);
}

extern u8 g_clockBcd[7];   /* 0x2007C0A6 */
extern u8 BcdToBin2(u8 bcd);

/* 0x568F4 - FatFs time stamp from the BCD clock (seconds not halved, as found) */
u32 get_fattime(void)
{
	u32 t = 0;
	t = ((u32)(BcdToBin2(g_clockBcd[6]) + 20) << 25)
	    | (BcdToBin2(g_clockBcd[5]) << 21)
	    | (BcdToBin2(g_clockBcd[4]) << 16)
	    | (BcdToBin2(g_clockBcd[2]) << 11)
	    | (BcdToBin2(g_clockBcd[1]) << 5)
	    | BcdToBin2(g_clockBcd[0]);
	return t;
}

extern uint8_t NVIC_SetPriorityEnable(int32_t irq, uint32_t prio);

/* 0x57F68 - TIMER1: 1 MHz tick (prescale 24), match 0 every 10000 ticks, interrupt + reset */
void Timer1_Setup(void)
{
	TIM_TIMERCFG_Type t;
	TIM_MATCHCFG_Type m;
	t.PrescaleOption = TIM_PRESCALE_TICKVAL;
	t.PrescaleValue = 24;
	TIM_Init(LPC_TIM1, TIM_TIMER_MODE, &t);
	m.MatchChannel = 0;
	m.IntOnMatch = TRUE;
	m.ResetOnMatch = TRUE;
	m.ExtMatchOutputType = TIM_EXTMATCH_NOTHING;
	m.MatchValue = 10000;
	TIM_ConfigMatch(LPC_TIM1, &m);
	NVIC_SetPriorityEnable(TIMER1_IRQn, 17);
	TIM_Cmd(LPC_TIM1, ENABLE);
}

/* 0x57FBC - TIMER3: prescale 24000 (1 kHz), match 0 every 250 ticks, interrupt + reset */
void Timer3_Setup(void)
{
	TIM_TIMERCFG_Type t;
	TIM_MATCHCFG_Type m;
	t.PrescaleOption = TIM_PRESCALE_TICKVAL;
	t.PrescaleValue = 24000;
	TIM_Init(LPC_TIM3, TIM_TIMER_MODE, &t);
	m.MatchChannel = 0;
	m.IntOnMatch = TRUE;
	m.StopOnMatch = FALSE;
	m.ResetOnMatch = TRUE;
	m.ExtMatchOutputType = TIM_EXTMATCH_NOTHING;
	m.MatchValue = 250;
	TIM_ConfigMatch(LPC_TIM3, &m);
	NVIC_SetPriorityEnable(TIMER3_IRQn, 10);
	TIM_Cmd(LPC_TIM3, ENABLE);
}

typedef struct { u16 x0, x1, x2; } Hms_t;

/* 0x57B9C - a < b for two (hi, mid, lo) u16 triples */
u8 Hms_Less(Hms_t a, Hms_t b)
{
	if (a.x0 < b.x0 || (a.x0 == b.x0 && a.x1 < b.x1) || (a.x0 == b.x0 && a.x1 == b.x1 && a.x2 < b.x2))
		return 1;
	return 0;
}

extern void I2cRtc_Restart(void), I2cRtc_Stop(void), I2cRtc_Start(void), I2cRtc_Nack(void), I2cRtc_Ack(void);
extern u8 I2cRtc_WriteByte(u8 b);
extern u8 I2cRtc_ReadByte(void);

/* 0x42E1C - read n bytes from the RTC chip (I2C 0xD0) from register reg on; 0 ok */
u8 Rtc_ReadRegs(u8 *dst, u8 reg, u8 n)
{
	I2cRtc_Restart();
	if (I2cRtc_WriteByte(0xD0) == 0 && I2cRtc_WriteByte(reg) == 0) {
		I2cRtc_Start();
		if (I2cRtc_WriteByte(0xD1) == 0) {
			do {
				*dst++ = I2cRtc_ReadByte();
				if (n == 1)
					I2cRtc_Nack();
				else
					I2cRtc_Ack();
			} while (--n);
			I2cRtc_Stop();
			return 0;
		}
	}
	I2cRtc_Stop();
	return 1;
}

/* 0x57F08 - TIMER0: prescale 24000 (1 kHz), match 0 every 20 ticks, interrupt + reset */
void Timer0_Setup(void)
{
	TIM_TIMERCFG_Type t;
	TIM_MATCHCFG_Type m;
	t.PrescaleOption = TIM_PRESCALE_TICKVAL;
	t.PrescaleValue = 24000;
	TIM_Init(LPC_TIM0, TIM_TIMER_MODE, &t);
	m.MatchChannel = 0;
	m.IntOnMatch = TRUE;
	m.StopOnMatch = FALSE;
	m.ResetOnMatch = TRUE;
	m.ExtMatchOutputType = TIM_EXTMATCH_NOTHING;
	m.MatchValue = 20;
	TIM_ConfigMatch(LPC_TIM0, &m);
	NVIC_SetPriorityEnable(TIMER0_IRQn, 9);
	TIM_Cmd(LPC_TIM0, ENABLE);
}

extern u8 BcdToBin(u8 b);
extern u8 Eeprom_Read(void *dst, u16 addr, u16 len);
extern u16 likely_g_energyDaily[31];
extern u16 maybe_g_forceChargeState[3];   /* 0x2007C16C */
extern void Ee13A0_Clear(void);   /* 0x24FAC */

/* 0x401D0 - load the daily values of this month up to today (EEPROM 0xD0 + 2 * day) */
void likely_Energy_LoadDaily(void)
{
	u8 b[2];
	u32 i;
	u8 day;
	day = BcdToBin(g_clockBcd[4]);
	if (day <= 31) {
		for (i = 0; i < day; i++) {
			if (Eeprom_Read(b, 0xD0 + i * 2, 2) && Eeprom_Read(b, 0xD0 + i * 2 + 0x4000, 2))
				break;
			likely_g_energyDaily[i] = (b[1] << 8) | b[0];
		}
	}
}

/* 0x3D370 - EEPROM 0x13A0 (mirror 0x53A0): three u16 limits 2880 / 30 / 43200 */
void Ee_Load13A0(void)
{
	Eeprom_Read(maybe_g_forceChargeState, 0x13A0, 6);
	if (maybe_g_forceChargeState[0] > 2880 || maybe_g_forceChargeState[1] > 30 || maybe_g_forceChargeState[2] > 43200) {
		Eeprom_Read(maybe_g_forceChargeState, 0x53A0, 6);
		if (maybe_g_forceChargeState[0] > 2880 || maybe_g_forceChargeState[1] > 30 || maybe_g_forceChargeState[2] > 43200)
			Ee13A0_Clear();
	}
}

typedef struct { u8 b[0x230]; } FATFS_t;
typedef struct { u32 w[13]; } DIR_t;
extern int f_mount(FATFS_t *fs, const char *path, u8 opt);
extern int f_opendir(DIR_t *dp, const char *path);
extern FATFS_t g_sdFatFs;   /* 0x2007E940 */
extern DIR_t g_sdDir;   /* 0x2007EB74 */
extern char g_sdRootPath[];   /* 0x2007C2F9 */

/* 0x491C0 - mount the SD card and open the log folder (two tries); g_sysFlags.b0 bit 6 = ok */
int Sd_Mount(void)
{
	int res;
	res = f_mount(&g_sdFatFs, "0:/", 0);
	if (res)
		return res;
	res = f_opendir(&g_sdDir, g_sdRootPath);
	if (res) {
		res = f_opendir(&g_sdDir, g_sdRootPath);
		if (res) {
			g_sysFlags.b0.sdOk = 0;
			return res;
		}
		g_sysFlags.b0.sdOk = 1;
	}
	g_sysFlags.b0.sdOk = 1;
	return res;
}

extern const u8 k_daysInMonth[2][13];      /* 0x59EB4 days per month [leap][month] */

/* 0x57AE4 - days from date a to date b ((year, month, day) triples); 0 when b < a */
u16 Days_Between(Hms_t a, Hms_t b)
{
	u16 n = 0;
	if (Hms_Less(b, a))
		return 0;
	do {
		u8 leap = a.x0 % 4 == 0 ? 1 : 0;
		do {
			if (a.x0 == b.x0 && a.x1 == b.x1) {
				n = n + (b.x2 - a.x2);
				return n;
			}
			n = n + (k_daysInMonth[leap][a.x1] + 1 - a.x2);
			a.x2 = 1;
			if (a.x1 == 12) {
				a.x1 = 1;
				break;
			}
			a.x1++;
		} while (1);
		a.x0++;
	} while (1);
}

typedef struct { u8 b[7]; } Clock7_t;

/* 0x4B778 - the BCD clock as a time_t (mktime) */
time_t Clock_ToTimeT(void)
{
	struct tm t;
	u8 d[12];
	Clock7_t c;
	time_t r;
	c = *(Clock7_t *)g_clockBcd;
	d[0] = c.b[6] >> 4;
	d[1] = c.b[6] & 0xF;
	t.tm_year = 2000 + d[0] * 10 + d[1] - 1900;
	d[2] = c.b[5] >> 4;
	d[3] = c.b[5] & 0xF;
	t.tm_mon = d[3] + d[2] * 10 - 1;
	d[4] = c.b[4] >> 4;
	d[5] = c.b[4] & 0xF;
	t.tm_mday = d[5] + d[4] * 10;
	d[6] = c.b[2] >> 4;
	d[7] = c.b[2] & 0xF;
	t.tm_hour = d[7] + d[6] * 10;
	d[8] = c.b[1] >> 4;
	d[9] = c.b[1] & 0xF;
	t.tm_min = d[9] + d[8] * 10;
	d[10] = c.b[0] >> 4;
	d[11] = c.b[0] & 0xF;
	t.tm_sec = d[11] + d[10] * 10;
	r = mktime(&t);
	return r;
}
