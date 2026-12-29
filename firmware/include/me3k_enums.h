/* Names for the numbers that are used in many files.
 *
 * Constants only, on purpose: the variables keep their types (uint8_t / uint16_t). An enum TYPE would
 * change the size of objects that lie at fixed RAM addresses and in the EEPROM: this compiler
 * makes an enum one byte when its values fit, and the battery type, for example, is two bytes.
 * Introducing these names did not change the image: it is byte-identical before and after. */
#ifndef ME3K_ENUMS_H
#define ME3K_ENUMS_H

/* Battery type: g_bms.batteryType (.type / .w0 in some files, the same member),
 * g_batteryTypeSetting.type, g_batTypeRequested. EEPROM 0x31. It selects the protocol. The
 * names are the ones the firmware displays; on units with a "Z" serial number 0 is shown as
 * AZZURRO ZSX and 4 as WECO, with a "T" serial number 1 as Trinabess. The line numbers in the
 * battery type menu are a different numbering (line 2 is LG Smart, line 3 is PYLON). */
enum {
	BATTYPE_AMASS   = 0,   /* Sofar protocol on CAN; also GTX5000S */
	BATTYPE_PYLON   = 1,   /* Pylontech: CAN, or RS485 on UART2 */
	BATTYPE_LG      = 2,   /* CAN, shares the Pylontech handler; detected by frame 0x71C */
	BATTYPE_ALPHA   = 3,   /* Alpha.ESS: 29-bit CAN frames, 250 kbit/s */
	BATTYPE_GENERAL = 4,   /* General Lithium: CAN */
	BATTYPE_DOWELL  = 5,   /* CAN */
	BATTYPE_DEFAULT = 6,   /* settings by hand, for example lead acid */
	BATTYPE_COUNT   = 7
};

/* Inverter state as the DSPs report it: g_invStatus.state (.w0 in autotest_step.c) */
enum {
	INVSTATE_STANDBY         = 0,   /* "Standby", or "Wait ... s" while a countdown runs */
	INVSTATE_CHECK_CHARGE    = 1,
	INVSTATE_CHARGE          = 2,
	INVSTATE_CHECK_DISCHARGE = 3,
	INVSTATE_DISCHARGE       = 4,
	INVSTATE_EPS             = 5,
	INVSTATE_FAULT           = 6,
	INVSTATE_PERMANENT       = 7
};

/* Work mode: g_storageMode, argument of WorkMode_Set. EEPROM 0x3E. */
enum {
	WORKMODE_AUTO         = 0,
	WORKMODE_TIME_OF_USE  = 1,
	WORKMODE_TIMING       = 2,
	WORKMODE_PASSIVE      = 3,
	WORKMODE_PEAK_SHAVING = 4,
	WORKMODE_RUN_ONCE     = 5      /* CE_MODIFIED: the Community Edition's Run Once (gcc/port/ce_menu.c) */
};

/* What the energy manager tells the DSPs to do: g_dspCmdMode */
enum {
	DSPCMD_AUTO      = 0,
	DSPCMD_STANDBY   = 1,
	DSPCMD_DISCHARGE = 2,
	DSPCMD_CHARGE    = 3
};

/* Front-panel keys: g_key. One bit per key. */
enum {
	KEY_BACK    = 1,
	KEY_OK      = 2,
	KEY_BACK_OK = 3,   /* both: next language */
	KEY_UP      = 4,
	KEY_DOWN    = 8
};

/* On / off settings kept as 0x55 / 0xAA: g_meterCtrl, g_epsMode, g_logicIf, g_forceChargeEn.
 * ONLY these four. The same two numbers mean other things elsewhere: in g_armUpdateFlag 0xAA is
 * "update pending", g_logicIfState and g_meterType have their own values, and frames start
 * with 55 AA. */
enum {
	SETTING_ON  = 0x55,
	SETTING_OFF = 0xAA
};

/* First argument of LCD_DrawTextAligned */
enum {
	ALIGN_LEFT   = 0,   /* at the column given */
	ALIGN_CENTER = 1,
	ALIGN_RIGHT  = 2
};

/* Which password was entered last: g_accessLevel */
enum {
	ACCESS_USER   = 1,
	ACCESS_LEVEL2 = 2,
	ACCESS_LEVEL3 = 3
};

/* Results of DspUpg_SendFile (0 = done). The number is shown on the update screen. The functions
 * in dspupg_hex.c have result codes of their own. */
enum {
	DSPUPG_ERR_FILE        = 3,   /* no file, or it cannot be read */
	DSPUPG_ERR_NO_ANSWER   = 4,   /* no answer to the start frame */
	DSPUPG_ERR_HANDSHAKE_5 = 5,   /* the DSP answered, but the handshake failed */
	DSPUPG_ERR_HANDSHAKE_6 = 6,
	DSPUPG_ERR_HANDSHAKE_7 = 7,
	DSPUPG_ERR_RECORD      = 8    /* a record was not acknowledged (4 tries) */
};

/* Passive mode (work mode Passive, remote control over RS485): the commands of Sofar's Modbus
 * function 0x42 (and of the holding registers 0x1211.., function 0x10), src/app/passive_ctrl.c.
 * docs/rs485-modbus.md. The set-points
 * 0x105..0x11A are 32-bit values in two halves, the high word first (_HI, then _LO); they drive
 * the band control of PassiveCtrl_Apply: a power band (offset, minimum, maximum) and the same
 * before and during a time window (start, length). firmware/docs/passive_commands.md. */
enum {
	SOFAR_FN_STANDBY           = 0x0100,   /* value SOFAR_PARAM_STANDBY */
	SOFAR_FN_DISCHARGE         = 0x0101,   /* value: W */
	SOFAR_FN_CHARGE            = 0x0102,   /* value: W */
	SOFAR_FN_AUTO              = 0x0103,   /* value SOFAR_PARAM_STANDBY, or an offset in W */
	SOFAR_FN_REMOTE_TIMEOUT    = 0x0104,   /* passes of Task09 without a request until standby */
	SOFAR_FN_BAND_OFFSET_HI    = 0x0105,
	SOFAR_FN_BAND_OFFSET_LO    = 0x0106,
	SOFAR_FN_BAND_MIN_HI       = 0x0107,
	SOFAR_FN_BAND_MIN_LO       = 0x0108,
	SOFAR_FN_BAND_MAX_HI       = 0x0109,
	SOFAR_FN_BAND_MAX_LO       = 0x010A,
	SOFAR_FN_BEFORE_OFFSET_HI  = 0x010B,
	SOFAR_FN_BEFORE_OFFSET_LO  = 0x010C,
	SOFAR_FN_BEFORE_MIN_HI     = 0x010D,
	SOFAR_FN_BEFORE_MIN_LO     = 0x010E,
	SOFAR_FN_BEFORE_MAX_HI     = 0x010F,
	SOFAR_FN_BEFORE_MAX_LO     = 0x0110,
	SOFAR_FN_DURING_OFFSET_HI  = 0x0111,
	SOFAR_FN_DURING_OFFSET_LO  = 0x0112,
	SOFAR_FN_DURING_MIN_HI     = 0x0113,
	SOFAR_FN_DURING_MIN_LO     = 0x0114,
	SOFAR_FN_DURING_MAX_HI     = 0x0115,
	SOFAR_FN_DURING_MAX_LO     = 0x0116,
	SOFAR_FN_WINDOW_START_HI   = 0x0117,   /* time_t */
	SOFAR_FN_WINDOW_START_LO   = 0x0118,
	SOFAR_FN_WINDOW_LENGTH_HI  = 0x0119,   /* seconds */
	SOFAR_FN_WINDOW_LENGTH_LO  = 0x011A,
	SOFAR_FN_CTRL_STATE        = 0x011B,   /* 0 auto, 1 band, 2 time window */
	SOFAR_FN_HEARTBEAT         = 0x2201,   /* value SOFAR_PARAM_HEARTBEAT or SOFAR_PARAM_STANDBY; also function 0x49 */
	SOFAR_PARAM_STANDBY        = 0x5555,
	SOFAR_PARAM_HEARTBEAT      = 0x2202
};

/* Passive mode in effect: g_passive.mode (src/app/passive_ctrl.c). EnergyMode_PassiveApply turns
 * it into the command to the DSPs (DSPCMD_*): BAND_CHARGE / BAND_DISCHARGE are the band control
 * at its limit, BAND_AUTO inside the band; BAND while it is being evaluated. After SOFAR_FN_AUTO
 * the mode becomes BAND_AUTO with the next evaluation (control state 0). */
enum {
	PASSIVE_MODE_STANDBY        = 0,
	PASSIVE_MODE_DISCHARGE      = 1,
	PASSIVE_MODE_CHARGE         = 2,
	PASSIVE_MODE_AUTO           = 3,
	PASSIVE_MODE_BAND           = 4,
	PASSIVE_MODE_BAND_CHARGE    = 5,
	PASSIVE_MODE_BAND_DISCHARGE = 6,
	PASSIVE_MODE_BAND_AUTO      = 7
};

/* The screen setup the firmware chooses at start-up from P0.6 (Gpio_Init), g_lcdPanelType. Not the
 * inverter's revision: both known revisions read v1 (docs/hardware.md). The Community Edition shows it
 * under Community Extras -> System Information ("Screen setup"); Modbus holding register 0x1264 has
 * the value. */
enum {
	LCDPANEL_OLD_V1 = 0,   /* P0.6 high: column offset 0, contrast value 0x18, bias 2 */
	LCDPANEL_NEW_V2 = 1    /* P0.6 low: column offset 24 (the picture starts further right),
	                          contrast value 0x37, bias 3 */
};

/* Modbus slave addresses with a fixed meaning (first byte of a request on RS485, UART3; UART0
 * takes requests for address 1 and MODBUS_ADDR_SOFAR). Both are accepted by every inverter, whatever
 * its own address g_modbusAddr.
 * - MODBUS_ADDR_BROADCAST: the Modbus broadcast. Requests are carried out; 0x10 register writes and
 *   reads of registers above 0x1000 are not answered, most other functions still reply.
 * - MODBUS_ADDR_SOFAR: Sofar's service address. As the broadcast, and the passive-mode functions
 *   0x42 / 0x49 are not answered either; the service functions take only this address (0x01 DSP
 *   link commands, setting the clock). docs/rs485-modbus.md.
 * MODBUS_ADDR_WIFI: the address of every inverter on UART0 (the Wi-Fi module) only. */
enum {
	MODBUS_ADDR_BROADCAST = 0x00,
	MODBUS_ADDR_WIFI      = 0x01,
	MODBUS_ADDR_SOFAR     = 0x88
};

/* Modbus function codes (second byte of a request; MBFN_READ_REGS also from the energy meter).
 * modbus_dispatch.c lists them with their handlers. The receivers in uart0_rx.c need the ones with a
 * byte count, because the request length depends on it (the bytes after the 6-byte header).
 * MBFN_35, _36 and _44.._48 read or set values whose meaning is not known; 0x08 is swallowed and has no name.
 * An error reply has MBFN_ERROR set. docs/rs485-modbus.md */
enum {
	MBFN_DSP_SETTING        = 0x01,   /* the setting: FN01_* */
	MBFN_SET_CLOCK          = 0x02,   /* Modbus_Fn02_Handler: fixed length */
	MBFN_READ_REGS          = 0x03,
	MBFN_READ_INPUT_REGS    = 0x04,
	MBFN_WRITE_PARAM_3A     = 0x07,   /* register count n, then 2 n bytes */
	MBFN_WRITE_REGS         = 0x10,   /* register count n, byte count, 2 n bytes */
	MBFN_WRITE_DSP_PARAMS   = 0x13,   /* register count n, then 2 n bytes */
	MBFN_WRITE_SERIAL       = 0x21,   /* register count n, then 2 n bytes */
	MBFN_CLEAR_ALL          = 0x30,
	MBFN_CLEAR_ENERGY       = 0x31,
	MBFN_COUNTRY_DEFAULTS   = 0x32,
	MBFN_CLEAR_PRODUCTION   = 0x33,
	MBFN_CLEAR_EVENTS       = 0x34,
	MBFN_35                 = 0x35,
	MBFN_36                 = 0x36,
	MBFN_GET_WATCHED_EVENTS = 0x37,
	MBFN_SET_WATCHED_EVENTS = 0x38,   /* byte count in [4] */
	MBFN_SET_ADDRESS        = 0x39,
	MBFN_SET_COUNTRY        = 0x40,
	MBFN_SET_EPS_MODE       = 0x41,
	MBFN_PASSIVE_CMD        = 0x42,   /* the command: SOFAR_FN_* */
	MBFN_SET_LANGUAGE       = 0x43,
	MBFN_44                 = 0x44,
	MBFN_45                 = 0x45,
	MBFN_46                 = 0x46,
	MBFN_47                 = 0x47,
	MBFN_48                 = 0x48,
	MBFN_HEARTBEAT          = 0x49,
	MBFN_ENERGY_HISTORY     = 0x50,
	MBFN_SET_ENERGY_HISTORY = 0x51,   /* byte count in [5] (UART0 reads [4..5]) */
	MBFN_READ_SD_RECORD     = 0x60,
	MBFN_BATTERY_DATA       = 0x61,
	MBFN_BATTERY_MODULES    = 0x62,
	MBFN_BATTERY_CLUSTERS   = 0x63,
	MBFN_ERROR              = 0x80
};

/* MBFN_DSP_SETTING: the setting to change (Sofar_Fn01_DspSetting) */
enum {
	FN01_POWER_LIMIT    = 0x41,
	FN01_REMOTE_SWITCH  = 0x42,
	FN01_POWER_FACTOR   = 0x61,
	FN01_REACTIVE_POWER = 0x62
};

/* Modbus exception codes of a register write or read (reply addr 0x90 / 0x83, code); 0 = done.
 * docs/rs485-modbus.md */
enum {
	MB_EX_OK           = 0,
	MB_EX_BAD_REG      = 2,   /* unknown or read-only register; the low half of a 32-bit value without its
	                           * high half just before; a request too long */
	MB_EX_BAD_VALUE    = 3,   /* bad value, or a bad CRC of the request */
	MB_EX_DSP_REFUSED  = 4,   /* the DSPs refused the setting */
	MB_EX_LOCKED       = 7,   /* the Work Mode menu is open, a remote-control command is held [CE], or the
	                           * firmware update, or a changing request of the Wi-Fi module, while Updates by
	                           * Wi-Fi is off [CE] */
	MB_EX_BAD_FW_VALUE = 8    /* bad value of the firmware update request */
};

/* Sofar's holding registers of the extended map (Modbus_WriteHoldingReg, Modbus_ReadHoldingReg,
 * DspCmdQueue_Run), the ones whose meaning is known; the others stay numbers. docs/rs485-modbus.md */
enum {
	REG_FW_UPDATE_TARGET = 0x0438,   /* 1 controller, 2 DSPM, 3 DSPS */
	REG_FW_UPDATE_START  = 0x0439,   /* 0x60 (9600 baud) or 0: starts it, right after REG_FW_UPDATE_TARGET */
	FWUPD_BAUD_9600      = 0x60,     /* its value: 1/100 of the baud rate */
	REG_REMOTE_SWITCH    = 0x1042,   /* DSP link request 0x80 with 0x55 or 0x66 */
	REG_WORK_MODE        = 0x1200,   /* 3 = Passive; [CE] 5 = Run Once */
	REG_TIMING_CHG_START = 0x1201,   /* Timing Mode window 1 / 2: hh << 8 | mm, or W; used by the next REG_WORK_MODE = 2 */
	REG_TIMING_CHG_END   = 0x1202,
	REG_TIMING_DIS_START = 0x1203,
	REG_TIMING_DIS_END   = 0x1204,
	REG_TIMING_CHG_POWER = 0x1205,
	REG_TIMING_DIS_POWER = 0x1206,
	REG_TOU_RULE         = 0x1207,   /* time of use: the rule to edit, 0..3 (loads it) */
	REG_TOU_START        = 0x1208,   /* hh << 8 | mm */
	REG_TOU_END          = 0x1209,
	REG_TOU_SOC          = 0x120A,   /* 0..100 % */
	REG_TOU_POWER        = 0x120B,   /* 0..3000 W */
	REG_TOU_FROM_DATE    = 0x120C,   /* month << 8 | day */
	REG_TOU_TO_DATE      = 0x120D,
	REG_TOU_WEEKDAYS     = 0x120E,   /* bit n = day n */
	REG_TOU_ENABLE       = 0x120F,   /* 0 / 1, stores the rule */
	REG_MENU_LOCK_LAST   = 0x1210,   /* REG_WORK_MODE..this: locked while the Work Mode menu is open */
	REG_PASSIVE_HEARTBEAT = 0x1211,  /* 0x1211..0x122F: the remote-control commands (SOFAR_FN_*) */
	REG_PASSIVE_STANDBY  = 0x1212,
	REG_PASSIVE_DISCHARGE = 0x1213,
	REG_PASSIVE_CHARGE   = 0x1214,
	REG_PASSIVE_AUTO     = 0x1215,
	REG_PASSIVE_REMOTE_TIMEOUT = 0x1216,
	REG_BATTERY_TYPE     = 0x1218,   /* sent to the DSPs */
	REG_PASSIVE_BAND_OFFSET_HI = 0x1219,   /* _HI then _LO: a 32-bit value */
	REG_PASSIVE_BAND_OFFSET_LO = 0x121A,
	REG_PASSIVE_BAND_MIN_HI = 0x121B,
	REG_PASSIVE_BAND_MIN_LO = 0x121C,
	REG_PASSIVE_BAND_MAX_HI = 0x121D,
	REG_PASSIVE_BAND_MAX_LO = 0x121E,
	REG_PASSIVE_BEFORE_OFFSET_HI = 0x121F,
	REG_PASSIVE_BEFORE_OFFSET_LO = 0x1220,
	REG_PASSIVE_BEFORE_MIN_HI = 0x1221,
	REG_PASSIVE_BEFORE_MIN_LO = 0x1222,
	REG_PASSIVE_BEFORE_MAX_HI = 0x1223,
	REG_PASSIVE_BEFORE_MAX_LO = 0x1224,
	REG_PASSIVE_DURING_OFFSET_HI = 0x1225,
	REG_PASSIVE_DURING_OFFSET_LO = 0x1226,
	REG_PASSIVE_DURING_MIN_HI = 0x1227,
	REG_PASSIVE_DURING_MIN_LO = 0x1228,
	REG_PASSIVE_DURING_MAX_HI = 0x1229,
	REG_PASSIVE_DURING_MAX_LO = 0x122A,
	REG_PASSIVE_WINDOW_START_HI = 0x122B,
	REG_PASSIVE_WINDOW_START_LO = 0x122C,
	REG_PASSIVE_WINDOW_LENGTH_HI = 0x122D,
	REG_PASSIVE_WINDOW_LENGTH_LO = 0x122E,
	REG_PASSIVE_CTRL_STATE = 0x122F,
	REG_EPS_MODE         = 0x1240,   /* 0x55 on, 0xAA off */
	REG_LOGIC_IF         = 0x1246,   /* logic interface: 0x55 on, 0xAA off */
	REG_CT_DIRECTION     = 0x1247,   /* 0 / 1 */
	REG_CT_CALIB         = 0x1248,   /* -300..300 */
	REG_ENERGY_CALIB_FIRST = 0x1250, /* 0x1250..0x1257: energy calibration factors, 50..150 % */
	REG_FORCE_CHG_EN     = 0x1261,   /* forced charge: 0x55 on, 0xAA off */
	REG_FORCE_CHG_START  = 0x1262,   /* hh << 8 | mm */
	REG_FORCE_CHG_END    = 0x1263,
	REG_SCREEN_SETUP     = 0x1264,   /* read only: P0.6, 0 = v1, 1 = v2 */
	REG_BMS_DIS_LIMIT    = 0x1402,   /* read only: the active discharge current limit of the BMS */
	REG_BMS_CHG_LIMIT    = 0x1403,   /* read only: the active charge current limit */
	REG_REACTIVE_MODE    = 0x1600,   /* DSP command: reactive power mode on / off */
	REG_REACTIVE_POWER   = 0x1601,   /* DSP command: -1450..1450 */
	REG_COUNTRY_INVALID  = 0x1F00    /* write 0: mark the country setting invalid */
};

/* The register blocks of the other functions, first and last register. docs/rs485-modbus.md */
enum {
	/* functions 0x04 (read) and 0x13 (write): the DSP parameter tables (DSPPARAM_*); the registers
	 * at which a table starts, REG_PARAM_33 / _37 / _39 / _3A by table number */
	REG_PARAM_FIRST       = 0x1000,
	REG_PARAM_START       = 0x1000,
	REG_PARAM_VOLT        = 0x1010,
	REG_PARAM_FREQ        = 0x1020,
	REG_PARAM_33          = 0x1030,
	REG_PARAM_POWER_LIMIT = 0x1040,
	REG_PARAM_OVERFREQ    = 0x1050,
	REG_PARAM_REACTIVE    = 0x1060,
	REG_PARAM_37          = 0x1080,
	REG_PARAM_INSULATION  = 0x10A0,
	REG_PARAM_BATTERY     = 0x10B0,
	REG_PARAM_LAST        = 0x10CF,
	REG_PARAM_3A_FIRST    = 0x3000,   /* written with function 0x07 */
	REG_PARAM_3A_LAST     = 0x301F,
	REG_PARAM_39          = 0x3100,
	/* function 0x04: device info; function 0x21 writes the serial number there */
	REG_DEVINFO_FIRST     = 0x2000,
	REG_DEVINFO_LAST      = 0x200F,
	/* functions 0x50 (read) and 0x51 (write, up to REG_ENERGY_YEARS): the energy history and the logs */
	REG_ENERGY_HOURS      = 0x6000,
	REG_ENERGY_DAYS       = 0x6001,
	REG_ENERGY_MONTHS     = 0x6002,
	REG_ENERGY_TOTAL      = 0x6003,
	REG_ENERGY_YEARS      = 0x6004,   /* year 1..20, or ENERGY_YEARS_ALL */
	REG_EVENT_RECORDS     = 0x6005,   /* ten records from record n on */
	REG_EVENT_LOG         = 0x6006,   /* record n = 1..10, as the next two */
	REG_CLRPROD_LOG       = 0x6007,
	REG_CLREVENTS_LOG     = 0x6008,
	ENERGY_YEARS_ALL      = 0xFF,
	/* function 0x60: PV energy from the CSV files on the SD card */
	REG_SD_DAY            = 0x7000,   /* the hours of a day */
	REG_SD_MONTH          = 0x7001,   /* the days of a month */
	REG_SD_YEAR           = 0x7002,   /* the months of a year */
	/* function 0x10 with register count 0: clock read */
	REG_CLOCK             = 0x8000,
	REG_DATE_STAMP        = 0x8001,   /* g_lastDateStamp */
	/* function 0x61 */
	REG_BATT_DATA_FIRST   = 0xA070,
	REG_BATT_DATA_LAST    = 0xA083,
	/* registers of one block of functions 0x62 / 0x63 */
	BATT_MODULE_REGS      = 44,
	BATT_CLUSTER_REGS     = 43
};
/* function 0x62: first register of battery module m (0..5), g_batModules[m] */
#define REG_BATT_MODULE(m)       (0xA0B0 + (m) * 0x40)
/* function 0x63: first register of block k (0..4) of group g (0..5), g_sofarFn63Recs[g][k] */
#define REG_BATT_CLUSTER(g, k)   (0xA230 + (g) * 0xF0 + (k) * 0x30)

/* CE_MODIFIED (added): the Community Edition's block of holding registers, CE_REG_FIRST..CE_REG_LAST
 * (32 registers, read only except Timing Mode below, function 0x03 from the own address: `01 03 12 70 00 20` reads all of
 * it). Sofar's firmware answers them with exception 0x83, code 2. A register of the block that
 * has no meaning yet reads 0, so the block can grow without a client changing its request.
 * docs/rs485-modbus.md.
 * - CE_REG_UPTIME_HI / _LO: seconds since the ARM started, 32 bits (OSTime / OS_TICKS_PER_SEC,
 *   wraps after 497 days). A client that sees it go down knows the inverter restarted and the
 *   passive mode is standby again. Reading _HI latches the value; _LO read next returns its low
 *   half, so both in one request never tear.
 * - CE_REG_RS485_GUARD: how often the RS485 bus guard (gcc/port/ce_rs485.c) had to free the bus
 *   since the start. 0 in normal operation.
 * - CE_REG_VERSION: the version of the Community Edition, major << 8 | minor (1.5 = 0x0105).
 * - CE_REG_FREE_HEAP: bytes of the heap never handed to malloc (Heap_NeverUsed; System Information).
 * - CE_REG_CELL_MIN_MV / _MAX_MV: lowest / highest cell voltage the Pylontech battery reports, mV;
 *   0 = no cell data (never received, or older than 10 s).
 * - CE_REG_CELL_AGE_S: seconds since the last cell voltages arrived; 0xFFFF = never.
 * - CE_REG_PROT_STATE: CE_PROTSTATE_ bits (more may be added).
 * - CE_REG_TEMP_LIMITS: Cell Temp protections, Max charge temp << 8 | Min charge temp (C).
 * - CE_REG_PROT_MAX_MV / _MIN_MV: the limits of Cell Volt protections, mV (also while it is off).
 * - CE_REG_CHG_BLOCK_LEFT_S / _DIS_: seconds left of the hold time of the high-cell / low-cell
 *   block (30 minutes after the last reading at the limit); 0 = no block, or the time is over
 *   and the block only waits for the cell to be 0.100 V back inside the limit.
 * - CE_REG_SOFT_PHASE: Soft charge, CE_SOFTPHASE_ (0 = switched off, or the battery is no Pylontech).
 * - CE_REG_SOFT_LIMIT_CA: the charge current limit Soft charge applies now, 0.01 A; 0xFFFF = none
 *   (bulk: the battery's own limit applies); 0 during a rest, and while the phase is 0.
 * - CE_REG_SOFT_TOP_MIN: minutes since the lowest level was first reached in this charge; 0 = not yet.
 * - CE_REG_SOFT_REST_REASON: CE_SOFTREST_, why the battery rests; 0 = it does not.
 * - CE_REG_SOFT_RESUME_SOC: during a rest, the SOC (%) at which charging is allowed again; else 0.
 * - CE_REG_RESTART_WHY: why the controller last started, CE_RR_ (me3k/ce.h): 0 unknown, 1 power on, 2 power dip,
 *   3 Reboot Device, 4 update, 5 daily restart, 6 DSP link lost, 7 Back + OK + Up, 8 watchdog, 9 crash,
 *   10 reset pin, 11 serial update.
 * - CE_REG_RESTART_BEFORE_MIN: minutes it ran before that start; 0xFFFF = not known, or more.
 * - CE_REG_TM_ON .. CE_REG_TM_APPLY: Timing Mode, read and write (the rest of the block is read
 *   only): windows ON (bit n = window n + 1), types (bit n set = window n + 1 discharges; bit n + 4
 *   set = window n + 1 is Auto, only on a window that is ON; a write of 0..7 clears Auto), window
 *   3 start, end (hh << 8 | mm) and power (W). Written values take effect with 1 written to
 *   CE_REG_TM_APPLY (refused with code 3 when two windows that are ON overlap); reads give the
 *   saved values. Windows 1 and 2 themselves are Sofar's 0x1201..0x1206. */
enum {
	CE_REG_FIRST = 0x1270,
	CE_REG_UPTIME_HI = 0x1270,
	CE_REG_UPTIME_LO = 0x1271,
	CE_REG_RS485_GUARD = 0x1272,
	CE_REG_VERSION = 0x1273,
	CE_REG_FREE_HEAP = 0x1274,
	CE_REG_CELL_MIN_MV = 0x1275,
	CE_REG_CELL_MAX_MV = 0x1276,
	CE_REG_CELL_AGE_S = 0x1277,
	CE_REG_PROT_STATE = 0x1278,
	CE_REG_PROT_MAX_MV = 0x1279,
	CE_REG_PROT_MIN_MV = 0x127A,
	CE_REG_CHG_BLOCK_LEFT_S = 0x127B,
	CE_REG_DIS_BLOCK_LEFT_S = 0x127C,
	CE_REG_SOFT_PHASE = 0x127D,
	CE_REG_SOFT_LIMIT_CA = 0x127E,
	CE_REG_SOFT_TOP_MIN = 0x127F,
	CE_REG_SOFT_REST_REASON = 0x1280,
	CE_REG_SOFT_RESUME_SOC = 0x1281,
	CE_REG_TM_ON = 0x1282,
	CE_REG_TM_TYPE = 0x1283,
	CE_REG_TM3_START = 0x1284,
	CE_REG_TM3_END = 0x1285,
	CE_REG_TM3_POWER = 0x1286,
	CE_REG_TM_APPLY = 0x1287,
	CE_REG_RESTART_WHY = 0x1288,
	CE_REG_RESTART_BEFORE_MIN = 0x1289,
	CE_REG_TEMP_LIMITS = 0x128A,
	CE_REG_LAST = 0x128F
};

/* CE_MODIFIED (added): per-module data of a Pylontech stack over Modbus (docs/rs485-modbus.md,
 * gcc/port/ce_menu.c CE_Mb_*). Nothing is sent to the battery until a client writes 1 (or 2, with
 * the serial numbers) to CE_REG_MOD_CMD; the CAN poll then sends one 0x4000000 (and 0x5000000),
 * at least 10 s after the last one. The client polls CE_REG_MOD_STATE, then reads the modules.
 * - CE_REG_MOD_CMD: write 1 / 2; reads 0. Other values: exception 3.
 * - CE_REG_MOD_STATE: CE_MODSTATE_.
 * - CE_REG_MOD_READS: +1 at every finished read (CE_MODSTATE_DONE, _PARTIAL, _NOANSWER).
 * - CE_REG_MOD_AGE_S: seconds since the last finished read; 0xFFFF never, 0xFFFE that long or longer.
 * - CE_REG_MOD_ANSWERED / _MASK: modules that sent all four frames in the last read: count, bits
 *   (bit 0 = module 1, the master).
 * - CE_REG_MOD_REPORTED: modules in the stack by the battery's 0x359; 0 unknown.
 * - CE_REG_MOD_MASTER_FW: the master's firmware version from 0x35E (0x0203 = 2.3); 0 unknown.
 * - CE_REG_MOD_DATA: module m at CE_REG_MOD_DATA + (m - 1) * 16: the 16 words of its 4 frames in
 *   frame order (Pylontech's units), word 8 (always 0 in the frame) = seconds since the module
 *   last answered (0xFFFF never), words 14 / 15 the error code high / low.
 * - CE_REG_MOD_SERIAL: module m at CE_REG_MOD_SERIAL + (m - 1) * 8: its 16-character serial
 *   number, 2 characters a register (first in the high byte); 0 = not read. */
enum {
	CE_REG_MOD_CMD = 0x1300,
	CE_REG_MOD_STATE = 0x1301,
	CE_REG_MOD_READS = 0x1302,
	CE_REG_MOD_AGE_S = 0x1303,
	CE_REG_MOD_ANSWERED = 0x1304,
	CE_REG_MOD_REPORTED = 0x1305,
	CE_REG_MOD_MASTER_FW = 0x1306,
	CE_REG_MOD_MASK = 0x1307,
	CE_REG_MOD_CTRL_LAST = 0x130F,
	CE_REG_MOD_DATA = 0x1500,
	CE_REG_MOD_DATA_LAST = 0x15FF,
	CE_REG_MOD_SERIAL = 0x1700,
	CE_REG_MOD_SERIAL_LAST = 0x177F
};

/* CE_REG_MOD_STATE */
enum {
	CE_MODSTATE_NEVER    = 0,   /* no read asked since the start */
	CE_MODSTATE_BUSY     = 1,   /* asked, not finished */
	CE_MODSTATE_DONE     = 2,   /* every module the battery reports answered */
	CE_MODSTATE_PARTIAL  = 3,   /* finished, but not every module answered */
	CE_MODSTATE_NOANSWER = 4,   /* no module answered */
	CE_MODSTATE_NOTPOSSIBLE = 5 /* battery type not Pylontech, or the CAN poll does not run (battery on RS485) */
};

/* CE_REG_SOFT_PHASE */
enum {
	CE_SOFTPHASE_OFF   = 0,
	CE_SOFTPHASE_BULK  = 1,   /* the battery's own limit */
	CE_SOFTPHASE_TAPER = 2,   /* 20, 10 or 5 A */
	CE_SOFTPHASE_BALANCING = 3,   /* the smallest current, the highest cell held at the target: time for the battery's balancer */
	CE_SOFTPHASE_REST  = 4    /* charging held at 0 A until the SOC has dropped */
};

/* CE_REG_SOFT_REST_REASON: what ended the charge */
enum {
	CE_SOFTREST_NONE     = 0,
	CE_SOFTREST_BALANCED = 1,   /* the lowest cell reached 3.450 V at the smallest current */
	CE_SOFTREST_TIME     = 2,   /* 2 hours at the top */
	CE_SOFTREST_CELL     = 3,   /* the highest cell went 20 mV over the target at the smallest current */
	CE_SOFTREST_BATTERY  = 4,   /* the battery set its charge limit to 0 A */
	CE_SOFTREST_MAXCELL  = 5,   /* the high-cell block of Cell Volt protections tripped */
	CE_SOFTREST_INVERTER = 6    /* the DSPs refused to charge (battery full) */
};

/* CE_REG_PROT_STATE */
enum {
	CE_PROTSTATE_ON          = 0x0001,   /* Cell Volt protections is switched on */
	CE_PROTSTATE_CHG_BLOCKED = 0x0002,   /* a high cell holds charging at 0 A */
	CE_PROTSTATE_DIS_BLOCKED = 0x0004,   /* a low cell holds discharging at 0 A (not in EPS operation) */
	CE_PROTSTATE_PAUSED      = 0x0008,   /* Pause Battery Current is on */
	CE_PROTSTATE_SOFT_ON     = 0x0010,   /* Soft charge is switched on */
	CE_PROTSTATE_SOFT_REST   = 0x0020,   /* Soft charge: the battery rests, charging is held at 0 A */
	CE_PROTSTATE_TEMP_ON     = 0x0040,   /* Cell Temp protections is switched on */
	CE_PROTSTATE_TEMP_COLD   = 0x0080,   /* the coldest cell holds charging at 0 A */
	CE_PROTSTATE_TEMP_HOT    = 0x0100    /* the hottest cell holds charging at 0 A */
};

/* Reply to Sofar's Modbus functions 0x42 ("passive mode" command) and 0x49 (heartbeat):
 * addr, fn, 02, <reasons>, <result>, CRC. A client reads the two data bytes as a 16-bit value:
 * hi = reasons, lo = result. docs/rs485-modbus.md.
 * Result (lo byte): what Sofar_ExecPassiveCmd returns for these functions (src = 0). Writes of the
 * same commands as holding registers (function 0x10, src = 1) return Modbus exception codes
 * instead (3, 7). */
enum {
	SOFAR_LO_BYTE_ACCEPT       = 0,
	SOFAR_LO_BYTE_INVALID_MODE = 1,   /* the work mode is not Passive */
	SOFAR_LO_BYTE_CRC_FAIL     = 2,
	SOFAR_LO_BYTE_BUSY         = 3,   /* see the reasons in the hi byte */
	SOFAR_LO_BYTE_INVALID_DATA = 4
};

/* Reasons (hi byte), sent with every reply. Bits 0..3 are the top half of status byte +0x42
 * that the DSPs report (g_invStatus, src/app/ilink_exchange.c); the ARM firmware only passes
 * them on. Bits 4..7 are the Community Edition's (gcc/port/ce_menu.c, CE_BlockReasonBits): its
 * per-cell protections (the battery's highest / lowest cell is beyond its limit, charging /
 * discharging is blocked until it is back) and Pause Battery Current (both directions held at
 * 0 A), and the rest of Soft charge (charging held at 0 A after a full charge until the SOC has
 * dropped). Charge or discharge commands in a held direction are then answered BUSY, as for a full /
 * empty battery, and the mode is still taken over. These four bits are sent only for a hold of
 * the direction the passive mode asks for (after the command of the request), and only in the
 * work mode Passive: charge -> HIGH / PAUSED / SOFT_REST, discharge -> LOW / PAUSED, auto -> all, standby ->
 * none (src/app/passive_ctrl.c, CE_PassiveReasonBits). */
enum {
	SOFAR_BUSY_HI_BYTE_REASON_CHARGE_ENABLED               = 0x01,
	SOFAR_BUSY_HI_BYTE_REASON_DISCHARGE_ENABLED            = 0x02,
	SOFAR_BUSY_HI_BYTE_REASON_BAT_FULL_CHARGE_DISABLED     = 0x04,
	SOFAR_BUSY_HI_BYTE_REASON_BAT_EMPTY_DISCHARGE_DISABLED = 0x08,
	SOFAR_BUSY_HI_BYTE_REASON_BAT_CELL_PROTECT_HIGH        = 0x10,   /* CE_MODIFIED (added): Community Edition */
	SOFAR_BUSY_HI_BYTE_REASON_BAT_CELL_PROTECT_LOW         = 0x20,   /* CE_MODIFIED (added): Community Edition */
	SOFAR_BUSY_HI_BYTE_REASON_BAT_PAUSED                   = 0x40,   /* CE_MODIFIED (added): Community Edition */
	SOFAR_BUSY_HI_BYTE_REASON_BAT_SOFT_REST                = 0x80    /* CE_MODIFIED (added): Community Edition, Soft charge: the battery rests after a full charge */
};

/* Constants of the RTOS and of FatFs, for the files that do not include their headers (the same
 * values as in ucos_ii.h and fatfs/ff.h; not for files that include ff.h). */
#ifndef OS_TIMEOUT
#define OS_TIMEOUT          10
#endif
#ifndef FA_READ
#define FA_READ             0x01
#define FA_WRITE            0x02
#define FA_CREATE_ALWAYS    0x08
enum { FR_OK = 0, FR_EXIST = 8 };
#endif

#endif
