/* include/me3k/battery.h - battery: BMS on CAN and RS485 (UART2), battery types and settings, battery update.
 * The prototypes of the functions defined in the files named below, with the types of their
 * definitions. Each C file includes the headers of the functions it defines, so the compiler
 * checks prototype and definition. A new function gets its prototype here, not an extern
 * declaration in the C files that call it. */
#ifndef ME3K_BATTERY_H
#define ME3K_BATTERY_H

#include <stdint.h>

/* ---- src/app/bat_can_cmd.c ---- */
void likely_BatCan_SendBurst(uint8_t a, uint8_t b, uint32_t id);
/* one CAN2 frame 0x606 { a, FF FF FF, FF FF FF FF }, then wait up to 10 ticks */
void likely_BatCan_Send606(uint8_t a);
/* BMS CAN polling, every second call: request block pos of the modules (0x605 per module, then 0x705 in ... */
void likely_BatCan_PollStep(void);

/* ---- src/app/bat_dsp.c ---- */
uint8_t maybe_BatType_FromDsp(uint8_t keep);

/* ---- src/app/bat_name.c ---- */
void Bat_FormatName(char *out);

/* ---- src/app/bat_upg.c ---- */
uint8_t BatUpg_FlashApp(void);
/* core image, then check that every module reports the version of the APP file */
uint8_t BatUpg_FlashCore(void);

/* ---- src/app/batupg_cmd.c ---- */
uint8_t BatUpg_SendCmd7FD(uint32_t *d);
/* set up the update: id fields, 1 KiB blocks, block count from the file size */
uint8_t BatUpg_Setup(uint8_t a, uint8_t b, uint16_t c, uint8_t d, uint8_t e);
/* announce a block (number, size, CRC) with command 0x7FC and wait for the answer */
uint8_t BatUpg_SendBlockHdr(uint16_t crc, uint32_t tmo);
/* announce the update (command 0x7FB: last block number, block size); retries n times, a timeout (1) waits 800 */
uint8_t BatUpg_SendStart(uint32_t tmo, uint8_t n);
/* command 0x7FF (start = 3 / end = 2 of module a), n tries */
uint8_t BatUpg_SendCmd7FF(uint8_t a, uint32_t tmo, uint8_t n);
/* after the blocks were sent: ask every module (command 0x7FE) for its missing-block mask and resend those ... */
int BatUpg_ResendMissing(void *fp, uint32_t tmo, uint8_t rounds);

/* ---- src/app/batupg_state.c ---- */
uint8_t BatUpg_GetState849(void);
void BatUpg_SetStatus(uint32_t v);
void BatUpg_SetVersionWord(uint8_t hi);

/* ---- src/app/bms_limits.c ---- */
void Bms_SetCurrentLimits(uint16_t chg, uint16_t dischg);

/* ---- src/app/bmscan_poll.c ---- */
int BmsCan_Poll(void);
/* CAN link test: send g_canTestFrame (0x305, 00..07) with testMode set, so that BmsCan_OnRx posts ... */
int BmsCan_Poll2(void);

/* ---- src/app/can_bms.c ---- */
/* battery CAN (CAN2) start-up: 250 kbit/s for battery type 3, else 500 kbit/s; acceptance filter bypassed ... */
void BmsCan_Init(void);
/* the same without resetting the ops table (re-init after a battery type change). */
void BmsCan_Reinit(void);
void BmsCan_InitOps(void);

/* ---- src/app/ee_default.c ---- */
void Bms34_Default(void);

/* ---- src/app/ee_load.c ---- */
/* the original saves the default with ModbusAddr_Save (copy-paste slip) */
void Bms26_Load(void);
void BatType_Load(void);
void Bms34_Load(void);

/* ---- src/app/ee_misc.c ---- */
/* wait (2-unit steps) until the updater state g_batUpgState+0x848 becomes 2; 0 = it did, 1 = timeout */
uint8_t BatUpg_WaitAnswer(uint32_t tmo);
/* start the BMS firmware update unless the battery is in a state where it must not (both values < 1800, flag ... */
uint8_t BatUpg_Start(void);

/* ---- src/app/ee_save.c ---- */
void BatType_Save(void);
void Bms34_Save(void);

/* ---- src/app/menu_apply.c ---- */
/* Battery Capacity 1..999 Ah */
void Bat_ApplyCapacity(void);
/* Max Discharge(A) x0.01, max 70.00 */
void Bat_ApplyMaxDischargeA(void);
/* Over(V)Protection <= 59.3 V */
void Bat_ApplyOverVProt(void);
/* Max Charge(A) <= 65.00 A */
void Bat_ApplyMaxChargeA(void);
/* Empty Discharged(V) 42.50..54.00 */
void Bat_ApplyEmptyV(void);
/* Full Charged(V) 47.01..58.90 */
void Bat_ApplyFullV(void);
/* Max Charge(V) <= 58.9 V (both branches are the same in the original) */
void Bat_ApplyMaxChargeV(void);
/* Min Discharge(V): 47.0..52.0 V for known types, else 43.5..54.0 V */
void Bat_ApplyMinDischargeV(void);
/* Low(V)Protection: 46.0..54.0 V for known types, else 42.5..54.0 V */
void Bat_ApplyLowVProt(void);
/* battery screen: remember the selected line, back to the brand screen for the access level */
void Bat_RememberLine(void);
/* two-step % editor for the battery settings: the first value (row 2) goes to +0x14 and becomes the minimum ... */
void maybe_BatPctPair_Apply(void);

/* ---- src/app/menu_bat.c ---- */
/* battery type selected: save it, keep the edited parameters, restart the BMS link */
void Bat_ApplySettings(void);

/* ---- src/app/menu_bat_done.c ---- */
/* apply the battery parameters (BatSet_SendToDsp), show the result, mark them as set */
void BatParam_Apply(void);

/* ---- src/app/misc_small.c ---- */
/* copy the name text of the selected battery type */
void BatType_CopyName(void);
int BatUpg_Begin(void);
/* select battery type t (< 7) and copy its name */
uint8_t BatType_Set(uint16_t t);

/* ---- src/app/pylon.c ---- */
/* CID2 0x42 "get analog value" for battery idx (address idx+2). */
void Pylon_GetAnalog(int idx);
/* CID2 0x92 "get charge/discharge management info" for battery idx (address idx+2). */
void Pylon_GetChargeMgmt(int idx);
/* UART2 link test: send 01..08 and wait for up to 8 receive signals (100 ticks each); a timeout gives 0, ... */
uint8_t likely_Pylon_LinkTest(void);

/* ---- src/app/pylon_checksum.c ---- */
uint16_t Pylon_FrameChecksum(uint8_t *buf, uint16_t len);

/* ---- src/app/sys_1bc.c ---- */
/* 1 when one of the first three big-endian u16 values is above 1 */
uint8_t likely_Words_AnyAbove1(const uint8_t *p);

/* ---- src/app/sys_24x.c ---- */
/* battery type 6 */
void BatType_Default6(void);
/* (saves with ModbusAddr_Save: firmware slip, kept as found) */
void Bms26_Default(void);

/* ---- src/app/tick_timers.c ---- */
/* the same for the second port (g_uart0RxTimeout / g_uart0RxState) */
void Port2_RxTimeoutTick(void);

/* ---- src/app/uart2.c ---- */
/* RX callback: drain the FIFO into the ring buffer, then wake the reader. */
void Uart2_IntReceive(void);
/* 8N1, 115200 for Pylontech (battery type 1) else 9600; RX interrupt on. */
void Uart2_Setup(void);
/* line-status error callback (does nothing) */
void Uart2_IntErr(uint8_t bLSErrType);
/* TX callback (and first-byte kick from Uart2_Send). */
void Uart2_IntTransmit(void);

/* ---- src/app/uart2_flush.c ---- */
/* drop everything received on UART2 */
void Uart2_FlushRx(void);

#endif
