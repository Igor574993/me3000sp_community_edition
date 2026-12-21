/* include/me3k/eeprom.h - EEPROM access (I2C, bit-banged).
 * The prototypes of the functions defined in the files named below, with the types of their
 * definitions. Each C file includes the headers of the functions it defines, so the compiler
 * checks prototype and definition. A new function gets its prototype here, not an extern
 * declaration in the C files that call it. At the end: the global data of the subsystem with
 * plain C types, by address (most of it has no C definition: the build places it at its
 * address in the original image, config/symbols.txt). */
#ifndef ME3K_EEPROM_H
#define ME3K_EEPROM_H

#include <stdint.h>

/* EEPROM addresses; docs/eeprom_map.md has the whole map. Most slots have a copy at + EE_MIRROR.
 * Constants only (me3k_enums.h says why). */
enum {
	EE_MIRROR            = 0x4000,
	EE_SERIAL            = 0x0008,   /* 14 bytes */
	EE_VERSION           = 0x0016,
	EE_LANGUAGE          = 0x001A,
	EE_USER_PASSWORD     = 0x0023,
	EE_FC36              = 0x0027,   /* values of the Modbus functions of that number */
	EE_COUNTRY           = 0x0028,
	EE_MODBUS_ADDR       = 0x0029,
	EE_FC44              = 0x002A,
	EE_FC46              = 0x002B,
	EE_AUTOTEST_COUNT    = 0x002C,
	EE_FC47              = 0x002E,
	EE_BMS26             = 0x0030,   /* g_bms.b26 */
	EE_BAT_TYPE          = 0x0031,
	EE_WIZARD_DONE       = 0x0033,
	EE_EPS_MODE          = 0x0035,
	EE_COUNTRY_VALID     = 0x0037,
	EE_EPS_CHANGEOVER    = 0x0038,
	EE_LOGIC_IF          = 0x003A,
	EE_PF_TIME           = 0x003B,
	EE_QV_TIME           = 0x003D,
	EE_WORK_MODE         = 0x003E,
	EE_AH_CHOICE         = 0x0049,
	EE_CLOCK             = 0x0050,   /* BCD, 7 bytes */
	EE_DATE_STAMP        = 0x0057,   /* 7 bytes */
	EE_RUN_CLOCK         = 0x0065,
	EE_CHARGE_TIME       = 0x0069,
	EE_RUN_TIME          = 0x006D,
	EE_COUNTRY_UNLOCK    = 0x0071,
	EE_ENERGY_HOURLY     = 0x00A0,   /* 24 x 2 bytes */
	EE_ENERGY_DAILY      = 0x00D0,   /* 31 x 2 bytes */
	EE_ENERGY_MONTHLY    = 0x010E,   /* 12 x 4 bytes */
	EE_YEAR_INDEX        = 0x013E,   /* then 20 x 4 bytes */
	EE_PV_TOTAL          = 0x018F,   /* 32-bit counters (ee_u32.c), to EE_TOTAL_C_BASE */
	EE_PV_TOTAL_BASE     = 0x0193,
	EE_PV_TODAY_SAVED    = 0x0197,
	EE_TOTAL_B           = 0x019B,
	EE_TOTAL_B_BASE      = 0x019F,
	EE_TOTAL_C           = 0x01A3,
	EE_TOTAL_C_BASE      = 0x01A7,
	EE_EVENT_RING_HEAD   = 0x0650,
	EE_EVENT_RING        = 0x0651,   /* 1000 bytes */
	EE_WATCHED_COUNT     = 0x0B00,
	EE_WATCHED_CODES     = 0x0B01,   /* up to 100 bytes */
	EE_EVENT_LOG         = 0x1000,   /* 5 bytes of state, then the records */
	EE_CLRPROD_LOG       = 0x107D,   /* the same */
	EE_CLREVENTS_LOG     = 0x10BE,   /* the same */
	EE_TOU               = 0x1200,   /* 36 bytes a rule */
	EE_REFLUX_POWER      = 0x1301,
	EE_REFLUX_EN         = 0x1303,
	EE_HARD_REFLUX_POWER = 0x1304,
	EE_HARD_REFLUX_EN    = 0x1306,
	EE_METER_CTRL        = 0x1307,
	EE_DAILY_RESTART     = 0x130A,
	EE_CTPV_SCALE        = 0x130B,
	EE_PEAK_SHAVE        = 0x130D,
	EE_CT_DIRECTION      = 0x1311,
	EE_RS485_CFG         = 0x1380,   /* 12 bytes */
	EE_PASSIVE_104       = 0x1398,   /* the passive mode time-out */
	EE_FORCE_CHG_TIMERS  = 0x13A0,
	EE_CT_CALIB          = 0x13B1,
	EE_ENERGY_CALIB      = 0x13B3,
	EE_FORCE_CHG_EN      = 0x13BB,
	EE_FORCE_CHG_DUE     = 0x13BC,
	EE_PCC_FLAGS         = 0x13BD,   /* g_pccCfg, one field each */
	EE_PCC_DEVICE_TYPE   = 0x13BF,
	EE_PCC_EXPORT_LIMIT  = 0x13C0,
	EE_PCC_IMPORT_LIMIT  = 0x13C2,
	EE_PCC_LIMIT_TIME    = 0x13C4,
	EE_PCC_PROTECT_TIME  = 0x13C6,
	EE_PCC_49            = 0x13C8,
	EE_PCC_STATE         = 0x13C9,
	EE_PCC_RESET_COUNT   = 0x13CA,
	EE_PCC_0F            = 0x13CB,
	EE_PCC_01            = 0x13CC,
	EE_PCC_02            = 0x13CD,
	EE_PCC_TIME0         = 0x13CE,   /* 8 times of 6 bytes */
	EE_PCC_TIME1         = 0x13D4,
	EE_PCC_TIME2         = 0x13DA,
	EE_PCC_TIME3         = 0x13E0,
	EE_PCC_TIME4         = 0x13E6,
	EE_PCC_TIME5         = 0x13EC,
	EE_PCC_TIME6         = 0x13F2,
	EE_PCC_TIME7         = 0x13F8,
	EE_PCC_VALID         = 0x13FE,
	EE_ARM_UPDATE        = 0x2000,   /* g_armUpdateFlag */
	EE_TIMING            = 0x2010,   /* Timing Mode, 2 bytes a value */
	EE_FORCE_CHG_START   = 0x2020,
	EE_FORCE_CHG_END     = 0x2022,
	EE_ENERGY_STATS      = 0x2200,   /* g_energyStats, 40 bytes each */
	EE_SIGNATURE_A       = 0x3FF8,   /* 8 bytes, no mirror */
	EE_SIGNATURE_B       = 0x7FF0,   /* 8 bytes, no mirror */
	EE_MIN_SEC           = 0x7FFC,
	EE_MARKER            = 0x7FFE   /* 0xAA55, no mirror */
};

/* the records behind the state bytes above, and the ends of the rings (the first address behind
 * them; unsigned where the code compares unsigned) */
enum {
	EE_YEAR_RECS         = EE_YEAR_INDEX + 1,      /* 20 x 4 bytes */
	EE_EVENT_LOG_RECS    = EE_EVENT_LOG + 5,       /* 10 x 12 bytes */
	EE_CLRPROD_RECS      = EE_CLRPROD_LOG + 5,     /* 10 x 6 bytes */
	EE_CLREVENTS_RECS    = EE_CLREVENTS_LOG + 5,   /* 10 x 6 bytes */
	EE_EVENT_RING_END    = EE_EVENT_RING + 1000,
	EE_ENERGY_REC_SIZE   = 40,                     /* a record of EE_ENERGY_STATS */
	/* the EEPROM chip: I2C address bytes and page size */
	EECHIP_I2C_WRITE     = 0xA0,
	EECHIP_I2C_READ      = 0xA1,
	EECHIP_PAGE          = 64,
	EE_MARKER_VALUE      = 0xAA55                  /* at EE_MARKER */
};
#define EE_EVENT_LOG_END     0x107Du
#define EE_CLRPROD_LOG_END   0x10BEu
#define EE_CLREVENTS_LOG_END 0x10FFu
/* record r (ENERGYREC_*) of g_energyStats */
#define EE_ENERGY_REC(r)     (EE_ENERGY_STATS + (r) * EE_ENERGY_REC_SIZE)

/* ---- src/app/ee_u32.c ---- */
/* step the record ring index back and save it */
void EeRing_StepBack(void);

/* ---- src/app/eeprom.c ---- */
/* read len bytes from addr */
uint8_t Eeprom_ReadRaw(uint8_t *dst, uint16_t addr, uint16_t len);
/* read with 3 tries; 0 = ok */
uint8_t Eeprom_Read(void *dst, uint16_t addr, uint16_t len);
/* fill len bytes from addr with v, page by page */
uint8_t Eeprom_Fill(uint16_t addr, uint16_t len, uint8_t v);
/* write n bytes inside one page */
uint8_t Eeprom_WritePage(const uint8_t *src, uint16_t addr, uint8_t n);
/* check the EEPROM marker 0xAA55 at 0x7FFE (write it once); 1 = not working */
uint8_t Eeprom_CheckMarker(void);
/* write page by page and verify; up to 3 tries; 0 = ok */
uint8_t Eeprom_Write(const void *src, uint16_t addr, uint16_t len);
/* fill n bytes inside one page with v */
uint8_t Eeprom_FillPage(uint16_t addr, uint8_t n, uint8_t v);

/* ---- src/app/eeprom_verify.c ---- */
/* compare len bytes at addr with src; 1 = different or bus error */
int Eeprom_VerifyWrite(const uint8_t *src, uint16_t addr, uint16_t len);

/* ---- src/app/i2c_soft.c ---- */
/* ACK: SDA low, one SCL pulse */
void I2cEe_Ack(void);
/* read a byte, MSB first */
int I2cEe_ReadByte(void);
/* NACK: SDA high, one SCL pulse */
void I2cEe_Nack(void);
/* write a byte, MSB first, then clock the ACK bit (not checked: returns 0) */
int I2cEe_WriteByte(uint8_t b);
/* START: SDA falls while SCL is high */
void I2cEe_Start(void);
/* STOP: SDA rises while SCL is high */
void I2cEe_Stop(void);
/* STOP, delay, START */
void I2cEe_Restart(void);

/* ---- src/app/checks_defaults.c ---- */
/* 1 when the 8-byte signature at EEPROM addr is not "P0165195" */
uint8_t EeSig_Bad(uint16_t addr);
/* no valid signature in any of the three copies: write all defaults */
void EeSig_WriteDefaults(void);

/* ---- src/app/events_defaults.c ---- */
/* write the 8-byte firmware signature to its three copies */
void Eeprom_WriteFwStamp(void);

/* ---- data (RAM / flash addresses and notes from config/symbols.txt) ---- */
/* event name "unrecoverWRITEEEPROM" */
extern const char k_ev_unrecoverWRITEEEPROM[];   /* 0x62962 */
/* event name "unrecoverREADEEPROM" */
extern const char k_ev_unrecoverREADEEPROM[];   /* 0x62977 */

#endif
