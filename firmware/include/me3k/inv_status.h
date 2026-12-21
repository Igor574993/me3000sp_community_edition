/* include/me3k/inv_status.h - g_invStatus (RAM 0x100014D6, 0x66 bytes): the inverter's state as the
 * DSPs report it (ILink_Exchange copies most words from the Modbus info registers g_mbInfoRegs,
 * register 0x200 + n at g_mbInfoRegs[n]) and the fault bits of the ARM board. Registers:
 * docs/rs485-modbus.md. Every member, who sets and who reads it: docs/inv_status.md.
 *
 * A word whose bits are used is a union of .w and its bits (g_invStatus.armFaults.sdFault); .byte
 * is its low byte. Words of unknown use are xNN, unused gaps rNN (NN = offset).
 * tools/stateflags.py checks this declaration against docs/inv_status.md. */
#ifndef ME3K_INV_STATUS_H
#define ME3K_INV_STATUS_H

#include <stdint.h>

typedef struct {
	uint16_t state;                 /* +0x00 reg 0x200 running state (INVSTATE_*) */
	union {                         /* +0x02 reg 0x201 fault list 1 */
		uint16_t w;
		struct {
			uint8_t f0 : 1;
			uint8_t f1 : 1;
			uint8_t f2 : 1;         /* f2, f3: with the grid voltage below 50 V the frequency */
			uint8_t f3 : 1;         /* reads 0 (ILink_Exchange) */
			uint8_t f4 : 1;
			uint8_t f5 : 1;
			uint8_t f6 : 1;
			uint8_t f7 : 1;
			uint8_t hi;
		};
	} fault1;
	uint16_t fault2;                /* +0x04 reg 0x202 fault list 2 */
	uint16_t fault3;                /* +0x06 reg 0x203 */
	uint16_t fault4;                /* +0x08 reg 0x204 */
	uint16_t fault5;                /* +0x0A reg 0x205 */
	int16_t x0c;                    /* +0x0C x0c, x10 < 1800 (with fault1.f1 and gridV <= 500): */
	uint16_t x0e;                   /* +0x0E    no battery update (BatUpg_Start) */
	int16_t x10;                    /* +0x10 */
	uint8_t r12[6];                 /* +0x12 */
	int16_t gridPower;              /* +0x18 reg 0x212 feed in / out power, + = export; W here (the register: 0.01 kW) */
	uint8_t r1a[2];                 /* +0x1A */
	uint16_t gridFreq;              /* +0x1C reg 0x20C grid frequency, 0.01 Hz */
	uint16_t gridV;                 /* +0x1E reg 0x206 grid voltage, 0.1 V */
	uint16_t gridI;                 /* +0x20 reg 0x207 grid current, 0.01 A */
	uint16_t gridBV;                /* +0x22 reg 0x208..0x20B grid B / C voltage and current */
	uint16_t gridBI;                /* +0x24 */
	uint16_t gridCV;                /* +0x26 */
	uint16_t gridCI;                /* +0x28 */
	uint8_t r2a[8];                 /* +0x2A */
	uint16_t pvToday;               /* +0x32 PV energy today from the DSPs, 0.01 kWh */
	uint8_t r34[2];                 /* +0x34 */
	int16_t battTempC;              /* +0x36 reg 0x211 battery temperature, 1 C */
	uint16_t innerTempC;            /* +0x38 reg 0x238 inner temperature, 1 C */
	uint8_t r3a[6];                 /* +0x3A */
	uint16_t wait;                  /* +0x40 reg 0x22A countdown (reconnect wait) */
	union {                         /* +0x42 reg 0x22B alert message */
		uint16_t w;
		uint8_t byte;
		struct {
			uint8_t f0 : 1;
			uint8_t f1 : 1;
			uint8_t f2 : 1;
			uint8_t f3 : 1;
			uint8_t f4 : 1;
			uint8_t f5 : 1;
			uint8_t chargeBlocked : 1;    /* the DSPs refuse to charge */
			uint8_t dischargeBlocked : 1; /* the DSPs refuse to discharge */
			uint8_t hi;
		};
	} alerts;
	uint8_t b44;                    /* +0x44 sent to the DSPs by ILink_Hello */
	uint8_t b45;                    /* +0x45 */
	union {                         /* +0x46 reg 0x242 faults of the ARM board (IDs 91..106) */
		uint16_t w;
		uint8_t byte;
		struct {
			uint8_t f0 : 1;
			uint8_t f1 : 1;
			uint8_t f2 : 1;
			uint8_t versionMismatch : 1; /* ID 94: the DSPs' software versions differ */
			uint8_t eepromFault : 1;     /* ID 95: EEPROM blank or not working */
			uint8_t rtcFault : 1;        /* ID 96: the clock chip read failed */
			uint8_t bmsCommFault : 1;    /* the BMS does not answer (ID 97 in Sofar's list) */
			uint8_t sdFault : 1;         /* ID 98: SD card fault */
			uint8_t f8 : 1;
			uint8_t uart0Silent : 1;     /* Wi-Fi module test (DSP parameter 0x39 bit 7): no byte from UART0 for 200 polls */
			uint8_t f10 : 1;
			uint8_t meterLost : 1;       /* the external energy meter does not answer */
			uint8_t f12 : 1;
			uint8_t f13 : 1;
			uint8_t f14 : 1;
			uint8_t f15 : 1;
		};
	} armFaults;
	uint8_t r48[8];                 /* +0x48 */
	int16_t battI;                  /* +0x50 reg 0x20F battery current, + = charge, 0.01 A */
	uint16_t todayB;                /* +0x52 the DSPs' second energy-today counter */
	uint16_t todayC;                /* +0x54 the third */
	uint16_t battV;                 /* +0x56 reg 0x20E battery voltage, 0.1 V (the register: 0.01 V) */
	uint16_t soc;                   /* +0x58 reg 0x210 battery SOC, 1 % */
	int16_t pvPower;                /* +0x5A reg 0x215 generation power; W here (the register: 0.01 kW, sign removed) */
	int16_t invPower;               /* +0x5C reg 0x214 inverter AC power (what goes to / comes from the battery); W here (the register: 0.01 kW) */
	int16_t loadPower;              /* +0x5E reg 0x213 load power; W here (the register: 0.01 kW) */
	uint16_t battCycles;            /* +0x60 reg 0x22C battery cycle count */
	uint8_t r62[4];                 /* +0x62 */
} InvStatus_t;

/* the bits of alerts.byte for whole-byte tests */
enum {
	INVALERT_OVERTEMP_DERATING = 0x01,   /* ID 81 */
	INVALERT_OVERFREQ_DERATING = 0x02,   /* ID 82 */
	INVALERT_REMOTE_DERATING   = 0x04,   /* ID 83 */
	INVALERT_REMOTE_OFF        = 0x08,   /* ID 84 */
	INVALERT_CHG_BLOCKED = 0x40,   /* alerts.chargeBlocked */
	INVALERT_DIS_BLOCKED = 0x80    /* alerts.dischargeBlocked */
};

extern InvStatus_t g_invStatus;   /* 0x100014D6 */

/* Store a register word into a signed member as it comes (ILink_Exchange, InfoRegs_LoadStartValues):
 * the value is the same; the files were built with these members unsigned, and with a signed
 * member GCC loads the register with ldrsh instead of ldrh. */
/* The bits of armFaults.w (Modbus register 0x242) as masks, for code that reads the whole word:
 * g_invStatus.armFaults.w & ARMFAULT_SD. The same bits as the members of the union above. */
enum {
	ARMFAULT_VERSION_MISMATCH = 0x0008,     /* ID 94: the DSPs' software versions differ */
	ARMFAULT_EEPROM           = 0x0010,     /* ID 95: EEPROM blank or not working */
	ARMFAULT_RTC              = 0x0020,     /* ID 96: the clock chip read failed */
	ARMFAULT_BMS_COMM         = 0x0040,     /* the BMS does not answer */
	ARMFAULT_SD               = 0x0080,     /* ID 98: no SD card, or it does not answer */
	ARMFAULT_UART0_SILENT     = 0x0200,     /* Wi-Fi module test (DSP parameter 0x39 bit 7): no byte from UART0 for 200 polls */
	ARMFAULT_METER_LOST       = 0x0800,     /* the external energy meter does not answer */
	ARMFAULT_NOT_SD_RTC       = 0xFF5F      /* mask: every bit but SD and RTC */
};

#define INV_SET_WORD(member, value)   (*(uint16_t *)&g_invStatus.member = (value))

#endif
