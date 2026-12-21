/* include/me3k/events.h - events, logs and the SD card.
 * The prototypes of the functions defined in the files named below, with the types of their
 * definitions. Each C file includes the headers of the functions it defines, so the compiler
 * checks prototype and definition. A new function gets its prototype here, not an extern
 * declaration in the C files that call it. At the end: the global data of the subsystem with
 * plain C types, by address (most of it has no C definition: the build places it at its
 * address in the original image, config/symbols.txt). */
#ifndef ME3K_EVENTS_H
#define ME3K_EVENTS_H

#include <stdint.h>

/* ---- src/app/ee_misc.c ---- */
/* add an event record (8 bytes to the RAM list, 10 bytes to the EEPROM ring at the position EventRec_Addr ... */
void EventLog_Add(uint8_t *rec);

/* ---- src/app/event_csv_add.c ---- */
void EventCsv_Add(const uint8_t *s, uint8_t n);

/* ---- src/app/event_csv_snap.c ---- */
int EventCsv_Snapshot(void);

/* ---- src/app/event_log.c ---- */
/* time stamp the current record and write it */
void EventLog_StampWrite(void);
/* clear the event log */
void EventLog_Clear(void);
/* load the event log header; clear it when it is invalid */
void EventLog_LoadHeader(void);
/* start a new event record (ring of 10) */
void EventLog_NewRecord(void);

/* ---- src/app/event_scan.c ---- */
uint8_t Event_ScanAll(void);

/* ---- src/app/log_read.c ---- */
/* /20yy/Monthly/20yy-mm_SF.csv: the 31 daily PV values of month q[1] of year q[0] */
uint8_t Log_ReadMonthFile(uint8_t *q, uint8_t *out);
/* /20yy/Daily/yy-mm-dd_SF.csv: the 24 hourly PV values of day q[2] */
uint8_t Log_ReadDayFile(uint8_t *q, uint8_t *out);
/* /20yy/20yy_SF.csv: the 12 monthly PV values (7 digits, 32-bit big-endian) */
uint8_t Log_ReadYearFile(uint8_t *q, uint8_t *out);
/* read the first 512 bytes of a file and convert n 4-digit fields (5 bytes apart) */
uint8_t Log_ReadFields4(uint8_t *out, const char *path, uint8_t n);

/* ---- src/app/misc_small.c ---- */
/* 1 when Bcd_AnyInvalid(p, 4) reports a problem */
uint8_t Rec_CheckBad(uint8_t *p);

/* ---- src/app/mmc_sd.c ---- */
uint8_t SD_GetResponse(uint8_t Response);
uint8_t SD_Idle_Sta(void);
uint8_t SD_Init(void);
uint8_t SD_ReadSingleBlock(uint32_t sector, uint8_t *buffer);
uint8_t SD_ReceiveData(uint8_t *data, uint16_t len, uint8_t release);
uint8_t SD_SendCommand(uint8_t cmd, uint32_t arg, uint8_t crc);
uint8_t SD_SendCommand_NoDeassert(uint8_t cmd, uint32_t arg, uint8_t crc);
uint8_t SD_WriteSingleBlock(uint32_t sector, const uint8_t *data);
/* setup of the legacy SPI block (a leftover: the card runs on SSP0). */
void SPI_InitLegacy(void);
void SPI_SetSpeed(uint8_t SpeedSet);

/* ---- src/app/spi_ssp0.c ---- */
void SSP0_Init(void);
uint8_t SPI_ReadWriteByte(uint8_t data);

/* ---- src/app/checks_defaults.c ---- */
/* count the leading valid records (first byte < 200) */
void Records_CountValid(void);

/* ---- src/app/counter_resets.c ---- */
/* clear the event records (RAM and EEPROM 0x650..) */
void EventRec_Clear(void);
/* load the event records (100 x 8 bytes, 10-byte EEPROM slots) */
void EventRec_Load(void);
/* count an event: BCD counter +1, ring index, time stamp, save */
void ClrProdLog_Add(void);
/* log a new event record when any fault/alarm word changed since the last one */
void EventLog_CheckChange(void);

/* ---- src/app/active_events.c ---- */
void ActiveEvents_Collect(void);

/* ---- src/app/autotest_results.c ---- */
/* read event record idx (1-based, 6 bytes) */
void ClrProdLog_Read(uint8_t idx, uint8_t *buf);
void EventLogRec_Read(uint8_t idx, uint8_t *buf);

/* ---- src/app/events_defaults.c ---- */
/* 1 when v is one of the g_watchedEventCount listed codes */
uint8_t Event_IsWatched(uint8_t v);
/* log an event: {code, year, mon, mday, wday, hour, min, sec, 0x55, 0xAA} */
uint8_t Event_Log(uint8_t code);
/* event code raised (on) or cleared: event list, active list and SD log line */
uint8_t Event_Raise(uint8_t code, uint8_t on, uint8_t x, const char *name);
/* fault output P2.3: on while one of the faults is active (after 30 s off) */
void FaultOut_Update(uint8_t reset);

/* ---- src/app/sys_helpers.c ---- */
void CsvLine_Clear(void);
uint8_t Sd_ReadCsd(void);

/* ---- src/app/sys_misc2.c ---- */
/* a log record is pending (g_sysFlags.b1 bit 0): write it (EventCsv_Snapshot); on failure mark the SD ... */
void LogPending_Flush(void);
/* FatFs time stamp from the BCD clock (seconds not halved, as found) */
uint32_t get_fattime(void);
/* mount the SD card and open the log folder (two tries); g_sysFlags.b0 bit 6 = ok */
int Sd_Mount(void);

/* ---- src/app/util_bcd.c ---- */
uint16_t EventRec_Addr(uint16_t v);
int EventRec_Offset(uint8_t x);
uint16_t YearRec_Addr(uint16_t v);
uint16_t EventLogRec_Addr(uint16_t v);

/* g_activeEvents: the active events */
typedef struct { uint8_t b0; uint8_t count; } EvtCount_t;

/* g_eventLogState: the event log record being written, saved with a checksum at EEPROM 0x1000 */
typedef struct {
	uint8_t sum;                    /* +0x00 checksum of bytes 1..16 */
	uint8_t count;                  /* +0x01 */
	uint8_t r2[3];
	uint8_t rec[6];                 /* +0x05 the record being written */
	uint8_t time[6];                /* +0x0B its time stamp */
} EventLog_t;

/* g_clrProdLog / g_clrEventsLog: the logs of 'clear production data' and 'clear events': the
 * checksum, the slot written next of a ring of ten 6-byte time stamps in the EEPROM (ClrProdLog_Addr /
 * ClrEventsLog_Addr; Modbus 0x6007 / 0x6008), a 3-byte BCD count, the time stamp being written */
typedef struct { uint8_t sum; uint8_t head; uint8_t b[9]; } EeRing_t;

/* building g_csvLine: one character, and the two BCD digits of g_bcdScratch[k] (me3k/util.h) */
#define CSV_PUT(c) g_csvLine[g_csvLen] = (c); g_csvLen++
#define CSV_BCD_HI(k) CSV_PUT('0' + ((unsigned)g_bcdScratch[k] >> 4))
#define CSV_BCD_LO(k) CSV_PUT((g_bcdScratch[k] & 0x0F) + '0')

/* Event codes used outside the table of Event_ScanAll (the IDs of docs/rs485-modbus.md) */
enum {
	EVENT_HW_BAT_OCP = 0x0C,   /* ID 12 HwBatOCP */
	EVENT_SD_FAULT   = 0x62,   /* ID 98 SDfault */
	EVENT_CODE_NONE  = 0xAA    /* unused entry of g_activeEventCodes */
};

enum {
	EVENTREC_COUNT     = 100,   /* records of the event ring: g_eventRecs and the EEPROM */
	EVENTREC_SIZE      = 8,     /* one in g_eventRecs: code, BCD date / time */
	EVENTREC_EE_SIZE   = 10,    /* one in the EEPROM: the same and two marks */
	EVENTS_PER_PAGE    = 8,     /* event lists: rows 1..8, the title on row 0 */
	ACTIVE_EVENTS_MAX  = 50,    /* g_activeEventCodes */
	WATCHED_EVENTS_MAX = 100,   /* g_watchedEventCodes */
	EELOG_SLOTS        = 10,    /* records of the rings of g_eventLogState, g_clrProdLog, g_clrEventsLog */
	FAULTOUT_ON_S      = 30     /* the fault output (P2_FAULT_OUT) goes off after this many seconds (g_faultOutTimer) */
};

/* ---- data (RAM / flash addresses and notes from config/symbols.txt) ---- */
/* default BCD clock; default clock */
extern const uint8_t k_defaultClock[7];   /* 0x5A324 */
/* default for EEPROM 0x57 */
extern uint8_t k_defaultLastDate[7];   /* 0x62217 */
/* "/ES3000firmware/ARM.hex" */
extern const char k_pathArmHex[];   /* 0x6223A */
/* "/ES3000firmware/ARM.bin" */
extern const char k_pathArmBin[];   /* 0x62254 */
/* "/SafetySTART.txt"; "/Insulation.txt" */
extern const char k_pathSafetyStart[];   /* 0x622A0 */
/* "/SafetyVolt.txt"; "/Insulation.txt" */
extern const char k_pathSafetyVolt[];   /* 0x622B1 */
/* "/SafetyFreq.txt"; "/Insulation.txt" */
extern const char k_pathSafetyFreq[];   /* 0x622C1 */
/* "/Insulation.txt" */
extern const char k_pathInsulation[];   /* 0x622D1 */
/* event name "GridOVP" */
extern const char k_ev_GridOVP[];   /* 0x6276C */
/* event name "GridUVP" */
extern const char k_ev_GridUVP[];   /* 0x62774 */
/* event name "GridOFP" */
extern const char k_ev_GridOFP[];   /* 0x6277C */
/* event name "LiBat_Com_Err" */
extern const char k_ev_LiBat_Com_Err[];   /* 0x62784 */
/* event name "GridUFP" */
extern const char k_ev_GridUFP[];   /* 0x62792 */
/* event name "BatOVP" */
extern const char k_ev_BatOVP[];   /* 0x6279A */
/* event name "VLvrtlow" */
extern const char k_ev_VLvrtlow[];   /* 0x627A1 */
/* event name "HW_LLCBus_OVP" */
extern const char k_ev_HW_LLCBus_OVP[];   /* 0x627AA */
/* event name "HW_Boost_OVP" */
extern const char k_ev_HW_Boost_OVP[];   /* 0x627B8 */
/* event name "HwBuckBoostOCP" */
extern const char k_ev_HwBuckBoostOCP[];   /* 0x627C5 */
/* event name "HwBatOCP" */
extern const char k_ev_HwBatOCP[];   /* 0x627D4 */
/* event name "HwAcOCP" */
extern const char k_ev_HwAcOCP[];   /* 0x627DD */
/* event name "HwADFaultIGrid" */
extern const char k_ev_HwADFaultIGrid[];   /* 0x627E5 */
/* event name "HwADFaultDCI" */
extern const char k_ev_HwADFaultDCI[];   /* 0x627F4 */
/* event name "HwADFaultVGrid" */
extern const char k_ev_HwADFaultVGrid[];   /* 0x62801 */
/* event name "MChip_Fault" */
extern const char k_ev_MChip_Fault[];   /* 0x62810 */
/* event name "HwAuxPowerFault" */
extern const char k_ev_HwAuxPowerFault[];   /* 0x6281C */
/* event name "LLCBusOVP" */
extern const char k_ev_LLCBusOVP[];   /* 0x6282C */
/* event name "SwBusOVP" */
extern const char k_ev_SwBusOVP[];   /* 0x62836 */
/* event name "BatOCP" */
extern const char k_ev_BatOCP[];   /* 0x6283F */
/* event name "DciOCP" */
extern const char k_ev_DciOCP[];   /* 0x62846 */
/* event name "SwOCPInstant" */
extern const char k_ev_SwOCPInstant[];   /* 0x6284D */
/* event name "BuckOCP" */
extern const char k_ev_BuckOCP[];   /* 0x6285A */
/* event name "AcRmsOCP" */
extern const char k_ev_AcRmsOCP[];   /* 0x62862 */
/* event name "Overload" */
extern const char k_ev_Overload[];   /* 0x6286B */
/* event name "MeterCommFault" */
extern const char k_ev_MeterCommFault[];   /* 0x6287C */
/* event name "Inconsistency_VGrid" */
extern const char k_ev_Inconsistency_VGrid[];   /* 0x6288B */
/* event name "Inconsistency_FGrid" */
extern const char k_ev_Inconsistency_FGrid[];   /* 0x6289F */
/* event name "Inconsistency_DCI" */
extern const char k_ev_Inconsistency_DCI[];   /* 0x628B3 */
/* event name "SpiCommLose" */
extern const char k_ev_SpiCommLose[];   /* 0x628C5 */
/* event name "SciCommLose" */
extern const char k_ev_SciCommLose[];   /* 0x628D1 */
/* event name "RecoverRelayFail" */
extern const char k_ev_RecoverRelayFail[];   /* 0x628DD */
/* event name "OverTemp_BAT" */
extern const char k_ev_OverTemp_BAT[];   /* 0x628EE */
/* event name "OverTemp_HeatSink" */
extern const char k_ev_OverTemp_HeatSink[];   /* 0x628FB */
/* event name "OverTemp_Env" */
extern const char k_ev_OverTemp_Env[];   /* 0x6290D */
/* event name "unrecoverHwAcOCP" */
extern const char k_ev_unrecoverHwAcOCP[];   /* 0x6291A */
/* event name "unrecoverBusOVP" */
extern const char k_ev_unrecoverBusOVP[];   /* 0x6292B */
/* event name "unrecoverEPSBatOCP" */
extern const char k_ev_unrecoverEPSBatOCP[];   /* 0x6293B */
/* event name "unrecoverOCPInstant" */
extern const char k_ev_unrecoverOCPInstant[];   /* 0x6294E */
/* event name "unrecoverRelayFail" */
extern const char k_ev_unrecoverRelayFail[];   /* 0x6298B */
/* event name "OverTempDerating " */
extern const char k_ev_OverTempDerating[];   /* 0x6299E */
/* event name "OverFreqDerating " */
extern const char k_ev_OverFreqDerating[];   /* 0x629B0 */
/* event name "RemoteDerating" */
extern const char k_ev_RemoteDerating[];   /* 0x629C2 */
/* event name "RemoteOff" */
extern const char k_ev_RemoteOff[];   /* 0x629D1 */
/* event name "BatLowVoltage" */
extern const char k_ev_BatLowVoltage[];   /* 0x629DB */
/* event name "BatLowVoltageShut" */
extern const char k_ev_BatLowVoltageShut[];   /* 0x629E9 */
/* event name "CLSRefluxLimitAlarm" */
extern const char k_ev_CLSRefluxLimitAlarm[];   /* 0x629FB */
/* event name "SwVerNotConsistent" */
extern const char k_ev_SwVerNotConsistent[];   /* 0x62A0F */
/* event name "CommEEPROMfault" */
extern const char k_ev_CommEEPROMfault[];   /* 0x62A22 */
/* event name "RTCFault" */
extern const char k_ev_RTCFault[];   /* 0x62A32 */
/* event name "BatOCD" */
extern const char k_ev_BatOCD[];   /* 0x62A3B */
/* event name "BatSCD" */
extern const char k_ev_BatSCD[];   /* 0x62A42 */
/* event name "BatOV" */
extern const char k_ev_BatOV[];   /* 0x62A49 */
/* event name "BatUV" */
extern const char k_ev_BatUV[];   /* 0x62A4F */
/* event name "BatOTD" */
extern const char k_ev_BatOTD[];   /* 0x62A55 */
/* event name "BatOTC" */
extern const char k_ev_BatOTC[];   /* 0x62A5C */
/* event name "BatUTD" */
extern const char k_ev_BatUTD[];   /* 0x62A63 */
/* event name "BatUTC" */
extern const char k_ev_BatUTC[];   /* 0x62A6A */
/* "/ES3000firmware/DSPM.hex" */
extern const char k_pathDspMHex[];   /* 0x62D7E */
/* "/ES3000firmware/DSPS.hex" */
extern const char k_pathDspSHex[];   /* 0x62D98 */
/* "/ES3000firmware/DSPM.bin" */
extern const char k_pathDspMBin[];   /* 0x62DB2 */
/* "/ES3000firmware/DSPS.bin" */
extern const char k_pathDspSBin[];   /* 0x62DCC */
extern const char *g_txtEvents[][2];   /* 0x10000024 event texts [code - 1][language 0 / 1] */
/* number of valid event records */
extern uint8_t g_eventRecCount;   /* 0x100003FC */
/* event list view (0 / 1) */
extern uint8_t g_eventListView;   /* 0x100003FD */
/* event records, 100 x 8 bytes (code, BCD date / time); record buffer (BCD date) */
extern uint8_t g_eventRecs[];   /* 0x10000FCC */
extern uint8_t g_activeEventRecs[][8];   /* 0x100012EC the event records of the active events, 8 bytes each */
extern uint8_t g_activeEventCodes[50];   /* 0x1000147C the codes of the active events */
extern uint16_t g_dspTripFlags[5];   /* 0x100014CC trip flags from the DSPs (second flag of Event_Raise) */
extern EventLog_t g_eventLogState;   /* 0x10001684 the event log record being written */
extern EeRing_t g_clrProdLog;   /* 0x10001695 'clear production data' log, EEPROM 0x107D (ring 0x1082) */
extern EeRing_t g_clrEventsLog;   /* 0x100016A0 'clear events' log, EEPROM 0x10BE (ring 0x10C3) */
/* g_logicIfState and the remote switch (REG_REMOTE_SWITCH). Constants only (me3k_enums.h says why). */
enum {
	LOGICIF_RUN  = 0x55,
	LOGICIF_STOP = 0x66
};
/* logic interface input state 0x55 / 0x66 (sent to the DSP) */
extern uint8_t g_logicIfState;   /* 0x2007C067 */
/* uint8_t Logic interface: SETTING_ON / SETTING_OFF, EEPROM 0x3A */
extern uint8_t g_logicIf;   /* 0x2007C068 */
/* logic interface (DRM) power limit 1 in % (100 = none), sent to the DSP */
extern uint8_t g_logicIfExportPct;   /* 0x2007C069 */
/* logic interface (DRM) power limit 2 in % (100 = none), sent to the DSP */
extern uint8_t g_logicIfImportPct;   /* 0x2007C06A */
extern uint16_t g_alertsLogged;   /* 0x2007C168 g_invStatus.alerts at the last event scan (EventLog_CheckChange) */
extern uint16_t g_armFaultsLogged;   /* 0x2007C16A g_invStatus.armFaults at the last event scan */
/* auto test CSV line length (g_csvLine) */
extern uint8_t g_csvLen;   /* 0x2007C2F8 */
extern char g_sdRootPath[];   /* 0x2007C2F9 */
/* byte count of the last f_write; bytes written */
extern uint32_t g_fileBytesWritten;   /* 0x2007C34C */
/* f_read byte count; bytes read */
extern uint32_t g_logBr;   /* 0x2007C350 */
/* log / CSV writer guard (set while a record is written) */
extern uint8_t g_logBusy;   /* 0x2007C354 */
/* daily energy CSV open; daily file open */
extern uint8_t g_csvDayOpen;   /* 0x2007C355 */
/* monthly energy CSV open; monthly file open */
extern uint8_t g_csvMonthOpen;   /* 0x2007C356 */
/* yearly energy CSV open; yearly file open */
extern uint8_t g_csvYearOpen;   /* 0x2007C357 */
extern EvtCount_t g_activeEvents;   /* 0x2007C358 the number of active events */
/* first record of the event ring (0..99) */
extern uint8_t g_eventRingHead;   /* 0x2007C35C */
extern uint8_t g_faultOutTimer;   /* 0x2007C35D */
/* SD card type: 0 MMC, 1 SDv1, 2 SDv2 (byte address), 4 SDHC (block address) */
extern uint8_t SD_Type;   /* 0x2007C3CC */
extern char g_csvLine[];   /* 0x2007E878 CSV / log line being built (length g_csvLen), 200 bytes */
/* 512-byte log read buffer; file read buffer */
extern uint8_t g_logBuf[512];   /* 0x2007EEE8 */

#endif
