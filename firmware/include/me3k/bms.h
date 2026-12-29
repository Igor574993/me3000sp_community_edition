/* include/me3k/bms.h - g_bms (RAM 0x2007F49C, 0x44 bytes): the battery settings (+0x00..+0x19, the
 * "Battery Parameter" menu; g_batteryTypeSetting is the edited copy) and the values the BMS reports
 * (+0x1A..). Every member, who sets and who reads it: docs/bms.md.
 *
 * .h[] is the whole block as words (Modbus and the setup wizard index it). A word that is also
 * read as a byte or by bits is a union of .w, .byte (its low byte) and the bits. Words of unknown
 * use are xNN, bytes bNN (NN = offset). tools/stateflags.py checks this declaration against
 * docs/bms.md. */
#ifndef ME3K_BMS_H
#define ME3K_BMS_H

#include <stdint.h>

typedef union {
	uint16_t h[0x22];                       /* the block as words */
	struct {
		uint16_t type;                      /* +0x00 battery type (BATTYPE_*) */
		uint16_t capacity;                  /* +0x02 capacity, Ah */
		uint16_t x04;                       /* +0x04 */
		uint16_t maxChargeV;                /* +0x06 max charge voltage, 0.1 V */
		uint16_t maxChargeA;                /* +0x08 max charge current, 0.01 A */
		uint16_t overVProt;                 /* +0x0A over-voltage protection, 0.1 V */
		uint16_t minDischargeV;             /* +0x0C min discharge voltage, 0.1 V */
		uint16_t maxDischargeA;             /* +0x0E max discharge current, 0.01 A */
		uint16_t lowVProt;                  /* +0x10 low-voltage protection, 0.1 V */
		uint16_t depthOffGrid;              /* +0x12 discharge depth off-grid, % */
		uint16_t depthOnGrid;               /* +0x14 discharge depth on-grid, % */
		uint16_t emptyV;                    /* +0x16 empty voltage, 0.01 V */
		uint16_t fullV;                     /* +0x18 full voltage, 0.01 V */
		union {                             /* +0x1A permissions from the BMS */
			uint16_t w;
			uint8_t byte;
			struct {
				uint8_t chgOk : 1;          /* 1: charge allowed */
				uint8_t disOk : 1;          /* 2: discharge allowed */
				uint8_t forceChg : 1;       /* 4: the BMS asks for a forced charge */
				uint8_t f3 : 1;
				uint8_t f4 : 1;
				uint8_t f5 : 1;
				uint8_t f6 : 1;
				uint8_t f7 : 1;
			};
		} perm;
		uint16_t bmsCapacity;               /* +0x1C capacity the BMS reports (or modules x module Ah) */
		uint16_t x1e;                       /* +0x1E */
		uint16_t x20;                       /* +0x20 */
		uint16_t cycles;                    /* +0x22 cycle count */
		uint16_t x24;                       /* +0x24 type code of the block read from / sent to the DSPs; 0 = neither yet */
		uint8_t b26;                        /* +0x26 EEPROM 0x30 (Bms26_Load) */
		uint8_t b27;                        /* +0x27 */
		uint16_t x28;                       /* +0x28 */
		union {                             /* +0x2A alarm and protection flags of the BMS */
			uint16_t w;
			struct {
				uint8_t a0 : 1;             /* a0..a7: +0x2A, protocol-specific (bmscan*.c) */
				uint8_t a1 : 1;
				uint8_t a2 : 1;
				uint8_t a3 : 1;
				uint8_t a4 : 1;
				uint8_t a5 : 1;
				uint8_t a6 : 1;
				uint8_t a7 : 1;
				uint8_t b0 : 1;             /* b0..b4: +0x2B, protocol-specific */
				uint8_t b1 : 1;
				uint8_t b2 : 1;
				uint8_t b3 : 1;
				uint8_t b4 : 1;
				uint8_t noCap : 1;          /* type 0 battery: no capacity reported yet */
				uint8_t noVer : 1;          /* ... no version reported yet */
				uint8_t newVer : 1;         /* ... a new version was reported */
			};
		} alarms;
		int16_t current;                    /* +0x2C battery current from the BMS, signed */
		uint16_t voltage;                   /* +0x2E battery voltage from the BMS */
		uint16_t soh;                       /* +0x30 state of health */
		int16_t tempC;                      /* +0x32 temperature from the BMS, 1 C (signed) */
		union {                             /* +0x34 PYLON-AH choice: module capacity 0 = 50, 1 = 74,
		                                     * 2 = 100 Ah (EEPROM 0x49); the battery brand menu keeps
		                                     * its selected line here */
			uint16_t w;
			uint8_t byte;
		} ahChoice;
		uint8_t modules;                    /* +0x36 number of battery modules */
		uint8_t b37;                        /* +0x37 */
		uint16_t ver;                       /* +0x38 BMS software version */
		uint16_t x3a;                       /* +0x3A */
		uint16_t x3c;                       /* +0x3C */
		uint16_t x3e;                       /* +0x3E */
		uint8_t b40;                        /* +0x40 */
		uint8_t b41;                        /* +0x41 */
		uint8_t b42;                        /* +0x42 */
		uint8_t b43;                        /* +0x43 */
	};
} Bms_t;

/* the bits of perm.byte (Sofar's code tests the whole byte) */
enum {
	BMSPERM_CHG_OK    = 0x01,   /* perm.chgOk */
	BMSPERM_DIS_OK    = 0x02,   /* perm.disOk */
	BMSPERM_FORCE_CHG = 0x04    /* perm.forceChg */
};

/* ahChoice: the size of a Pylontech module (menu PYLON-AH, its lines) */
enum {
	AHCHOICE_50AH  = 0,
	AHCHOICE_74AH  = 1,
	AHCHOICE_100AH = 2,
	AHCHOICE_LAST  = 2
};

extern Bms_t g_bms;   /* 0x2007F49C */

/* ---- data (RAM / flash addresses and notes from config/symbols.txt) ---- */
extern Bms_t g_batteryTypeSetting;   /* 0x10005120 the battery settings being edited (the Battery Parameter menu); Bat_ApplySettings copies them to g_bms */

#endif
