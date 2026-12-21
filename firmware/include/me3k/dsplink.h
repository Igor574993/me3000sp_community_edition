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

/* Constants only (me3k_enums.h says why): the variables keep their types.
 * Commands on the link: byte 5 of a request, byte 2 of the answer. docs/dsp.md */
enum {
	DSPLINK_WRITE_PARAM        = 0x06,   /* a parameter table, DSPPARAM_* */
	DSPLINK_HELLO              = 0x10,
	DSPLINK_EXCHANGE           = 0x20,   /* once a second */
	DSPLINK_COUNTRY_DEFAULTS   = 0x40,
	DSPLINK_CLEAR_ENERGY       = 0x50,
	DSPLINK_READ_PARAM         = 0x60,
	DSPLINK_SET_REMOTE_SWITCH  = 0x80,
	DSPLINK_SET_POWER_LIMIT    = 0x81,
	DSPLINK_SET_POWER_FACTOR   = 0x82,
	DSPLINK_SET_REACTIVE_POWER = 0x83,
	DSPLINK_SET_REACTIVE_MODE  = 0x84,
	DSPLINK_UPDATE             = 0x90,   /* start of a software update (dspupg_hex.c, dspupg_file.c) */
	DSPLINK_WRITE_VARS         = 0xB2    /* DSPVARS_* */
};

/* What DSPLINK_WRITE_VARS writes: the first argument of InternalLink_SendLocked / ILink_SendFrameLocked */
enum {
	DSPVARS_POWER_CMD    = 0,   /* charge / discharge command of the passive mode */
	DSPVARS_CT_DIRECTION = 1,
	DSPVARS_PEAK_SHAVE   = 2,
	DSPVARS_ANTI_REFLUX  = 3,
	DSPVARS_PCC          = 4,
	DSPVARS_BATTERY      = 6    /* capacity, over-voltage protection */
};

/* Parameter tables of the DSPs (DspParam_Read / DspParam_Write). 0x33, 0x37, 0x39 and 0x3A are not
 * decoded and stay numbers. docs/dsp.md */
enum {
	DSPPARAM_START       = 0x30,   /* conditions for connecting to the grid */
	DSPPARAM_VOLT        = 0x31,   /* grid voltage limits */
	DSPPARAM_FREQ        = 0x32,   /* grid frequency limits */
	DSPPARAM_POWER_LIMIT = 0x34,
	DSPPARAM_OVERFREQ    = 0x35,
	DSPPARAM_REACTIVE    = 0x36,
	DSPPARAM_INSULATION  = 0x38,
	DSPPARAM_BATTERY     = 0x3B
};
/* the tables of 64 bytes; the others have 32 */
#define DSPPARAM_IS_LONG(id) \
	((id) == 0x3A || (id) == DSPPARAM_REACTIVE || (id) == DSPPARAM_BATTERY || (id) == 0x37)

/* The frames. Request: 55 AA, address, length, day, command, data, sum16. Answer: address, length,
 * command, data, sum16; the length counts the bytes between itself and the sum. */
enum {
	DSPLINK_HEAD_0       = 0x55,
	DSPLINK_HEAD_1       = 0xAA,
	DSPLINK_ADDRESS      = 1,
	DSPLINK_ACK          = 0x55,   /* answer to a write; hello: the link is up */
	DSPLINK_REFUSED      = 0x66,   /* hello only */
	DSPLINK_FRAME_EXTRA  = 4,      /* an answer is this much longer than its length byte */
	DSPLINK_HELLO_LEN    = 0x2B,   /* length byte of the answers */
	DSPLINK_EXCHANGE_LEN = 0x86,
	DSPPARAM_SIZE        = 32,     /* data bytes of a parameter table */
	DSPPARAM_SIZE_LONG   = 64,     /* DSPPARAM_IS_LONG */
	/* results of the request functions: 0 ok, 1 .. = tries so far (call again) */
	DSPLINK_MAX_ERRS     = 3,
	DSPLINK_FAILED       = 0xFF
};

/* DSP updates: Intel HEX records */
enum {
	DSPUPG_START_ADDR  = 0x3E8000,   /* flash of the DSPs */
	DSPUPG_DATA_BYTES  = 32,         /* a data record: 16 words */

	HEXREC_DATA        = 0,          /* record types */
	HEXREC_EOF         = 1,
	HEXREC_EXT_ADDR    = 4,

	DSPUPG_MODE_DATA   = 0,          /* DspUpg_SendHex: mode */
	DSPUPG_MODE_FINISH = 1,          /* send the end record */
	DSPUPG_MODE_START  = 2,

	DSPUPG_ST_DATA     = 0,          /* g_dspUpgState */
	DSPUPG_ST_SEND_EOF = 1,
	DSPUPG_ST_EOF_SENT = 2
};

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
uint8_t ILink_SetPowerFactorLocked(uint8_t *x);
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
uint8_t ILink_SetPowerFactor(uint8_t *data);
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
enum { DSPPARAM39_TEST_MODE = 0x80 };   /* .b[0]: the factory test mode (docs/wifi-interface.md) */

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
extern uint8_t g_ilinkCountryDefaultsErrs, g_ilinkClearEnergyErrs, g_ilinkSetRemoteSwitchErrs, g_ilinkSetPowerLimitPctErrs, g_ilinkSetPowerFactorErrs,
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
