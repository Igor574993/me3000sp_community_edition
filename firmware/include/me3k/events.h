/* include/me3k/events.h - events, logs and the SD card.
 * The prototypes of the functions defined in the files named below, with the types of their
 * definitions. Each C file includes the headers of the functions it defines, so the compiler
 * checks prototype and definition. A new function gets its prototype here, not an extern
 * declaration in the C files that call it. */
#ifndef ME3K_EVENTS_H
#define ME3K_EVENTS_H

#include <stdint.h>

/* ---- src/app/ee_misc.c ---- */
/* add an event record (8 bytes to the RAM list, 10 bytes to the EEPROM ring at the position EventRec_Addr ... */
void EventLog_Add(uint8_t *rec);

/* ---- src/app/event_csv_add.c ---- */
void EventCsv_Add(const uint8_t *s, uint8_t n);

/* ---- src/app/event_csv_snap.c ---- */
int maybe_EventCsv_Snapshot(void);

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
uint8_t likely_Event_ScanAll(void);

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
uint8_t likely_Rec_CheckBad(uint8_t *p);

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

/* ---- src/app/sys_1bc.c ---- */
/* count the leading valid records (first byte < 200) */
void Records_CountValid(void);

/* ---- src/app/sys_1c4.c ---- */
/* clear the event records (RAM and EEPROM 0x650..) */
void EventRec_Clear(void);
/* load the event records (100 x 8 bytes, 10-byte EEPROM slots) */
void EventRec_Load(void);
/* count an event: BCD counter +1, ring index, time stamp, save */
void EventCount_Add(void);
/* log a new event record when any fault/alarm word changed since the last one */
void likely_EventLog_CheckChange(void);

/* ---- src/app/sys_208.c ---- */
void ActiveEvents_Collect(void);

/* ---- src/app/sys_21x.c ---- */
/* read event record idx (1-based, 6 bytes) */
void EventRec_Read(uint8_t idx, uint8_t *buf);
void EventLogRec_Read(uint8_t idx, uint8_t *buf);

/* ---- src/app/sys_24x.c ---- */
/* 1 when v is one of the g_fc38Len listed codes */
uint8_t Code_InList(uint8_t v);
/* log an event: {code, year, mon, mday, wday, hour, min, sec, 0x55, 0xAA} */
uint8_t Event_Log(uint8_t code);
/* event code raised (on) or cleared: event list, active list and SD log line */
uint8_t Event_Raise(uint8_t code, uint8_t on, uint8_t x, const char *name);
/* fault output P2.3: on while one of the faults is active (after 30 s off) */
void FaultOut_Update(uint8_t reset);

/* ---- src/app/sys_4xx.c ---- */
void CsvLine_Clear(void);
uint8_t Sd_ReadCsd(void);

/* ---- src/app/sys_misc2.c ---- */
/* a log record is pending (g_sysFlags.b1 bit 0): write it (maybe_EventCsv_Snapshot); on failure mark the SD ... */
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

#endif
