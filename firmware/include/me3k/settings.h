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

/* Marks of valid records. Constants only (me3k_enums.h says why). */
enum {
	COUNTRY_VALID   = 0xA5,   /* g_countryValid: a country was set */
	COUNTRY_CLEARED = 0x06,
	WIZARD_DONE     = 0x55,   /* g_wizardDone */
	RS485CFG_VALID  = 0xA5    /* g_rs485Cfg.valid */
};

/* Country codes (grid standard): g_countryCode, Set Country, Modbus function 0x40. Named after
 * Sofar's own lists, k_countries and g_txtCountries; the grid limits behind each code are in
 * docs/dsp_country_tables.md. 50..99 repeat the countries of 0..49 and 122..127 are called "Reserved".
 * The Set Country editor steps over 50..104, 110..115 and 118..127 (NumEdit_StepCodes), the wizard's list
 * over 50..99 and 110..127 (country.c). */
enum {
	COUNTRY_GERMANY_VDE4105     = 0,    /* the default */
	COUNTRY_CEI021_INTERNAL     = 1,    /* Italy */
	COUNTRY_AUSTRALIA           = 2,
	COUNTRY_SPAIN_RD1699        = 3,
	COUNTRY_TURKEY              = 4,
	COUNTRY_DENMARK             = 5,
	COUNTRY_GREECE_CONTINENT    = 6,
	COUNTRY_NETHERLANDS         = 7,
	COUNTRY_BELGIUM             = 8,
	COUNTRY_UK_G99              = 9,
	COUNTRY_CHINA               = 10,
	COUNTRY_FRANCE              = 11,
	COUNTRY_POLAND              = 12,
	COUNTRY_GERMANY_BDEW        = 13,
	COUNTRY_GERMANY_VDE0126     = 14,
	COUNTRY_ITALY_CEI016        = 15,   /* Italy, medium voltage */
	COUNTRY_UK_G98              = 16,
	COUNTRY_GREECE_ISLAND       = 17,
	COUNTRY_EU_EN50438          = 18,
	COUNTRY_EU_EN61727          = 19,
	COUNTRY_KOREA               = 20,
	COUNTRY_SWEDEN              = 21,
	COUNTRY_EUROPE_GENERAL      = 22,
	COUNTRY_CEI021_EXTERNAL     = 23,   /* Italy */
	COUNTRY_CYPRUS              = 24,
	COUNTRY_INDIA               = 25,
	COUNTRY_PHILIPPINES         = 26,
	COUNTRY_NEW_ZEALAND         = 27,
	COUNTRY_BRAZIL              = 28,
	COUNTRY_SLOVAKIA_VSD        = 29,
	COUNTRY_SLOVAKIA_SSE        = 30,
	COUNTRY_SLOVAKIA_ZSD        = 31,
	COUNTRY_CEI021_ARETI        = 32,   /* Italy, the grid operator Areti */
	COUNTRY_UKRAINE             = 33,
	COUNTRY_BRAZIL_LV           = 34,
	COUNTRY_MEXICO_LV           = 35,
	COUNTRY_FAR_ARRETE23        = 36,
	COUNTRY_DENMARK_TR322       = 37,
	COUNTRY_WIDE_RANGE_60HZ     = 38,
	COUNTRY_IRELAND_EN50549     = 39,
	COUNTRY_THAILAND_PEA        = 40,
	COUNTRY_THAILAND_MEA        = 41,
	COUNTRY_LV_RANGE_50HZ       = 42,
	COUNTRY_EU_EN50549          = 43,
	COUNTRY_SOUTH_AFRICA        = 44,
	COUNTRY_AU_WA               = 45,   /* Western Australia */
	COUNTRY_DEWG                = 46,
	COUNTRY_DEWG_MV             = 47,
	COUNTRY_TAIWAN              = 48,
	COUNTRY_AU_VIC              = 49,   /* Victoria */
	COUNTRY_REPEAT_FIRST        = 50,   /* 50..99 */
	COUNTRY_REPEAT_LAST         = 99,
	COUNTRY_AU_SA               = 100,  /* South Australia */
	COUNTRY_AU_QLD              = 101,  /* Queensland */
	COUNTRY_AU_VAR              = 102,
	COUNTRY_AU_AUSGRID          = 103,
	COUNTRY_AU_HORIZON          = 104,
	COUNTRY_BRAZIL_230          = 105,
	COUNTRY_BRAZIL_254          = 106,
	COUNTRY_CROATIA             = 107,
	COUNTRY_LITHUANIA           = 108,
	COUNTRY_ESTONIA             = 109,
	COUNTRY_MALAYSIA            = 110,
	COUNTRY_COLOMBIA            = 111,
	COUNTRY_CHILE               = 112,
	COUNTRY_HUNGARY             = 113,
	COUNTRY_CZECH               = 114,
	COUNTRY_AUSTRIA             = 115,
	COUNTRY_AUSTRALIA_B         = 116,
	COUNTRY_AUSTRALIA_C         = 117,
	COUNTRY_SWITZERLAND         = 118,
	COUNTRY_NORWAY_LV           = 119,
	COUNTRY_HONG_KONG           = 120,
	COUNTRY_SAUDI_ARABIA        = 121,
	COUNTRY_LIST_SKIP_FIRST     = 110,  /* first of the second block that is stepped over or refused: the wizard's list
	                                     * to COUNTRY_RESERVED_LAST, the Set Country editor and function 0x40 to 115 */
	COUNTRY_RESERVED_LAST       = 127,  /* 122..127 */
	COUNTRY_SPAIN_ISLAND        = 128,
	COUNTRY_FRANCE_VFR2019      = 129,
	COUNTRY_COUNT               = 130,  /* entries of the lists */
	COUNTRY_LAST                = 129,
	COUNTRY_REFUSED             = 0x83   /* not a country: takes the place of a code that is refused */
};

/* Groups of codes the firmware treats alike. The arguments are evaluated more than once. */
/* the Italian codes: they have the Auto Test */
#define COUNTRY_IS_ITALY(c)   ((c) == COUNTRY_CEI021_INTERNAL || (c) == COUNTRY_ITALY_CEI016 \
	|| (c) == COUNTRY_CEI021_EXTERNAL || (c) == COUNTRY_CEI021_ARETI)
/* codes skipped or refused unless the serial number starts with "Z" (SERIAL_AZZURRO) */
#define COUNTRY_HIDDEN(c)     COUNTRY_IS_ITALY(c)
/* the codes whose logic interface follows AS/NZS 4777: Australia, New Zealand (and 105, a Brazilian
 * one, in Sofar's list) */
#define COUNTRY_IS_AS4777(c)  ((c) == COUNTRY_AUSTRALIA || (c) == COUNTRY_NEW_ZEALAND || (c) == COUNTRY_AU_WA \
	|| (c) == COUNTRY_AU_VIC || (c) == COUNTRY_AU_SA || (c) == COUNTRY_AU_QLD || (c) == COUNTRY_AU_VAR \
	|| (c) == COUNTRY_AU_AUSGRID || (c) == COUNTRY_AU_HORIZON || (c) == COUNTRY_BRAZIL_230)
/* codes that have a name but are refused ("Invalid Country Code!"), and the same list for "is none
 * of them": change both */
#define COUNTRY_UNUSED(c)     ((c) == COUNTRY_BRAZIL_LV || (c) == COUNTRY_MEXICO_LV || (c) == COUNTRY_FAR_ARRETE23 \
	|| (c) == COUNTRY_DENMARK_TR322 || (c) == COUNTRY_WIDE_RANGE_60HZ || (c) == COUNTRY_THAILAND_PEA \
	|| (c) == COUNTRY_THAILAND_MEA || (c) == COUNTRY_LV_RANGE_50HZ || (c) == COUNTRY_SOUTH_AFRICA \
	|| (c) == COUNTRY_DEWG || (c) == COUNTRY_DEWG_MV || (c) == COUNTRY_TAIWAN)
#define COUNTRY_NOT_UNUSED(c) ((c) != COUNTRY_BRAZIL_LV && (c) != COUNTRY_MEXICO_LV && (c) != COUNTRY_FAR_ARRETE23 \
	&& (c) != COUNTRY_DENMARK_TR322 && (c) != COUNTRY_WIDE_RANGE_60HZ && (c) != COUNTRY_THAILAND_PEA \
	&& (c) != COUNTRY_THAILAND_MEA && (c) != COUNTRY_LV_RANGE_50HZ && (c) != COUNTRY_SOUTH_AFRICA \
	&& (c) != COUNTRY_DEWG && (c) != COUNTRY_DEWG_MV && (c) != COUNTRY_TAIWAN)

/* Display language: g_language, the second index of the text tables (order of g_txtLanguages). The
 * tables with only two languages have Chinese and English. */
enum {
	LANG_CHINESE    = 0,
	LANG_ENGLISH    = 1,   /* the default */
	LANG_ITALIAN    = 2,
	LANG_GERMAN     = 3,
	LANG_SLOVAK     = 4,
	LANG_UKRAINIAN  = 5,
	LANG_FRENCH     = 6,
	LANG_SPANISH    = 7,
	LANG_PORTUGUESE = 8,
	LANG_POLISH     = 9,
	LANG_COUNT      = 10
};

/* First character of the serial number (g_productSN[0]): the brand variants */
enum {
	SERIAL_AZZURRO = 'Z',   /* battery names g_batNamesAzzurro; may use the Italian country codes */
	SERIAL_TRINA   = 'T'    /* sets g_oemTrina */
};

/* ---- src/app/country.c ---- */
/* OK on the country code editor: hidden codes become 0x83 (refused) unless SN 0x5A; from the menu: save and ... */
void Country_ApplyCode(void);

/* ---- src/app/ee_default.c ---- */
void SofarFc44Value_Default(void);
void SofarFc47Value_Default(void);
void Rs485Cfg_Default(void);
void WizardDone_Default(void);
void DailyRestartDone_Default(void);
/* slip: wrong save */
void ForceChargeDue_Default(void);
void SofarFc46Value_Default(void);
void Language_Default(void);
/* EEPROM 0x16 default "V100" */
void Ee16_Default(void);
void Ee16_Save(void);
void ProductSN_Save(void);
void UserPassword_Save(void);

/* ---- src/app/ee_load.c ---- */
void CountryCode_Load(void);
void SofarFc46Value_Load(void);
void Language_Load(void);
void SofarFc44Value_Load(void);
void WizardDone_Load(void);
void DailyRestartDone_Load(void);
void ForceChargeDue_Load(void);
void Ee_Load16(void);

/* ---- src/app/ee_misc.c ---- */
/* EEPROM 0x27 (mirror 0x4027): values 3.. other than 0xAA -> SofarFc36Value_Default */
void SofarFc36Value_Load(void);
/* user password, EEPROM 0x23 (mirror 0x4023), default k_defaultUserPassword */
void UserPassword_Load(void);
/* product serial number, EEPROM 0x08 (mirror 0x4008); 'T...' = Trina OEM variant */
void ProductSN_Load(void);
/* uint16_t at EEPROM 0x2E (mirror 0x402E): <= 500 or 0xAAAA (both unreadable -> 0xAAAA) */
void SofarFc47Value_Load(void);
/* uint16_t at EEPROM 0x71 (mirror 0x4071); nonzero sets g_stateFlags +4 bit 4 */
void CountryUnlock_Load(void);

/* ---- src/app/ee_save.c ---- */
void ForceChargeState_Save(void);
void CountryCode_Save(void);
void SofarFc44Value_Save(void);
void SofarFc47Value_Save(void);
void SofarFc36Value_Save(void);
void WizardDone_Save(void);
void DailyRestartDone_Save(void);
void ForceChargeDue_Save(void);
void SofarFc46Value_Save(void);
void Language_Save(void);
void AutoTestCount_Save(void);
/* country code valid marker */
void CountryValid_Save(void);
void CountryValid_Save2(void);

/* ---- src/app/ee_u32.c ---- */
/* save g_energyTotalB to EEPROM 0x19B */
void EnergyTotalB_Save(void);
/* load g_energyTotalB from EEPROM 0x19B (either copy) */
void EnergyTotalB_Load(void);
/* load g_runTime from EEPROM 0x6D (either copy): byte 0 -> .min, bytes 1..3 -> .hours */
void RunTime_Load(void);
/* save 4 bytes at the record address for 0x13F (both copies) */
void YearRec_Save(const uint8_t *p);
/* save the count g_watchedEventCount and its g_watchedEventCodes bytes at 0xB00 */
void Fc38Block_Save(void);

/* ---- src/app/misc_small.c ---- */
/* checksum of the 16 bytes after g_eventLogState, saved at EEPROM 0x1000 */
void EventLogState_Save(void);
/* read the 6-byte record idx (1-based) at EEPROM 0x10C3 + 6 (idx - 1) */
void ClrEventsLog_Read(uint8_t idx, uint8_t *dst);
/* load the 7-byte BCD time stamp at EEPROM 0x57 (mirror 0x4057); both bad -> default */
void LastDateStamp_Load(void);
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
void LastDateStamp_Default(void);
void UserPassword_Default(void);

/* ---- src/app/counter_resets.c ---- */
void ClrProdLog_Clear(void);
/* load the record at EEPROM 0x107D; reset it when invalid */
void ClrProdLog_Load(void);
void RunCounters_ClearAll(void);
void CountryUnlock_Clear(void);
void ClrEventsLog_Clear(void);
/* load the record at EEPROM 0x10BE; reset it when invalid */
void ClrEventsLog_Load(void);
/* checksum and save the first byte of the record */
void ClrProdLog_Save(void);
void ClrEventsLog_Save(void);
void ClrEventsLog_Add(void);

/* ---- src/app/events_defaults.c ---- */
void ForceChargeState_Clear(void);
void CountryCode_Default(void);

/* ---- src/app/sys_helpers.c ---- */
void ProductSN_Default(void);

/* ---- src/app/sys_misc2.c ---- */
/* EEPROM 0x13A0 (mirror 0x53A0): three uint16_t limits 2880 / 30 / 43200 */
void ForceChargeState_Load(void);

/* ---- src/app/test_values.c ---- */
void InfoRegs_LoadStartValues(void);

/* ---- src/app/text_parts.c ---- */
/* the 14-character product serial number */
void ProductSN_Copy(uint8_t *dst);

/* ---- src/app/util_bcd.c ---- */
/* save 7 bytes to EEPROM 0x57 */
void LastDateStamp_Save(void);
uint16_t ClrProdLog_Addr(uint16_t v);
uint16_t ClrEventsLog_Addr(uint16_t v);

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
