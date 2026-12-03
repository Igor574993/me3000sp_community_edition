/* include/me3k/settings.h - persistent settings: load, save, defaults.
 * The prototypes of the functions defined in the files named below, with the types of their
 * definitions. Each C file includes the headers of the functions it defines, so the compiler
 * checks prototype and definition. A new function gets its prototype here, not an extern
 * declaration in the C files that call it. At the end: the global data of the subsystem with
 * plain C types, by address (most of it has no C definition: the build places it at its
 * address in the original image, config/symbols.txt). */
#ifndef ME3K_SETTINGS_H
#define ME3K_SETTINGS_H

#include <stdint.h>

/* ---- src/app/country.c ---- */
/* OK on the country code editor: hidden codes become 0x83 (refused) unless SN 0x5A; from the menu: save and ... */
void Country_ApplyCode(void);

/* ---- src/app/ee_default.c ---- */
void Ee_Default2A(void);
void Ee_Default2E(void);
void Ee33_DefaultAll(void);
void Ee_Default33(void);
void Ee_Default130A(void);
/* slip: wrong save */
void Ee_Default13A0(void);
void Ee_Default2B(void);
void Language_Default(void);
/* EEPROM 0x16 default "V100" */
void Ee16_Default(void);
void Ee16_Save(void);
void ProductSN_Save(void);
void UserPassword_Save(void);

/* ---- src/app/ee_load.c ---- */
void CountryCode_Load(void);
void Ee_Load2B(void);
void Language_Load(void);
void Ee_Load2A(void);
void Ee_Load33(void);
void Ee_Load130A(void);
void Ee_Load13BC(void);
void Ee_Load16(void);

/* ---- src/app/ee_misc.c ---- */
/* EEPROM 0x27 (mirror 0x4027): values 3.. other than 0xAA -> SofarFc36Value_Default */
void Ee27_Load(void);
/* user password, EEPROM 0x23 (mirror 0x4023), default k_defaultUserPassword */
void UserPassword_Load(void);
/* product serial number, EEPROM 0x08 (mirror 0x4008); 'T...' = Trina OEM variant */
void ProductSN_Load(void);
/* uint16_t at EEPROM 0x2E (mirror 0x402E): <= 500 or 0xAAAA (both unreadable -> 0xAAAA) */
void Ee_Load2E(void);
/* uint16_t at EEPROM 0x71 (mirror 0x4071); nonzero sets g_stateFlags +4 bit 4 */
void CountryUnlock_Load(void);

/* ---- src/app/ee_save.c ---- */
void Ee_Save13A0(void);
void CountryCode_Save(void);
void Ee_Save2A(void);
void Ee_Save2E(void);
void Ee_Save27(void);
void Ee_Save33(void);
void Ee_Save130A(void);
void Ee_Save13BC(void);
void Ee_Save2B(void);
void Language_Save(void);
void Ee_Save2C(void);
/* country code valid marker */
void CountryValid_Save(void);
void CountryValid_Save2(void);

/* ---- src/app/ee_u32.c ---- */
/* save g_energyTotalB to EEPROM 0x19B */
void Ee19B_Save(void);
/* load g_energyTotalB from EEPROM 0x19B (either copy) */
void Ee19B_Load(void);
/* load g_runTime6D from EEPROM 0x6D (either copy): byte 0 -> .f1, bytes 1..3 -> .f4 */
void Ee6D_Load(void);
/* save 4 bytes at the record address for 0x13F (both copies) */
void EeRec13F_Save(const uint8_t *p);
/* save the count g_fc38Len and its g_fc38Data bytes at 0xB00 */
void EeB00_Save(void);

/* ---- src/app/misc_small.c ---- */
/* checksum of the 16 bytes after g_eventLogState, saved at EEPROM 0x1000 */
void EeRec1684_Save(void);
/* read the 6-byte record idx (1-based) at EEPROM 0x10C3 + 6 (idx - 1) */
void EeRec10C3_Read(uint8_t idx, uint8_t *dst);
/* load the 7-byte BCD time stamp at EEPROM 0x57 (mirror 0x4057); both bad -> default */
void Ee57Stamp_Load(void);
/* 1 when the country-valid marker (EEPROM 0x37 / 0x4037) is 0xA5 */
uint8_t CountryValid_Load(void);

/* ---- src/app/rtc_clock.c ---- */
/* save g_countryUnlockMin (little endian) to EEPROM 0x71 */
void CountryUnlock_Save(void);

/* ---- src/app/settings_loadall.c ---- */
/* start-up: clear the state blocks, load every setting from the EEPROM (unless the EEPROM marker check ... */
void Settings_LoadAll(void);

/* ---- src/app/storage_load.c ---- */
void StorageCfg_Load(void);

/* ---- src/app/counters.c ---- */
/* default for EEPROM 0x57 */
void Ee57_Default(void);
void UserPassword_Default(void);

/* ---- src/app/counter_resets.c ---- */
void EeRec1695_Clear(void);
/* load the record at EEPROM 0x107D; reset it when invalid */
void EeRec107D_Load(void);
void RunCounters_ClearAll(void);
void CountryUnlock_Clear(void);
void EeRec10BE_Clear(void);
/* load the record at EEPROM 0x10BE; reset it when invalid */
void EeRec10BE_Load(void);
/* checksum and save the first byte of the record */
void EeRec1695_Save(void);
void EeRec10BE_Save(void);
void EeRec10BE_Count(void);

/* ---- src/app/events_defaults.c ---- */
void Ee13A0_Clear(void);
void CountryCode_Default(void);

/* ---- src/app/sys_helpers.c ---- */
void ProductSN_Default(void);

/* ---- src/app/sys_misc2.c ---- */
/* EEPROM 0x13A0 (mirror 0x53A0): three uint16_t limits 2880 / 30 / 43200 */
void Ee_Load13A0(void);

/* ---- src/app/test_values.c ---- */
void maybe_TestValues_Load(void);

/* ---- src/app/text_parts.c ---- */
/* the 14-character product serial number */
void ProductSN_Copy(uint8_t *dst);

/* ---- src/app/util_bcd.c ---- */
/* save 7 bytes to EEPROM 0x57 */
void Ee57_Save(void);
uint16_t EeRec1082_Addr(uint16_t v);
uint16_t EeRec10C3_Addr(uint16_t v);

/* k_countries: the country codes and names */
typedef struct { int code; const char *name; } CountryEntry_t;

/* ---- data (RAM / flash addresses and notes from config/symbols.txt) ---- */
extern const uint8_t k_defaultUserPassword[4];   /* 0x62213 default user password */
extern const CountryEntry_t k_countries[];   /* 0x637BC country codes and names */
extern uint8_t g_productSN[];   /* 0x10000EB8 product serial number, 14 characters, EEPROM 0x0008 (+0x4008) */
/* country setting unlocked for this many minutes (1440 after "Function To Set Country"); EEPROM
 * 0x71 */
extern uint16_t g_countryUnlockMin;   /* 0x2007C0D8 */
extern uint8_t g_userPassword[4];   /* 0x2007C0DB user password, 4 digits, EEPROM 0x23 (+0x4023) */
/* 4 digits for access level 2, set at start-up by Settings_LoadAll */
extern uint8_t g_password2[4];   /* 0x2007C0DF */
/* 4 digits for access level 3, set at start-up by Settings_LoadAll */
extern uint8_t g_password3[4];   /* 0x2007C0E3 */
/* uint8_t country / grid standard, EEPROM 0x28 (+0x4028) */
extern uint8_t g_countryCode;   /* 0x2007C0E7 */
/* uint8_t display language 0..9 (index into the text tables) */
extern uint8_t g_language;   /* 0x2007C0EA */
/* uint8_t 0xA5 = country code set, EEPROM 0x37 */
extern uint8_t g_countryValid;   /* 0x2007C0FB */

#endif
