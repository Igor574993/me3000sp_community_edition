/* include/me3k/dsplink.h - the internal link to the DSPs (UART1) and the DSP updates.
 * The prototypes of the functions defined in the files named below, with the types of their
 * definitions. Each C file includes the headers of the functions it defines, so the compiler
 * checks prototype and definition. A new function gets its prototype here, not an extern
 * declaration in the C files that call it. At the end: the global data of the subsystem with
 * plain C types, by address (most of it has no C definition: the build places it at its
 * address in the original image, config/symbols.txt). */
#ifndef ME3K_DSPLINK_H
#define ME3K_DSPLINK_H

#include <stdint.h>

/* ---- src/app/bat_dsp_send.c ---- */
/* send the edited battery settings (big-endian words) to the DSP, up to 6 tries; on success make them ... */
uint8_t BatSet_SendToDsp(void);

/* ---- src/app/dsp_cmdq.c ---- */
void DspCmdQueue_Run(void);

/* ---- src/app/dspupg_file.c ---- */
uint8_t DspUpg_SendFile(const uint8_t *id, const char *path, int bin);

/* ---- src/app/dspupg_hex.c ---- */
uint8_t DspUpg_SendHex(const uint8_t *data, uint32_t len, uint8_t mode);
/* start a DSP update: 55 AA 01 07 0D 90 + 5 bytes id + sum16, 3 tries; then send the id record and the ... */
uint8_t DspUpg_Start(const uint8_t *id);

/* ---- src/app/dspupg_rx.c ---- */
uint8_t DspUpg_RxAnswer(void);

/* ---- src/app/ee_misc.c ---- */
/* device info block (32 bytes) */
void DeviceInfo_Fill(uint8_t *d);

/* ---- src/app/ilink_exchange.c ---- */
uint8_t ILink_Exchange(void);

/* ---- src/app/ilink_frame.c ---- */
/* send command 0xB2 <sub> <data> to the master DSP; 0 = sent, 0xFF = UART error */
uint8_t InternalLink_SendFrame(uint8_t sub, uint8_t *data, uint8_t len);
uint8_t ILink_SendFrame2(uint8_t sub, uint8_t *data, uint8_t len);

/* ---- src/app/ilink_locked.c ---- */
uint8_t ILink_SetReactiveModeLocked(uint8_t *x);
uint8_t ILink_SetPowerLimitPctLocked(uint8_t *x);
uint8_t ILink_ClearEnergyLocked(void);
uint8_t likely_ILink_SetPowerFactorLocked(uint8_t *x);
uint8_t ILink_SetReactivePowerLocked(uint8_t *x);
/* read DSP parameter block id into buf */
uint8_t DspParam_Read(uint8_t id, uint8_t *buf);
/* read DSP parameter 0x3A */
uint8_t ILink_ReadParam3ALocked(uint8_t *buf);
uint8_t ILink_SetRemoteSwitchLocked(uint8_t *x);
uint8_t ILink_CountryDefaultsLocked(void);
/* write DSP parameter block id from buf */
uint8_t DspParam_Write(uint8_t id, uint8_t *buf);
/* write DSP parameter 0x3A */
uint8_t ILink_WriteParam3ALocked(uint8_t *buf);
uint8_t ILink_SendFrameLocked(uint8_t a, uint8_t *b, uint16_t n);
uint8_t InternalLink_SendLocked(uint8_t cmd, uint8_t *data, uint16_t len);

/* ---- src/app/ilink_req.c ---- */
/* command 0x81, 2 data bytes */
uint8_t ILink_SetPowerLimitPct(uint8_t *data);
/* command 0x84, but the answer is checked for 0x83 (as found) */
uint8_t ILink_SetReactiveMode(uint8_t *data);
/* command 0x82 */
uint8_t likely_ILink_SetPowerFactor(uint8_t *data);
/* command 0x83 */
uint8_t ILink_SetReactivePower(uint8_t *data);
/* command 0x80, 1 data byte */
uint8_t ILink_SetRemoteSwitch(uint8_t *data);
/* command 0x50, no data */
uint8_t ILink_ClearEnergy(void);
/* command 0x40, no data */
uint8_t ILink_CountryDefaults(void);
/* read DSP parameter id (command 0x60): 64 data bytes for 0x36/0x37/0x3A/0x3B, else 32 (0x39: 2 bytes, also ... */
uint8_t ILink_ReadParam(uint8_t id, uint8_t *dst);
/* write DSP parameter id (command 0x06): 64 data bytes for 0x36/0x37/0x3A/0x3B, else 32; acknowledged with ... */
uint8_t ILink_WriteParam(uint8_t id, uint8_t *src);
/* DSP link hello (command 0x10: country, +0x44, CT direction) while the DSP ready pin P2.11 is high and the ... */
void ILink_Hello(void);

/* ---- src/app/mbinfo_clear.c ---- */
/* read DSP parameter 0x39 and keep its first word (big-endian) in g_dspParam39 */
uint8_t DspParam39_Read(void);

/* ---- src/app/menu_screens.c ---- */
/* load the insulation test parameters from /Insulation.txt and send them (DSP 0x38) */
void Insulation_LoadAndSend(void);
void SafetyStart_LoadAndSend(void);
void SafetyFreq_LoadAndSend(void);
void SafetyVolt_LoadAndSend(void);

/* ---- src/app/misc_small.c ---- */
/* write DSP parameter block 0x30, one retry; 0 ok, -1 failed */
int DspParam30_Write(uint8_t *p);

/* ---- src/app/counters.c ---- */
uint8_t SafetyStart_Check(const uint8_t *p);
uint8_t SafetyFreq_Check(const uint8_t *p);
uint8_t SafetyVolt_Check(const uint8_t *p);
uint8_t Inv_NotRunning(void);

/* ---- src/app/events_defaults.c ---- */
/* update the master ('M') or slave ('S') DSP; P2.10 selects the slave */
uint8_t Dsp_Update(uint8_t which);
/* 1 when a file for at least one DSP is on the card: a DSP update will follow */
int Dsp_AnyFileOnCard(void);
int Dsp_UpdateFailed(void);
/* update both DSPs from the SD card (.hex, else .bin) and show the results */
void Dsp_UpdateBothFromSd(void);

/* ---- src/app/sys_helpers.c ---- */
uint8_t PeakShave_SendToDsp(uint8_t on);

/* ---- src/app/uart2_flush.c ---- */
void Uart1_FlushRx(void);

/* ---- src/app/uart_getbyte.c ---- */
uint8_t Uart1_GetByte(uint8_t *c);

/* ---- src/app/uart_ring.c ---- */
/* UART1 UART_IntTransmit */
void Uart1_IntTransmit(void);
/* UART1 9600 8N1, interrupt driven */
void Uart1_Setup(void);

/* g_dspParam39: the first word of DSP parameter 0x39 (big-endian in the DSP's block); most code
 * tests bit 7 of its low byte (.b[0] & 0x80: the status line row, the wizard, the UART0 AT poll). */
typedef union {
	uint16_t w;
	uint8_t b[2];
} DspParam39_t;

/* g_dspCmdQueue: commands waiting for the DSPs */
typedef struct { uint16_t cmd; uint16_t val; } DspCmd_t;
typedef struct { DspCmd_t e[20]; uint8_t count; } DspCmdQueue_t;
/* g_dspFlagsFA: a flag byte from the DSPs' answer */
typedef union {
	uint8_t byte;
	struct { uint8_t f0 : 1, f1 : 1, f2 : 1, f3 : 1, f4 : 1, epsOut : 1, f6 : 1, f7 : 1; };
} DspRxFlags_t;
/* g_lastReadings: the last four sets of readings from the DSPs, a ring (idx = the next) */
typedef union {
	int16_t v[14];
	struct {
		int16_t gridV, gridFreq;    /* Vg, Fg (the event CSV's columns) */
		int16_t outI;               /* Io  register 0x207 */
		int16_t busV, midV;         /* Vbus, Vmid  registers 0x22D, 0x22E */
		int16_t ibb;                /* Ibb  register 0x22F */
		int16_t battV, battI;       /* Vbat, Ibat  registers 0x20E, 0x20F */
		int16_t invTemp, battTemp;  /* Tinv, Tbat  registers 0x238, 0x211 */
		int16_t soc;                /* SOC  register 0x210 */
		int16_t dci;                /* DCI  register 0x23B */
		int16_t chgLimit, dischgLimit;  /* Ibcl, Ibdl: the BMS current limits in force */
	};
} DspReading_t;
typedef struct { DspReading_t r[4]; uint8_t idx; } LastReadings_t;

/* error counters of the ILINK_REQ requests (src/app/ilink_req.c) */
extern uint8_t g_ilinkCountryDefaultsErrs, g_ilinkClearEnergyErrs, g_ilinkSetRemoteSwitchErrs, g_ilinkSetPowerLimitPctErrs, likely_g_ilinkSetPowerFactorErrs,
	g_ilinkSetReactivePowerErrs, g_ilinkSetReactiveModeErrs;

/* ---- data (RAM / flash addresses and notes from config/symbols.txt) ---- */
extern const uint8_t k_dspUpgEof[6];   /* 0x62E32 end-of-file record of a DSP update: ':' 00 00 00 ... */
extern LastReadings_t g_lastReadings;   /* 0x100015F6 the last four sets of DSP readings */
extern DspCmdQueue_t g_dspCmdQueue;   /* 0x100050C0 commands waiting for the DSPs */
/* parameter buffer for the DSP parameter read/write (DspParam_Read / DspParam_Write, id 0x32 = 81.S1) */
extern uint8_t g_dspParamBuf[];   /* 0x10005164 */
/* DSP upgrade packet buffer (0x3A, len, address, data); record buffer */
extern uint8_t g_dspUpgPacket[];   /* 0x100053BC */
extern uint8_t g_dspUpgRx[];   /* 0x10005452 */
extern DspRxFlags_t g_dspFlagsFA;   /* 0x2007C0FA flag byte from the DSPs (bit 5: EPS output) */
/* DSP model index (rated power) */
extern uint16_t g_dspModelIdx;   /* 0x2007C100 */
/* phase power R (signed) */
extern int16_t g_phasePowerR;   /* 0x2007C158 */
/* phase power S (signed) */
extern int16_t g_phasePowerS;   /* 0x2007C15A */
/* phase power T (signed) */
extern int16_t g_phasePowerT;   /* 0x2007C15C */
extern DspParam39_t g_dspParam39;   /* 0x2007C18C DSP parameter 0x39, first word (DspParam39_t above) */
/* command mode, << 2 into the link flags byte; 0 auto, 1 standby, 2 discharge, 3 charge */
extern uint8_t g_dspCmdMode;   /* 0x2007C1E0 */
/* charge power command sent to the DSP (link request bytes 4-5) */
extern uint16_t g_dspChargePowerW;   /* 0x2007C1E2 */
/* discharge power command sent to the DSP (link request bytes 6-7) */
extern uint16_t g_dspDischargePowerW;   /* 0x2007C1E4 */
/* rotating battery-limit set in the link request (0..2); which of the three value sets goes out
 * next; which value set the next DSP exchange carries */
extern uint8_t g_ilinkSetIdx;   /* 0x2007C1ED */
/* ILink_ReadParam retry counter */
extern uint8_t g_ilinkReadErrs;   /* 0x2007C1EE */
/* ILink_WriteParam retry counter */
extern uint8_t g_ilinkWriteErrs;   /* 0x2007C1EF */
/* consecutive send errors (InternalLink_SendFrame); consecutive errors */
extern uint8_t g_ilinkSendErrs;   /* 0x2007C1F8 */
/* consecutive send errors (ILink_SendFrame2); consecutive errors */
extern uint8_t g_ilinkSendErrs2;   /* 0x2007C1F9 */
extern uint8_t g_batTypeApplied;   /* 0x2007C21F set when a battery type is applied, cleared by the battery type menu; never read */
extern uint16_t g_dspParam39Logged;   /* 0x2007C35E */
extern uint32_t g_dspUpgAddr;   /* 0x2007C374 */
extern uint8_t g_dspUpgExtSent;   /* 0x2007C378 */
/* 1 = send EOF, 2 = EOF sent */
extern uint8_t g_dspUpgState;   /* 0x2007C379 */
/* internal link rx frame */
extern uint8_t g_ilinkRx[];   /* 0x2007E398 */
/* internal link tx frame */
extern uint8_t g_ilinkTx[];   /* 0x2007E46A */

#endif
