/* include/me3k/energy.h - energy counters and statistics, the energy manager and its work modes.
 * The prototypes of the functions defined in the files named below, with the types of their
 * definitions. Each C file includes the headers of the functions it defines, so the compiler
 * checks prototype and definition. A new function gets its prototype here, not an extern
 * declaration in the C files that call it. At the end: the global data of the subsystem with
 * plain C types, by address (most of it has no C definition: the build places it at its
 * address in the original image, config/symbols.txt). */
#ifndef ME3K_ENERGY_H
#define ME3K_ENERGY_H

#include <stdint.h>
#include "me3k/clock.h"

/* ---- src/app/ee_default.c ---- */
void EnergyCalib_Default(void);
void ForceChargeEn_Default(void);
void PfTime_Default(void);
void CtpvScale_Default(void);
/* slip: wrong save */
void Cmd104Value_Default(void);
/* slip: wrong save */
void QvTime_Default(void);
void PeakShave_Default(void);

/* ---- src/app/ee_load.c ---- */
void CtDirection_Load(void);
void LogicIf_Load(void);
void EpsMode_Load(void);
void ForceChargeEn_Load(void);
void QvTime_Load(void);
void Cmd104Value_Load(void);
void EpsChangeoverTime_Load(void);
void PfTime_Load(void);
void Pcc_LoadAll(void);
/* factory defaults for the PCC limitation scheme, all saved */
void Pcc_SaveAll(void);
/* reset the PCC limitation state in RAM only (no save) */
void Pcc_ResetRam(void);

/* ---- src/app/ee_misc.c ---- */
/* save the 24 hourly values, EEPROM 0xA0 + 2 hour */
void Energy_SaveHourly(void);
/* peak shaving thresholds, EEPROM 0x130D (mirror 0x530D), both <= 2500 */
void PeakShave_Load(void);
/* when ForceCharge_WindowLong allows it, save g_forceChargeStart / 23e at EEPROM 0x2020 / 0x2022; 1 = not saved */
uint8_t ForceChargeTime_Save(void);
/* start a new block 1 (EEPROM 0x2228): zero, date stamp, checksum, save */
void EnergyStats_ResetBlk1(void);
/* the same for block 2 (EEPROM 0x2250), after Energy_ClearMonth */
void EnergyStats_ResetBlk2(void);
/* CT/PV scale, EEPROM 0x130B (mirror 0x530B), 100..500, default 100 */
void CtpvScale_Load(void);
/* load the monthly values of this year up to this month (EEPROM 0x10E + 4 m) */
void Energy_LoadMonthly(void);
/* load the hourly values of today up to this hour (EEPROM 0xA0 + 2 h); g_pvEnergyHoursSum = sum of ... */
void Energy_LoadHourly(void);
/* CT calibration, EEPROM 0x13B1 (mirror 0x53B1), -500..500, default 0 */
void CtCalib_Load(void);
/* load the 20 yearly values (EEPROM 0x13F + 4 y, through YearRec_Addr) */
void Energy_LoadYearly(void);
/* save the anti-reflux (export limit) settings, EEPROM 0x1301..0x1307 (+0x4000) */
void AntiReflux_SaveAll(void);
/* after the year shift: start new blocks 2 (EEPROM 0x2250) and 3 (0x2278) */
void EnergyStats_NewYear(void);
/* load the energy calibration (EEPROM 0x13B3, backup 0x53B3); entries 0 and 7 must be in 50..150 (percent), ... */
void EnergyCalib_Load(void);
/* load the anti-reflux settings (EEPROM 0x1301..0x1307, backup +0x4000); bad values load the defaults ... */
void AntiReflux_Load(void);

/* ---- src/app/ee_save.c ---- */
void CtCalib_Save(void);
void CtDirection_Save(void);
void LogicIf_Save(void);
void EpsChangeoverTime_Save(void);
void EpsMode_Save(void);
void EnergyCalib_Save(void);
void ForceChargeEn_Save(void);
void Pcc_Save49(void);
void Pcc_SaveDeviceType(void);
void Pcc_SaveFlags(void);
void Pcc_Save01(void);
void Pcc_Save02(void);
void Pcc_SaveResetCount(void);
void Pcc_Save0F(void);
void Pcc_SaveState(void);
void Pcc_SaveImportLimit(void);
void Pcc_SaveLimitTime(void);
void Pcc_SaveExportLimit(void);
void Pcc_SaveProtectTime(void);
void PfTime_Save(void);
void CtpvScale_Save(void);
void PassiveCmd104_Save(void);
void QvTime_Save(void);
void PeakShave_Save(void);
void Pcc_SaveTime0(void);
void Pcc_SaveTime1(void);
void Pcc_SaveTime2(void);
void Pcc_SaveTime3(void);
void Pcc_SaveTime4(void);
/* slip: last byte to 0x13E1, not 0x13F1 */
void Pcc_SaveTime5(void);
void Pcc_SaveTime6(void);
void Pcc_SaveTime7(void);
void PccCfg_Save(void);

/* ---- src/app/ee_u32.c ---- */
void EnergyTotalBBase_Load(void);
void EnergyTotalC_Load(void);
void EnergyTotalCBase_Load(void);
void PvEnergyTotal_Load(void);
void PvEnergyTotalBase_Load(void);
void PvEnergyTodaySaved_Load(void);
void EnergyTotalBBase_Save(void);
void EnergyTotalC_Save(void);
void EnergyTotalCBase_Save(void);
void PvEnergyTotal_Save(void);
void PvEnergyTotalBase_Save(void);
void PvEnergyTodaySaved_Save(void);

/* ---- src/app/energy_load.c ---- */
void Energy_Load(void);

/* ---- src/app/energy_log.c ---- */
void EnergyLog_Tick(void);

/* ---- src/app/energy_mode0.c ---- */
uint8_t EnergyMode_0(void);

/* ---- src/app/energy_mode1.c ---- */
void EnergyMode_1(void);
/* Timing mode: charge with the set power inside the charge window, discharge inside the discharge window ... */
void EnergyMode_2(void);

/* ---- src/app/energy_roll.c ---- */
void EnergyStats_RollOver(uint32_t last);

/* ---- src/app/energy_save.c ---- */
void Energy_SaveAll(void);

/* ---- src/app/energy_stamp.c ---- */
void EnergyStats_StampAll(void);

/* ---- src/app/energy_update.c ---- */
void Energy_Update(void);

/* ---- src/app/energy_year.c ---- */
void Energy_SaveYear(uint8_t year, uint8_t *le32);

/* ---- src/app/gen_simple.c ---- */
void EpsMode_Default(void);

/* ---- src/app/lcd.c ---- */
void Pcc_ApplyImportLimit(void);
void Pcc_ApplyLimitTime(void);
void Pcc_ApplyExportLimit(void);
void Pcc_ApplyProtectTime(void);

/* ---- src/app/logic_if.c ---- */
void LogicIf_Update(void);

/* ---- src/app/mb_blocks6000.c ---- */
/* block 0x6000: 24 hourly values (big-endian); g_pvEnergyHoursSum = sum of the hours already passed today */
uint8_t Energy_SetHourly(uint8_t *d);
/* block 0x6003: 32-bit total (big-endian) into g_pvEnergyTotal; g_pvEnergyTotalBase = what is ... */
uint8_t Energy_SetTotal(uint8_t *d);
/* block 0x6001: 31 daily values (EEPROM 0xD0 + 2 day); g_pvEnergyMonthBase = this month up to ... */
uint8_t Energy_SetDaily(uint8_t *d);
/* block 0x6002: 12 monthly values (EEPROM 0x10E + 4 month) */
uint8_t Energy_SetMonthly(uint8_t *d);
/* block 0x6004: one yearly value (d[0] = year 1..20) or all 20 (d[0] = 0xFF) */
uint8_t Energy_SetYearly(uint8_t *d);

/* ---- src/app/menu_apply.c ---- */
/* Set ForceCharge Enable: option 0 = off (0xAA), 1 = on (0x55) */
void ForceCharge_ApplyEnable(void);
/* CTpv Scale Factor */
void Ctpv_ApplyScale(void);
/* Anti Reflux Control on/off */
void AntiReflux_ApplyEnable(void);
/* Reflux Power */
void AntiReflux_ApplyPower(void);
/* Hard Anti Reflux Control on/off */
void AntiReflux_ApplyHardEnable(void);
/* Hard Reflux Power */
void AntiReflux_ApplyHardPower(void);
/* Device type */
void Pcc_ApplyDeviceType(void);
/* Lock flag bit cleared */
void Pcc_ApplyLockFlagClear(void);
/* Reset flag bit */
void Pcc_ApplyResetFlag(void);
/* PCC Limit bit */
void Pcc_ApplyLimitBit(void);
/* Lock enable bit */
void Pcc_ApplyLockEnable(void);
/* Work Mode Set -> Auto Mode */
void WorkMode_ApplyAuto(void);
/* Work Mode Set -> Timing Mode */
void WorkMode_ApplyTiming(void);
/* Work Mode Set -> Time-of-use Mode */
void WorkMode_ApplyTou(void);
/* CT Direction: tell the DSP (internal link command 1), then save */
void CtDir_Apply(void);
/* Set EPS Changeover Time 1..600 */
void EpsChangeover_Apply(void);
/* PF Time Setting: OK moves to the next of 4 digits; on the last one assemble and check <= 1000 */
void PfTime_Apply(void);
/* QV Time Setting: 2 BCD digits, <= 30 */
void QvTime_Apply(void);
/* Peak Shaving Mode: Charge Threshold (line 0), then Discharge Threshold; then switch to mode 4 */
void PeakShave_Apply(void);
/* Set ForceChargeTime: 4 fields edited in turn, then saved */
void ForceChargeTime_Apply(void);

/* ---- src/app/menu_misc.c ---- */
/* work mode 3 selected */
void WorkMode_SelectPassive(void);

/* ---- src/app/misc_small.c ---- */
void EnergyMode_Passive(void);
/* new year: shift the yearly values up by one */
void Energy_ShiftYears(void);

/* ---- src/app/passive_apply.c ---- */
void EnergyMode_PassiveApply(void);
/* in the passive modes 4..7: p = a - b + c clamped to [lo, hi]; at a limit command a fixed charge (mode 5) ... */
int Passive_ClampPower(int a, int b, int c, int lo, int hi);

/* ---- src/app/passive_snap.c ---- */
void PassiveCtrl_Snapshot(void);
/* passive control state: 0 = auto (mode 7), 1 = band sp106..sp10A, 2 = time window: before sp118 band ... */
void PassiveCtrl_Apply(void);

/* ---- src/app/pcc_process.c ---- */
void Pcc_Process(void);

/* ---- src/app/checks_defaults.c ---- */
uint8_t WorkMode_Allowed(uint8_t mode);

/* ---- src/app/counters.c ---- */
void EnergyTotalB_Clear(void);
void EnergyTotalBBase_Clear(void);
void EnergyTotalC_Clear(void);
void EnergyTotalCBase_Clear(void);
/* clear all energy statistics and save them */
void EnergyStats_ClearAll(void);
void Energy_ClearAll(void);

/* ---- src/app/counter_resets.c ---- */
void Energy_ClearMonth(void);
void PvEnergyTotal_Clear(void);
void PvEnergyTotalBase_Clear(void);
void PvEnergyTodaySaved_Clear(void);
void Energy_ClearYear(void);
void EnergyDate_SetToday(void);
void Energy_ClearToday(void);
void Energy_ClearYears(void);

/* ---- src/app/events_defaults.c ---- */
void CtCalib_Default(void);
void CtDirection_Default(void);
/* anti-reflux defaults: meter off, 3000 W, disabled */
void AntiReflux_Default(void);
/* 1 when the force-charge window (start..end, may wrap midnight) is >= 3 hours */
uint8_t ForceCharge_WindowLong(void);
/* force charge request (battery types 1 and 4) */
void ForceCharge_Request(void);

/* ---- src/app/lcd_init.c ---- */
/* logic interface default: on (0x55) for these country codes when the alternate key pins are fitted */
void LogicIf_Default(void);

/* ---- src/app/sys_helpers.c ---- */
void EnergyMode_4(void);
/* save the storage mode when it changed, then run it */
void StorageMode_SaveIfChanged(void);

/* ---- src/app/sys_misc2.c ---- */
/* load the daily values of this month up to today (EEPROM 0xD0 + 2 day) */
void Energy_LoadDaily(void);

/* ---- src/app/task07_energy.c ---- */
/* run the energy management of the selected storage mode; entering mode 0 clears the passive set-points */
void EnergyMode_Run(void);

/* ---- src/app/timing_get.c ---- */
uint16_t TimingCfg_GetValue(uint8_t n);
/* Timing mode editor: build the charge / discharge windows (BCD hh:mm) and powers from the digits; 1 when ...; no caller left: CE_Timing_Ok */
uint8_t Timing_CheckWindows(void);

/* ---- src/app/workmode_set.c ---- */
uint8_t WorkMode_Set(uint8_t mode);

/* g_peakShave: the peak shaving thresholds, EEPROM 0x130D (4 bytes) */
typedef struct {
	uint16_t chargeThresh;
	uint16_t dischargeThresh;
} PeakShave_t;

/* an energy statistics record (g_energyStats): 8 counters, the date stamp, a checksum; 40 bytes,
 * EEPROM 0x2200 + 40n (+0x4000). Counters (as the CSV logs and the Modbus registers 0x218..0x21B
 * use them): [0] battery discharge, [1] battery charge, [2] bought from the grid, [3] sold to the
 * grid, [4] generation, [5] load; [6], [7] are used by neither. */
typedef union {
	uint32_t w[10];
	struct {
		uint32_t v[8];
		uint32_t date;      /* year << 24 | month << 16 | wday << 8 | mday (BCD) */
		uint32_t sum;       /* SumWords of v[] and date */
	};
} EnergyRec_t;

/* g_passive: the passive mode (Modbus remote control) state and set-points */
typedef struct
{
	uint8_t  unk00;          /* +0x00 */
	uint8_t  mode;           /* +0x01  0 standby, 1 discharge, 2 charge, 3 auto, 4 set-points */
	uint16_t powerW;         /* +0x02  charge/discharge power, 0..3000 */
	int16_t  autoOffsetW;    /* +0x04  auto-mode offset, |v| < 10000 */
	uint8_t  remoteAlive;    /* +0x06  set by heartbeat / handled Modbus frames */
	uint8_t  unk07;          /* +0x07 */
	uint16_t cmd104Value;    /* +0x08 */
	int16_t  unk0A;          /* +0x0A */
	int32_t  sp106;          /* +0x0C  +-10000, mode 4 */
	int32_t  sp108;          /* +0x10  +-3000, mode 4, min of pair with sp10A */
	int32_t  sp10A;          /* +0x14  +-3000, mode 4, max of pair */
	int32_t  sp10C;          /* +0x18  +-10000 */
	int32_t  sp10E;          /* +0x1C  +-3000, min of pair with sp110 */
	int32_t  sp110;          /* +0x20  +-3000, max of pair */
	int32_t  sp112;          /* +0x24  +-10000 */
	int32_t  sp114;          /* +0x28  +-3000, min of pair with sp116 */
	int32_t  sp116;          /* +0x2C  +-3000, max of pair */
	int32_t  sp118;          /* +0x30  no range check */
	int32_t  sp11A;          /* +0x34  no range check */
	uint16_t ctrlState;      /* +0x38  PASSIVECTRL_* */
} PassiveCtrl_t;

/* g_pccCfg: the PCC export / import limitation (G100 style), EEPROM 0x13BD.. one byte per field */
typedef struct {
	union {                                         /* +0x00 */
		uint8_t byte;
		struct {
			uint8_t limitOn : 1;                    /* the PCC limitation is on */
			uint8_t lockEn : 1;                     /* lock enable */
			uint8_t f2 : 1;
			uint8_t f3 : 1;
			uint8_t locked : 1;                     /* edits refused */
			uint8_t reset : 1;
			uint8_t f6 : 1;
			uint8_t f7 : 1;
		};
	} flags;                                        /* whole-byte masks: PCCFL_* below */
	uint8_t f01, f02;                               /* +0x01 */
	uint8_t exportLimit;                            /* +0x03 % */
	uint8_t importLimit;                            /* +0x04 % */
	uint8_t limitTime;                              /* +0x05 s */
	uint8_t protectTime;                            /* +0x06 s */
	uint8_t deviceType;                             /* +0x07 */
	uint8_t resetReq;                               /* +0x08 */
	uint8_t lockClearReq;                           /* +0x09 */
	uint8_t state;                                  /* +0x0A 2 = limitation active */
	uint8_t faultBits;                              /* +0x0B 1 communication, 2 internal, else external */
	uint8_t f0c;
	uint8_t changed;                                /* +0x0D */
	uint8_t f0e, f0f;
	BcdClock_t t0, t1, t2, t3;                       /* +0x10 time stamps */
	uint8_t resetCount;                             /* +0x2C resets used (Modbus / menu; 3: locked) */
	BcdClock_t t4, t5, t6, t7;                       /* +0x2D */
	uint8_t f49;                                    /* +0x49 */
	uint8_t r4a[2];
	uint32_t writes;                                /* +0x4C */
	uint8_t valid;                                  /* +0x50 */
} PccCfg_t;

/* g_forceChargeTimeEe: the forced-charge time window as saved */
typedef struct { uint16_t start; uint16_t f2; uint16_t end; } ForceChargeTime_t;
/* g_timingCfg: one field of the timing mode editor (value, kind, screen position) */
typedef struct {
	union { uint16_t val; uint8_t lo; };
	uint8_t kind, row, col, r5;
} TimingCfg_t;
/* g_touSchedule: a time-of-use rule, EEPROM 0x1200 + 36n. Inside the date range and on one of its
 * days, in the daily window: charge with 'power' while the SOC is below targetSoc
 * (Tou_ActivePower). */
typedef struct {
	uint16_t enable;                    /* nonzero: the rule is in use */
	uint16_t startHour, startMin;       /* the daily window */
	uint16_t endHour, endMin;
	uint16_t targetSoc;                 /* % */
	uint16_t power;                     /* W */
	uint16_t startMonth, startDay;      /* the date range; months 0..11 */
	uint16_t endMonth, endDay;
	uint16_t days[7];                   /* Monday .. Sunday, 1 = on (the default) */
} TouRule_t;
/* h[]: the fields in the order of the editor and the Modbus registers */
typedef union {
	uint8_t b[36];
	uint16_t h[18];
	TouRule_t rule;
	uint16_t enable;                    /* = rule.enable */
} TouSchedule_t;

/* six energy values passed to the CSV writers (pv, sell, buy, load, charge, discharge) */
typedef union {
	uint32_t v[6];
	struct { uint32_t pv, sell, buy, load, charge, discharge; };
} EnergyCsv_t;
/* g_passiveSnap: the passive state as last reported */
typedef struct {
	uint8_t mode;                   /* +0x00 */
	uint16_t powerW;                /* +0x02 */
	int16_t autoOffsetW;            /* +0x04 */
	uint16_t ctrlState;             /* +0x06 */
	int32_t sp106;                  /* +0x08 */
	int32_t sp108;                  /* +0x0C */
	int32_t sp10A;                  /* +0x10 */
} PassiveSnap_t;
/* g_pccStatus / g_pccStatusSent: the PCC status bytes and the ones last sent */
typedef struct {
	uint8_t reset, lockClearReq, f01, f02, state, faultBits, f0c;   /* copies of the g_pccCfg fields */
	uint8_t flags, exportLimit, importLimit, limitTime, protectTime;
} PccStatus_t;
int EnergyCsv_AddDay(EnergyCsv_t e);
int EnergyCsv_AddMonth(EnergyCsv_t e);
int EnergyCsv_AddYear(EnergyCsv_t e);

/* Energy Statistic page: two shares (per 10000) of a part in a total, with the rests (Ratio_Calc) */
typedef struct {
	uint32_t tot1;                  /* +0x00 */
	uint32_t rest1;                 /* +0x04 */
	uint16_t inv1;                  /* +0x08 10000 - pct1 */
	uint32_t part1;                 /* +0x0C */
	uint16_t pct1;                  /* +0x10 per 10000 */
	uint32_t tot2;                  /* +0x14 */
	uint32_t rest2;                 /* +0x18 */
	uint16_t inv2;                  /* +0x1C */
	uint32_t part2;                 /* +0x20 */
	uint16_t pct2;                  /* +0x24 */
} Ratio_t;
/* Ratio_Calc's input: the first six counters of an energy record (EnergyRec_t v[0..5]): share 1 =
 * sold (part1) of the generation (tot1), share 2 = bought (part2) of the load (tot2) */
typedef struct { uint32_t v0, v1, part2, part1, tot1, tot2; } RatioArgs_t;
void Ratio_Calc(Ratio_t *r, RatioArgs_t q);

/* ---- data (RAM / flash addresses and notes from config/symbols.txt) ---- */
/* uint8_t[5] EEPROM read / checksum error counts of the energy blocks (Energy_Load) */
extern uint8_t g_energyLoadErr[5];   /* 0x10000017 */
/* an energy block is being saved */
extern uint8_t g_energySaveBusy;   /* 0x1000001C */
/* uint8_t set once g_energyStatsAtStart holds the counters of the last 15-minute log */
extern uint8_t g_energySnapValid;   /* 0x1000001D */
/* work mode (EEPROM 0x3E): 0 Auto, 1 Time-of-use, 2 Timing, 3 Passive, 4 Peak Shaving; must be 3
 * (Passive) for remote commands except 0x104/0x2201 */
extern uint8_t g_storageMode;   /* 0x1000043C */
/* index of the time-of-use record being edited; TOU slot being edited */
extern uint8_t g_touEditIdx;   /* 0x1000043D */
/* Timing mode charge start (BCD hh:mm) */
extern uint16_t g_tmChgStart;   /* 0x10000860 */
extern uint16_t g_tmChgEnd;   /* 0x10000862 */
extern uint16_t g_tmDisStart;   /* 0x10000864 */
extern uint16_t g_tmDisEnd;   /* 0x10000866 */
extern uint16_t g_tmChgPower;   /* 0x10000868 */
extern uint16_t g_tmDisPower;   /* 0x1000086A */
/* data block stored by Sofar FC 0x38, EEPROM 0xB01 */
extern uint8_t g_watchedEventCodes[100];   /* 0x10000E48 */
/* uint16_t[24] */
extern uint16_t g_energyHourly[24];   /* 0x10000EC6 */
/* uint16_t[31]; daily energy of this month */
extern uint16_t g_energyDaily[31];   /* 0x10000EF6 */
/* uint32_t[12]; monthly energy of this year */
extern uint32_t g_energyMonthly[12];   /* 0x10000F34 */
/* uint32_t[20]; yearly energy */
extern uint32_t g_energyYearly[20];   /* 0x10000F64 */
extern uint32_t g_energyStatsAtStart[6];   /* 0x10000FB4 the energy totals at start-up */
/* the bits of g_pccCfg.flags.byte (Sofar's code sets and tests them on the whole byte; bit 3 has no
 * known meaning and stays a number) */
enum {
	PCCFL_LIMIT_ON = 0x01,   /* flags.limitOn */
	PCCFL_LOCK_EN  = 0x02,   /* flags.lockEn */
	PCCFL_LOCKED   = 0x10,   /* flags.locked */
	PCCFL_RESET    = 0x20    /* flags.reset */
};

/* g_pccCfg.state (Sofar's words on the PCC pages), and the mark of a valid record. Constants only
 * (me3k_enums.h says why). */
enum {
	PCCSTATE_NORMAL    = 0,
	PCCSTATE_CRITICAL  = 1,
	PCCSTATE_LOW_POWER = 2,
	PCCSTATE_FAULT     = 3,
	PCCCFG_VALID       = 0xAA
};

/* g_passive.ctrlState: who sets g_passive.mode (PassiveCtrl_Apply) */
enum {
	PASSIVECTRL_AUTO   = 0,   /* after SOFAR_FN_AUTO: always PASSIVE_MODE_BAND_AUTO */
	PASSIVECTRL_BAND   = 1,   /* the power band */
	PASSIVECTRL_WINDOW = 2,   /* the band before and during a time window, then the state before it */
	PASSIVECTRL_FIXED  = 3    /* a standby, charge or discharge command: the mode stays */
};

/* the records of g_energyStats, and the counters in one (EnergyRec_t v[], g_dspEnergyAtHello,
 * g_energyCalib; [6] and [7] are not used) */
enum {
	ENERGYREC_TODAY = 0,
	ENERGYREC_WEEK  = 1,
	ENERGYREC_MONTH = 2,
	ENERGYREC_YEAR  = 3,
	ENERGYREC_TOTAL = 4,

	ENERGYCNT_DISCHARGE  = 0,   /* battery */
	ENERGYCNT_CHARGE     = 1,   /* battery */
	ENERGYCNT_BOUGHT     = 2,
	ENERGYCNT_SOLD       = 3,
	ENERGYCNT_GENERATION = 4,
	ENERGYCNT_LOAD       = 5
};

/* g_timingCfg: the fields of the Timing Mode (times BCD hhmm, powers in W) */
enum {
	TIMINGCFG_CHG_START = 0,
	TIMINGCFG_CHG_END   = 1,
	TIMINGCFG_CHG_POWER = 2,
	TIMINGCFG_DIS_START = 3,
	TIMINGCFG_DIS_END   = 4,
	TIMINGCFG_DIS_POWER = 5
};

/* g_forceChargeTimers, in minutes, and their full values */
enum {
	FORCECHG_IDLE    = 0,       /* time in Standby or Fault */
	FORCECHG_RUN     = 1,       /* what is left of the short run after it */
	FORCECHG_NOTFULL = 2,       /* time with the SOC below 95 % */
	FORCECHG_IDLE_MAX    = 1440,    /* 24 h */
	FORCECHG_RUN_LEN     = 5,
	FORCECHG_NOTFULL_MAX = 43200    /* 30 days */
};

/* g_pccCfg: factory values, in seconds */
enum {
	PCCCFG_DEF_LIMIT_TIME   = 15,
	PCCCFG_DEF_PROTECT_TIME = 60
};
enum { PASSIVE_TIMEOUT_NEVER = 0xFFFF };   /* g_passive.cmd104Value: no time-out of the remote control */

extern PccCfg_t g_pccCfg;   /* 0x100016BC PCC limitation settings (PccCfg_t above) */
/* EEPROM 0x2250 record buffer (40 bytes) */
extern uint8_t g_energyBlk2Buf[40];   /* 0x10004D10 */
extern EnergyCsv_t g_energyDelta;   /* 0x100050A8 the energy since the last log */
extern EnergyRec_t g_energyStats[5];   /* 0x10005204 energy statistics: [0] today, [1] week, [2] month, [3] year, [4] lifetime */
extern uint32_t g_dspEnergyAtHello[8];   /* 0x100052CC the DSPs' eight "today" counters as their hello reply gave them (reloaded from the DSP's EEPROM, docs/dsp.md) */
extern EnergyRec_t g_energyBlkCopy[5];   /* 0x100052F4 a copy of g_energyStats */
extern TouSchedule_t g_touSchedule[4];   /* 0x10005E90 time-of-use records */
extern TouSchedule_t g_touEditRec;   /* 0x10005F20 the time-of-use record being edited */
extern PccStatus_t g_pccStatus;   /* 0x10005F7C the PCC status bytes */
extern PccStatus_t g_pccStatusSent;   /* 0x10005F88 the PCC status bytes last sent */
/* uint16_t PF Time Setting 0..1000 (CEI 0-21 autotest menu), EEPROM 0x3B */
extern uint16_t g_pfTime;   /* 0x2007C064 */
/* uint8_t QV Time Setting 0..30 (entered as 2 BCD digits), EEPROM 0x3D */
extern uint8_t g_qvTime;   /* 0x2007C066 */
/* length of the FC 0x38 data block, EEPROM 0xB00 */
extern uint8_t g_watchedEventCount;   /* 0x2007C0A4 */
/* uint16_t Set EPS Changeover Time 1..600, EEPROM 0x38 */
extern uint16_t g_epsChangeoverTime;   /* 0x2007C0E8 */
/* uint8_t[8] per-field scale factors in % applied to g_energyStats for display / Modbus; EEPROM 0x13B3
 * (8 bytes) */
extern uint8_t g_energyCalib[8];   /* 0x2007C0ED */
enum { ENERGY_CALIB_MIN = 50, ENERGY_CALIB_MAX = 150 };   /* % */
/* uint8_t EPS Mode Control: SETTING_ON / SETTING_OFF, EEPROM 0x35 */
extern uint8_t g_epsMode;   /* 0x2007C0F9 */
/* 4 version characters, EEPROM 0x16 */
extern uint8_t g_versionEe16[4];   /* 0x2007C102 */
/* two version numbers as ASCII digits (device info); versions the two DSPs report at start-up, 4 +
 * 4 characters */
extern uint8_t g_versionDigits[8];   /* 0x2007C108 */
/* yearly record ring index 0..19, EEPROM 0x13E; number of years stored */
extern uint8_t g_yearRecIdx;   /* 0x2007C110 */
/* total PV energy (Modbus block 0x6003), EEPROM 0x18F; = today + g_pvEnergyTotalBase */
extern uint32_t g_pvEnergyTotal;   /* 0x2007C114 */
/* previous total, used for the 50-unit jump check at start-up */
extern uint32_t g_pvEnergyTotalPrev;   /* 0x2007C118 */
/* 32-bit total of the daily counter at status +0x52, EEPROM 0x19B */
extern uint32_t g_energyTotalB;   /* 0x2007C11C */
/* previous g_energyTotalB (start-up jump check) */
extern uint32_t g_energyTotalBPrev;   /* 0x2007C120 */
/* 32-bit total of the daily counter at status +0x54, EEPROM 0x1A3 */
extern uint32_t g_energyTotalC;   /* 0x2007C124 */
/* previous g_energyTotalC (start-up jump check) */
extern uint32_t g_energyTotalCPrev;   /* 0x2007C128 */
/* sum of today's hourly PV values */
extern uint16_t g_pvEnergyHoursSum;   /* 0x2007C12C */
extern uint32_t g_pvEnergyMonthBase;   /* 0x2007C130 PV energy of this month up to yesterday */
extern uint32_t g_pvEnergyYearBase;   /* 0x2007C134 PV energy of this year up to yesterday */
/* total PV energy before today, EEPROM 0x193 */
extern uint32_t g_pvEnergyTotalBase;   /* 0x2007C138 */
/* g_energyTotalB before today, EEPROM 0x19F */
extern uint32_t g_energyTotalBBase;   /* 0x2007C13C */
/* g_energyTotalC before today, EEPROM 0x1A7 */
extern uint32_t g_energyTotalCBase;   /* 0x2007C140 */
/* today's PV energy at the last save, EEPROM 0x197 */
extern uint32_t g_pvEnergyTodaySaved;   /* 0x2007C144 */
/* date stamp of g_energyStats (today record) */
extern uint32_t g_energyStatsDate;   /* 0x2007C14C */
/* uint8_t CT Direction (0/1), EEPROM 0x1311 */
extern uint8_t g_ctDirection;   /* 0x2007C156 */
extern int16_t g_ctCalib;   /* 0x2007C160 CT calibration, max 300, EEPROM 0x13B1 */
/* uint8_t Set ForceCharge Enable: SETTING_ON / SETTING_OFF, EEPROM 0x13BB */
extern uint8_t g_forceChargeEn;   /* 0x2007C165 */
extern uint16_t g_forceChargeTimers[3];   /* 0x2007C16C three minute counters, EEPROM 0x13A0 (6 bytes): [0] minutes in Standby / Fault, up to 1440;
 * at 1440 [1] = 5; [1] minutes left of the short battery run that follows a day of standing still (PYLON, Auto
 * mode: EnergyMode0); [2] minutes below SOC 95 with the battery above 40 V, up to 43200 (30 days): then a
 * force charge is due (ForceCharge_Request) */
/* uint16_t Reflux Power (export limit, W), 0..3100, EEPROM 0x1301 */
extern uint16_t g_antiRefluxPower;   /* 0x2007C172 */
/* uint8_t Anti Reflux Control on/off, EEPROM 0x1303 */
extern uint8_t g_antiRefluxEn;   /* 0x2007C174 */
/* 1 after 43200 minutes (30 days) below 95 % SOC; EEPROM 0x13BC */
extern uint8_t g_forceChargeDue;   /* 0x2007C17E */
/* BCD hour << 8 | minute */
extern uint16_t g_tmNow;   /* 0x2007C184 */
/* force charge running (due, enabled, inside the time window); scheduled ForceCharge ("Z" serial
 * numbers) */
extern uint8_t g_forceChargeActive;   /* 0x2007C18E */
/* low-voltage debounce counter (EnergyMode_0) */
extern uint8_t g_lowVoltDebounce;   /* 0x2007C1B0 */
/* seconds at 99 % SOC during a forced charge */
extern uint8_t g_fullSocSeconds;   /* 0x2007C1B1 */
/* 0 while a time-of-use rule is active */
extern uint8_t g_touNoRule;   /* 0x2007C1B2 1: no time-of-use rule active, the self-use mode runs (EnergyMode_1) */
/* last storage mode */
extern uint8_t g_storageModePrev;   /* 0x2007C1B3 */
extern uint8_t g_forceChargeReqNew;   /* 0x2007C1B8 */
extern uint8_t g_forceChargeReqOld;   /* 0x2007C1B9 */
extern int16_t g_dspPowerOffsetW;   /* 0x2007C1E6 power offset sent to the DSPs, W (signed) */
/* uint16_t[4] Set ForceChargeTime fields, EEPROM 0x2020.. (ForceChargeTime_Save) */
extern uint16_t g_forceChargeTime[4];   /* 0x2007C234 */
/* force charge start (BCD hhmm) */
extern uint16_t g_forceChargeStart;   /* 0x2007C23C */
/* force charge end (BCD hhmm) */
extern uint16_t g_forceChargeEnd;   /* 0x2007C23E */
extern TimingCfg_t g_timingCfg[6];   /* 0x2007C24A the timing mode fields */
extern ForceChargeTime_t g_forceChargeTimeEe;   /* 0x2007C26E the forced-charge window as saved */
extern PassiveCtrl_t g_passive;   /* 0x2007C278 passive mode (PassiveCtrl_t above; docs/passive_commands.md) */
/* int16 from cmd 0x104 (< 9999 or 0xFFFF) */
extern uint16_t g_cmd104Value;   /* 0x2007C280 */
extern PassiveSnap_t g_passiveSnap;   /* 0x2007C2B4 the passive state as last reported */
extern PeakShave_t g_peakShave;   /* 0x2007C2C8 peak shaving thresholds (PeakShave_t above) */
/* seconds over the limit */
extern uint8_t g_pccLimitTimer;   /* 0x2007C37A */
/* PCC frame to the DSP; DSP command payload */
extern uint8_t g_pccTxBuf[];   /* 0x2007E4E2 */

#endif
