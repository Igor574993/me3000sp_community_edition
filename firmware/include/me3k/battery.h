/* include/me3k/battery.h - battery: BMS on CAN and RS485 (UART2), battery types and settings, battery update.
 * The prototypes of the functions defined in the files named below, with the types of their
 * definitions. Each C file includes the headers of the functions it defines, so the compiler
 * checks prototype and definition. A new function gets its prototype here, not an extern
 * declaration in the C files that call it. At the end: the global data of the subsystem with
 * plain C types, by address (most of it has no C definition: the build places it at its
 * address in the original image, config/symbols.txt). */
#ifndef ME3K_BATTERY_H
#define ME3K_BATTERY_H

#include <stdint.h>
#include "me3k/hw.h"
#include "me3k/fs.h"

/* Constants only (me3k_enums.h says why): the variables keep their types.
 * Frames of the battery on CAN2 with 11-bit identifiers (the number is in the name). Which type sends
 * which, and the layouts: docs/battery_types.md, docs/pylontech-can.md. The bits and some bytes of a
 * frame differ from battery type to battery type. */
enum {
	BMSCAN_305_KEEPALIVE   = 0x305,   /* from the inverter: 8 zero bytes; with 00..07 the link test */
	BMSCAN_307_INVERTER_ID = 0x307,   /* from the inverter: who it is ("VIC") */
	BMSCAN_30F_PERMISSIONS = 0x30F,   /* Sofar protocol: charging / discharging allowed */
	BMSCAN_351_LIMITS      = 0x351,   /* charge voltage, charge / discharge current limits */
	BMSCAN_355_SOC         = 0x355,   /* SOC, SOH */
	BMSCAN_356_MEASURED    = 0x356,   /* voltage, current, temperature */
	BMSCAN_359_STATUS      = 0x359,   /* number of modules, with the protection bits or (type 0) the version */
	BMSCAN_35A_ALARMS      = 0x35A,
	BMSCAN_35C_REQUESTS    = 0x35C,   /* PYL35C_* */
	BMSCAN_35E_NAME        = 0x35E,   /* manufacturer */
	BMSCAN_35F_CAPACITY    = 0x35F,
	BMSCAN_370_TEMP        = 0x370,   /* Dowell */
	BMSCAN_71C_LG          = 0x71C    /* only LG sends it; its capacity */
};
/* the 29-bit frames of an Alpha.ESS battery (BmsCan_RxType3) */
enum {
	ALPHACAN_LIMITS   = 0x0CF100C0,   /* permissions, power limits */
	ALPHACAN_TEMP     = 0x181F17F3,
	ALPHACAN_MEASURED = 0x18F212F3,   /* SOC, voltage, current */
	ALPHACAN_ALARMS   = 0x18F214F3
};
/* frame 0x35C byte 0: what the battery allows and asks for */
enum {
	PYL35C_CHG_EN    = 0x80,   /* charge enabled */
	PYL35C_DIS_EN    = 0x40,   /* discharge enabled */
	PYL35C_FORCE1    = 0x20,   /* force charge I */
	PYL35C_FORCE2    = 0x10,   /* force charge II */
	PYL35C_FULL      = 0x08,   /* full charge request */
	PYL35C_FORCE_ANY = PYL35C_FORCE1 | PYL35C_FORCE2,
	PYL35C_REQUESTS  = PYL35C_FORCE1 | PYL35C_FORCE2 | PYL35C_FULL
};
/* what the receivers accept from a battery, 0.1 V: a frame 0x351 with a voltage outside VALID is
 * ignored (battery type 5: not checked, only cut to the ranges), the others are the ranges its values are cut to */
enum {
	BMS_V_VALID_MIN = 300,
	BMS_V_VALID_MAX = 620,
	BMS_CHGV_MIN    = 460,   /* max charge voltage */
	BMS_CHGV_MAX    = 589,
	BMS_DISV_MIN    = 450,   /* min discharge voltage; also when the frame has none */
	BMS_DISV_MAX    = 520,
	BMS_OVP_MARGIN  = 10,    /* over-voltage protection: this far above the max charge voltage */
	BMS_OVP_MIN     = 470,
	BMS_OVP_MAX     = 593
};
enum {
	BMS_LIMIT_STEP     = 1000,   /* Bms_SetCurrentLimits: change per call, 0.01 A */
	BMS_CAN_MAX_FRAMES = 10,     /* g_bmsCanFrameCnt: above it the receive interrupt goes off until the next round */
	BMS_PERM_HOLD_MINUTES = 10      /* g_bmsType0Hold: how long the permissions of a 0x30F are kept */
};
/* Sofar battery with modules (BatCan_PollStep, SofarCan_RxCluster): the requests, g_batCanReqId */
enum {
	SOFARCAN_REQ_MODULE  = 0x605,    /* a module's record, g_batModules */
	SOFARCAN_REQ_SUBREC  = 0x705,    /* one of its 5 sub records, g_sofarFn63Recs */
	SOFARCAN_MODULE_ALL  = 0xFFFF,   /* g_batCanRx605Mask: all 16 frames of the answer are in */
	SOFARCAN_SUBREC_ALL  = 0x7FFF,   /* g_batCanRx705Mask: all 15 */
	SOFARCAN_MODULES_MAX = 8,
	SOFARCAN_SUBRECS     = 5
};
/* Battery firmware update (bat_upg.c, batupg_cmd.c): the command in the 29-bit identifier, g_batUpgState.id.f.cmd */
enum {
	BATUPG_CMD_START   = 0x7FB,   /* last block number, block size */
	BATUPG_CMD_BLOCK   = 0x7FC,   /* announces a block: number, size, CRC */
	BATUPG_CMD_DATA    = 0x7FD,   /* 8 bytes of the block */
	BATUPG_CMD_MISSING = 0x7FE,   /* asks a module for the blocks it has not got */
	BATUPG_CMD_FINISH  = 0x7FF
};
enum {
	BATUPG_NODE_ALL    = 0x1F,    /* id.f.b8: every module; else its number from 1 */
	BATUPG_BLOCK_SIZE  = 0x400,
	BATUPG_BUF_DATA    = 0x40     /* where the block's data starts in g_batUpgState.buf */
};
/* g_batUpgState.state */
enum {
	BATUPG_IDLE     = 0,
	BATUPG_WAITING  = 1,   /* a command was sent */
	BATUPG_ANSWERED = 2
};
/* the image, first argument of BatUpg_SendCmd7FF */
enum {
	BATUPG_IMG_APP  = 0,
	BATUPG_IMG_CORE = 1
};
/* results of BatUpg_FlashApp / BatUpg_FlashCore, 0 = done */
enum {
	BATUPG_ERR_NO_FILE = 1,
	BATUPG_ERR_NAME    = 2,
	BATUPG_ERR_OPEN    = 3,
	BATUPG_ERR_STAT    = 4,
	BATUPG_ERR_EMPTY   = 5,
	BATUPG_ERR_START   = 6,   /* start refused */
	BATUPG_ERR_MISSING = 7,   /* a module still misses blocks, or does not answer */
	BATUPG_ERR_FINISH  = 8,   /* finish refused */
	BATUPG_ERR_VERSION = 1    /* BatUpg_FlashCore, after the update: a module reports another version */
};

/* ---- src/app/bat_can_cmd.c ---- */
void BatCan_SendBurst(uint8_t a, uint8_t b, uint32_t id);
/* one CAN2 frame 0x606 { a, FF FF FF, FF FF FF FF }, then wait up to 10 ticks */
void BatCan_Send606(uint8_t a);
/* BMS CAN polling, every second call: request block pos of the modules (0x605 per module, then 0x705 in ... */
void BatCan_PollStep(void);

/* ---- src/app/bat_dsp.c ---- */
uint8_t BatParams_FromDsp(uint8_t keep);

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
void AhChoice_Default(void);

/* ---- src/app/ee_load.c ---- */
/* the original saves the default with ModbusAddr_Save (copy-paste slip) */
void Bms26_Load(void);
void BatType_Load(void);
void AhChoice_Load(void);

/* ---- src/app/ee_misc.c ---- */
/* wait (2-unit steps) until the updater state g_batUpgState+0x848 becomes 2; 0 = it did, 1 = timeout */
uint8_t BatUpg_WaitAnswer(uint32_t tmo);
/* start the BMS firmware update unless the battery is in a state where it must not (both values < 1800, flag ... */
uint8_t BatUpg_Start(void);

/* ---- src/app/ee_save.c ---- */
void BatType_Save(void);
void AhChoice_Save(void);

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
void BatPctPair_Apply(void);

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
uint8_t Pylon_LinkTest(void);

/* ---- src/app/pylon_checksum.c ---- */
uint16_t Pylon_FrameChecksum(uint8_t *buf, uint16_t len);

/* ---- src/app/checks_defaults.c ---- */
/* 1 when one of the first three big-endian uint16_t values is above 1 */
uint8_t Words_AnyAbove1(const uint8_t *p);

/* ---- src/app/events_defaults.c ---- */
/* battery type 6 */
void BatType_Default(void);
/* (saves with ModbusAddr_Save: firmware slip, kept as found) */
void Bms26_Default(void);

/* ---- src/app/tick_timers.c ---- */
/* the same for the second port (g_uart0RxTimeout / g_uart0RxState) */
void Uart0_RxTimeoutTick(void);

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

/* ---- the battery CAN (CAN2): handlers and the Pylontech values ---- */
typedef void (*BmsCanRxFn)(CanMsg_t msg);
/* g_bmsOps: the BMS CAN operations of the battery type (BmsCan_InitOps) */
typedef struct {
	CanMsg_t txMsg;             /* +0x00 the frame sent to the battery */
	uint8_t testMode;           /* +0x14 != 0: CAN self-test, only the 0x305 test frame is checked */
	int (*poll)(void);          /* +0x18 BmsCan_Poll */
	int (*poll2)(void);         /* +0x1C BmsCan_Poll2 */
	BmsCanRxFn onRx;            /* +0x20 BmsCan_OnRx */
	BmsCanRxFn rx[7];           /* +0x24 per handler index (g_bmsCanRxIndex) */
} BmsOps_t;
/* g_pylonCan: what the Pylontech CAN frames carry */
typedef struct {
	union { uint16_t w[2]; uint8_t b[4]; } alarm; /* +0x00 0x359 bytes 0..3 (protection / alarm flags) */
	uint16_t chgVoltage;        /* +0x04 0x351, 0.1 V */
	uint16_t chgCurrent;        /* +0x06 0x351, 0.1 A */
	uint16_t dischgCurrent;     /* +0x08 0x351, 0.1 A */
	uint16_t dischgVoltage;     /* +0x0A 0.1 V */
	uint16_t soc;               /* +0x0C 0x355, % */
	uint16_t soh;               /* +0x0E 0x355, % */
	uint16_t voltage;           /* +0x10 0x356, 0.01 V */
	int16_t current;            /* +0x12 0x356, 0.1 A */
	uint16_t temp;              /* +0x14 0x356, 0.1 deg C */
} PylonCan_t;
extern BmsOps_t g_bmsOps;    /* 0x2007F588 */
extern PylonCan_t g_pylonCan; /* 0x2007F570 */

/* g_pylonBatt: one Pylontech module (RS485) */
typedef struct {
	int16_t unk0;                   /* +0x00 */
	int16_t unk2;                   /* +0x02 */
	uint16_t chgCurLimit;           /* +0x04 0.1 A */
	uint16_t dischgCurLimit;        /* +0x06 0.1 A, stored positive */
	int16_t unk8;                   /* +0x08 */
	uint16_t soc;                   /* +0x0A % */
	uint16_t capacityAh;            /* +0x0C */
	uint16_t unkE;                  /* +0x0E */
	uint8_t failCount;              /* +0x10 dropped from the totals at 6 */
} PylonBatt_t;

/* k_batTypes: a battery type's defaults (copied whole to the settings from +0x02) and its code */
typedef union {
	char s[36];
	struct { uint8_t b0[0x22]; uint16_t code; };   /* +0x22 the type's code */
} BatTypeEntry_t;
/* g_canTestFrame: the CAN self-test frame (ID 0x305, data 00..07) */
typedef struct { uint32_t id; uint8_t data[8]; } CanTestFrame_t;
/* g_batModules: what a battery module reports (Sofar CAN, 100 bytes) */
typedef struct {
	union { uint32_t v00; struct { uint8_t id; uint8_t pad1[3]; }; };
	uint32_t v04;                   /* +0x04 */
	int16_t w08;                    /* +0x08 */
	uint8_t name[20];               /* +0x0A */
	uint16_t likely_cellV[16];      /* +0x1E 16 unsigned words: the cell voltages */
	uint16_t w3e, w40;              /* +0x3E */
	int16_t likely_temp[4];         /* +0x42 4 signed words: the temperature sensors */
	int16_t w4a, w4c;               /* +0x4A */
	uint16_t w4e, w50, w52;         /* +0x4E */
	uint8_t b54, b55, b56, b57, b58, b59, b5a;
	uint8_t ver[4];                 /* +0x5B software version */
	uint8_t pad5f[5];
} BatModuleRec_t;
/* g_sofarFn63Recs: the same values per cluster and module (Sofar Modbus function 0x63, 92 bytes).
 * The Sofar battery protocol is not documented: the inverter only relays these records, and the
 * members without a name are named after their offsets. */
typedef struct {
	union { uint32_t v00; struct { uint8_t id; uint8_t pad1[3]; }; };
	uint32_t v04;
	int16_t w08;
	uint8_t name[20];
	uint16_t likely_cellV[16];      /* +0x1E as in BatModuleRec_t */
	uint16_t w3e, w40;
	int16_t likely_temp[4];         /* +0x42 */
	int16_t w4a, w4c;
	uint16_t w4e, w50, w52;
	uint8_t b54, b55, b56, b57, b58;
	uint8_t pad59[3];
} BatClusterRec_t;
/* g_batUpgStatus / g_batUpgState: the BMS firmware update */
typedef struct {
	uint16_t state;                 /* g_batUpgState.b849 */
	uint16_t valueLo, valueHi;      /* BatUpg_SetStatus's value */
	uint16_t w6, w8;
	uint16_t wA;                    /* the module count, then BatUpg_SetVersionWord */
	uint16_t wC;
} BatUpgStatus_t;
typedef union {
	uint32_t w;
	struct { uint32_t b0 : 5; uint32_t b5 : 3; uint32_t b8 : 5; uint32_t b13 : 3; uint32_t cmd : 11; uint32_t b27 : 2; uint32_t b29 : 3; } f;
} BatUpgId_t;
/* the "missing blocks" request and its answer (frame 0x7FE): bytes 0, 1, 2..3, then the group of
 * 24 blocks and the bit mask of the blocks of that group still missing (BitMask_PopLowest) */
typedef struct { uint8_t a, b; uint16_t c; uint8_t group; uint8_t pad[3]; uint32_t missing; } BatUpgMissing_t;
typedef struct {
	uint16_t w0;                    /* +0x000 */
	uint16_t blocks;                /* +0x002 */
	uint16_t block;                 /* +0x004 */
	uint16_t blockSize;             /* +0x006 */
	uint8_t buf[0x840];             /* +0x008 */
	uint8_t state;                  /* +0x848 */
	uint8_t b849;                   /* +0x849 */
	uint8_t verCheck;               /* +0x84A */
	uint8_t modules;                /* +0x84B */
	uint8_t b84c[4];
	BatUpgMissing_t *answer;        /* +0x850 where the answer to 0x7FE goes (= buf) */
	uint8_t b854[4];
	uint8_t b858;                   /* +0x858 */
	uint8_t b859[3];
	BatUpgId_t id;                  /* +0x85C */
	uint16_t x860;                  /* +0x860 */
} BatUpgState_t;

/* g_bmsCanPollCfg: the frames each battery type polls with */
typedef struct {
	const CanTestFrame_t *frames;
	uint8_t count;
	uint8_t format;                 /* 0 = 11-bit ID, 1 = 29-bit ID */
	uint16_t timeout;               /* OS ticks to wait after each frame */
} BmsCanPollCfg_t;
uint8_t BatUpg_SendBlock(FIL_t *f);
void BatUpg_RxMsg(CanMsg_t msg);
void SofarCan_RxCluster(BmsCanMsg_t m);
void BmsCan_OnRx(BmsCanMsg_t msg);
void BmsCan_RxPylon(BmsCanMsg_t msg);
void BmsCan_RxType0(BmsCanMsg_t m);
void BmsCan_RxType3(BmsCanMsg_t m);
void BmsCan_RxType4(BmsCanMsg_t m);
void BmsCan_RxType5(BmsCanMsg_t m);
void BmsCan_RxType6(BmsCanMsg_t m);

/* ---- data (RAM / flash addresses and notes from config/symbols.txt) ---- */
/* "2.1.003" (compared with the BMS) followed by __DATE__ */
extern const char k_bmsCompatVersion[];   /* 0x59DE5 */
/* "GTX5000S_APP*.bin" */
extern const char k_bmsAppPattern[];   /* 0x62DE6 */
/* "GTX5000S_CORE*.bin" */
extern const char k_bmsCorePattern[];   /* 0x62E0C */
extern const BatTypeEntry_t k_batTypes[7];   /* 0x62E8C the battery types */
/* uint16_t[7]: battery type -> index into g_bmsOps handlers +0x24; battery type -> rx[] index, 0xFFFF =
 * none */
extern const uint16_t g_bmsCanRxIndex[7];   /* 0x63314 */
extern const CanTestFrame_t g_canTestFrame[1];   /* 0x6333C the CAN self-test frame */
extern const BmsCanPollCfg_t g_bmsCanPollCfg[7];   /* 0x6336C the poll frames per battery type */
/* passes without a valid BMS reply; fault at the threshold (60, or 10 for types 2/6) */
extern uint8_t g_bmsFailCnt;   /* 0x100003FF */
extern uint8_t g_batCanWakeOther1;   /* 0x10000400 another reason to send the 0x606 frames; never set in V3.60 */
extern uint8_t g_batCanWakeAmass;   /* 0x10000401 an Amass battery was recognised: send the 0x606 frames to modules 1..3 */
/* set at the end of Uart2_Setup */
extern uint8_t g_uart2Ready;   /* 0x10000404 */
/* set when 0x35E "PYLON" seen (suppresses 0x35A -> type 4) */
extern uint8_t g_pylonNameSeen;   /* 0x10000405 */
/* capacity change pending on the internal link */
extern uint8_t g_bmsCapChangePending;   /* 0x10000406 */
/* battery type change request */
extern uint8_t g_batTypeChangeReq;   /* 0x10000407 */
/* requested battery type (uint16_t) */
extern uint16_t g_batTypeRequested;   /* 0x10000408 */
extern char g_bmsMfrName[9];   /* 0x1000040A manufacturer name from CAN frame 0x35E (8 characters and a 0) */
/* sub index of the CAN poll burst */
extern uint8_t g_batCanSubIdx;   /* 0x10000414 */
/* CAN request id of the poll burst (0x605 / 0x705) */
extern uint16_t g_batCanReqId;   /* 0x10000416 */
/* battery module being polled on CAN */
extern uint8_t g_batCanModule;   /* 0x10000418 */
extern uint16_t g_batCanRx605Mask;   /* 0x1000041A Sofar cluster CAN: one bit per frame 0x670..0x6D1 received for the 0x605 request */
extern uint16_t g_batCanRx705Mask;   /* 0x1000041C the same for the frames 0x770..0x7C0 of the 0x705 request */
/* likely: set for GTX ("GT") batteries (Update(BAT) menu) */
extern uint8_t g_batUpgradeAvail;   /* 0x1000041E */
/* BMS update running */
extern uint8_t g_bmsUpdateRunning;   /* 0x1000041F */
/* BMS update running */
extern uint8_t g_bmsUpdateStarted;   /* 0x10000420 */
/* battery model code (0x18 = 56 Ah modules) */
extern uint8_t g_bmsType3Mode;   /* 0x10000423 */
extern uint16_t g_batCanPollCnt;   /* 0x10000426 */
/* CAN poll index */
extern uint16_t g_batCanPollIdx;   /* 0x10000428 */
extern uint8_t g_batCanWakeOther2;   /* 0x1000042A another reason to send the 0x606 frames; never set in V3.60 */
/* CAN poll group */
extern uint8_t g_batCanPollGroup;   /* 0x1000042B */
extern uint8_t g_batCanRetries;   /* 0x1000042C Sofar cluster CAN: requests repeated for the same block (3: start again) */
/* second flag set for the BMS events (Event_Raise) */
extern uint16_t g_bmsAlarmMask[5];   /* 0x100015EC */
extern BatUpgStatus_t g_batUpgStatus;   /* 0x10005462 BMS updater status words */
extern BatUpgState_t g_batUpgState;   /* 0x10005474 BMS firmware updater state */
/* likely: cleared by every valid Pylontech reply */
extern uint8_t g_bmsCommLost;   /* 0x2007C150 */
extern uint8_t g_bmsType0Answered;   /* 0x2007C151 a valid type 0 (Sofar) BMS frame was received: the 0x606 frames may be sent */
/* minutes left before g_bms.x1a is cleared (set to 10 by BMS type 0 / 4 frames) */
extern uint8_t g_bmsType0Hold;   /* 0x2007C15E */
/* BMS CAN frame counter (> 10 -> restart CAN2); frames this second */
extern uint8_t g_bmsCanFrameCnt;   /* 0x2007C162 */
/* set once the BMS CAN (CAN2) has been started (CAN_IRQCmd(LPC_CAN2, 0, 1)) */
extern uint8_t g_canStarted;   /* 0x2007C163 */
/* 0..7: even = 0x42, odd = 0x92, battery = step >> 1 (max 4 modules) */
extern uint8_t g_pylonPollStep;   /* 0x2007C1BA */
/* module index of the current Pylontech request (= step / 2) */
extern uint8_t g_pylonBattIdx;   /* 0x2007C1BB */
/* battery type 1: 1 = use the CAN driver (g_bmsOps.poll), 0 = poll Pylontech RS485 */
extern uint8_t g_bmsUseCan;   /* 0x2007C1BE */
/* set on the pass where g_bmsUseCan was toggled (auto-detect CAN vs RS485) */
extern uint8_t g_bmsToggled;   /* 0x2007C1BF */
/* uint32_t, incremented on every CAN interrupt */
extern uint32_t g_canIrqCount;   /* 0x2007C1D0 */
extern uint32_t g_canErrCount;   /* 0x2007C1D4 CAN2 error count (SR.ES); the controller is reset after bus errors */
/* active charge current limit, 0.01 A (ramped 10 A per round, capped at g_bms.maxChgCurrent) */
extern uint16_t g_bmsChgLimitActive;   /* 0x2007C1E8 */
/* active discharge current limit, 0.01 A */
extern uint16_t g_bmsDischgLimitActive;   /* 0x2007C1EA */
/* BMS version byte at the update start */
extern uint8_t g_batUpgBmsVer;   /* 0x2007C360 */
/* BMS update file size */
extern uint32_t g_bmsFileSize;   /* 0x2007C364 */
/* BMS update progress (%) */
extern uint8_t g_bmsUpdatePct;   /* 0x2007C368 */
extern uint8_t g_bmsUpdModule;   /* 0x2007C36B */
/* BMS update progress last shown */
extern uint8_t g_bmsUpdatePctShown;   /* 0x2007C36D */
/* version from the BMS file name; version of the found APP file: [0] letter, [1..3] BCD */
extern uint8_t g_bmsFileVersion[4];   /* 0x2007C36E */
/* AZZURRO battery names [type][language] */
extern const char *g_batNamesAzzurro[][2];   /* 0x2007C3D0 */
/* default battery names [type][language] */
extern const char *g_batNamesDefault[][2];   /* 0x2007C408 */
/* Trina battery names [type][language] */
extern const char *g_batNamesTrina[][2];   /* 0x2007C440 */
/* decoded reply: [0]'~' [1]VER [2]ADR [3]CID1 [4]RTN [5..6]LEN [7..]INFO */
extern uint8_t g_pylonRx[];   /* 0x2007F308 */
/* raw request fields: 7E 20 ADR 46 CID2 E0 02 ADR CHKhi CHKlo 0D */
extern uint8_t g_pylonTx[];   /* 0x2007F39E */
/* ASCII frame buffer (TX, then RX) */
extern uint8_t g_pylonAscii[];   /* 0x2007F3DE */
extern PylonBatt_t g_pylonBatt[8];   /* 0x2007F4E0 the Pylontech modules (RS485) */
extern BatModuleRec_t g_batModules[SOFARCAN_MODULES_MAX];   /* 0x2007F5C8 the battery modules (up to 8), 100 bytes each; CE_MODIFIED: was declared [6], used up to [8] (the RAM to 0x2007F8E8 holds 8) */
extern BatClusterRec_t g_sofarFn63Recs[SOFARCAN_MODULES_MAX][SOFARCAN_SUBRECS];   /* 0x2007F8E8 Sofar function 0x63: [8][5] records of 92 bytes; CE_MODIFIED: was [6][5] (the RAM to 0x20080748 holds 8) */

#endif
