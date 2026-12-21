/* include/me3k/modbus.h - RS485 (UART3) / UART0 (Wi-Fi module): Modbus slave, Sofar functions, the external meter.
 * The prototypes of the functions defined in the files named below, with the types of their
 * definitions. Each C file includes the headers of the functions it defines, so the compiler
 * checks prototype and definition. A new function gets its prototype here, not an extern
 * declaration in the C files that call it. At the end: the global data of the subsystem with
 * plain C types, by address (most of it has no C definition: the build places it at its
 * address in the original image, config/symbols.txt). */
#ifndef ME3K_MODBUS_H
#define ME3K_MODBUS_H

#include <stdint.h>

/* ---- src/app/ee_default.c ---- */
void ModbusAddr_Default(void);

/* ---- src/app/ee_load.c ---- */
void ModbusAddr_Load(void);

/* ---- src/app/ee_misc.c ---- */
/* the FC 0x38 block: length at EEPROM 0xB00 (<= 100), data at 0xB01 */
void Fc38Block_Load(void);
/* Modbus master: send "read holding registers" (FC 3) on RS485 (UART3) */
void Rs485_SendReadRegs(uint8_t addr, uint16_t reg, uint8_t *buf, uint8_t n);
/* RS485 settings, EEPROM 0x1380 (mirror 0x5380): valid marker 0xA5 at [8] and a known baud rate */
void Rs485Cfg_Load(void);

/* ---- src/app/ee_save.c ---- */
void ModbusAddr_Save(void);
void Rs485Cfg_Save(void);

/* ---- src/app/gen_simple.c ---- */
void SofarFc36Value_Default(void);

/* ---- src/app/mbinfo_clear.c ---- */
void MbInfoRegs_Clear(void);

/* ---- src/app/menu_comm.c ---- */
void Comm_ApplyAddr(void);
/* 9600 / 19200 / 38400 / 57600 / 115200 */
void Comm_ApplyBaud(void);
void Comm_ApplyDataBits(void);
void Comm_ApplyParity(void);
void Comm_ApplyStopBits(void);

/* ---- src/app/meter.c ---- */
uint8_t Meter_ReplyCtRatio(const uint8_t *rx);
/* FC 3 reply with two registers: the power as a big-endian float */
uint8_t Meter_ReplyFloatPower(const uint8_t *rx);
/* check address / function code 3 and dispatch on the byte count */
uint8_t Meter_CheckReply(const uint8_t *req, const uint8_t *rx);
/* reply timeout: meter lost */
void Meter_ReplyTimeout(void);
/* meter protocol by type */
void Meter_SetProtocol(void);
uint8_t Meter_CheckReply2(const uint8_t *req, const uint8_t *rx);
uint8_t Meter_ReplyCtRatio2(const uint8_t *rx);
/* 4-byte float reply (power, already in kW*10?): power = ratio value, g_meterPowerW = (power + 5) / 10 */
uint8_t Meter_ReplyFloatKw(const uint8_t *rx);
/* probe the RS485 meter: read holding register 0x000B of slave 1; 0x55 = it answers 0x00A6 (meter model id), ... */
uint8_t Meter_Probe(void);

/* ---- src/app/meter_ctrl.c ---- */
/* Meter Control OK: 0x55 = on, 0xAA = off */
void MeterCtrl_Apply(void);

/* ---- src/app/misc_small.c ---- */
/* collect bytes from Uart3_GetByte until it reports none; returns the count */
uint8_t Rs485_CollectRx(uint8_t *dst);
/* Sofar FC 0x21 data: product serial number (14) and 4 bytes to g_versionEe16 */
void Sofar_Fn21_StoreSerial(uint8_t *d);
/* one byte to UART0 */
void Uart0_PutByte(uint8_t c);

/* ---- src/app/modbus_check.c ---- */
/* returns 0 if the CRC stored after len bytes matches, 1 otherwise. */
uint8_t Modbus_CrcMismatch(const uint8_t *buf, uint8_t len);

/* ---- src/app/modbus_crc.c ---- */
/* CRC-16/Modbus over usDataLen bytes; returns (hi << 8) | lo (hi is sent first). */
uint16_t Modbus_CRC16(const uint8_t *puchMsg, uint8_t usDataLen);

/* ---- src/app/modbus_dispatch.c ---- */
uint8_t Modbus_SlaveDispatch(uint8_t *rx, uint8_t *tx);
/* the full function set: deferred RS485 replies (Task09) and the Wi-Fi module (Uart0_HandleFrame): no g_modbusNoReply, no remote-alive marking; ... */
uint8_t Modbus_SlaveDispatchFull(uint8_t *rx, uint8_t *tx);
/* answer one received RS485 Modbus frame: dispatch, then send the reply on UART3 unless it is empty, 0xFF ... */
uint8_t Rs485_HandleFrame(void);

/* ---- src/app/modbus_fn04.c ---- */
/* FC 0x04 read input registers: 0x1000.. DSP parameter blocks 0x30..0x3B (16 registers each), 0x2000.. ... */
uint8_t Modbus_Fn04_Handler(uint8_t *rx, uint8_t *tx);
/* FC 0x13 write registers: 0x1000.. DSP parameter blocks 0x30..0x3B (0x10B0 = the battery settings: also ... */
uint8_t Sofar_Fn13_WriteDspParams(uint8_t *rx, uint8_t *tx);
/* FC 0x03 read holding registers 0x200..0x255 (g_mbInfoRegs, with the energy and status values refreshed ... */
uint8_t Modbus_Fn03_ReadRegs(uint8_t *rx, uint8_t *tx);
/* Sofar FC 0x50: energy history (0x6000 hours, 0x6001 days, 0x6002 months, 0x6003 total, 0x6004 years (n or ... */
uint8_t Sofar_Fn50_EnergyHistory(uint8_t *rx, uint8_t *tx);

/* ---- src/app/modbus_fn10.c ---- */
uint8_t Modbus_Fn10_Handler(uint8_t *req, uint8_t *resp);

/* ---- src/app/modbus_readholding.c ---- */
uint8_t Modbus_ReadHoldingReg(uint16_t *val, uint16_t reg);

/* ---- src/app/modbus_settime.c ---- */
uint8_t Modbus_Fn02_Handler(const uint8_t *rx);

/* ---- src/app/modbus_sofar_fn.c ---- */
/* FC 0x42 "passive mode": frame = addr 42 CMDhi CMDlo VALhi VALlo CRC CRC. Reply: addr 42 02 <reasons> ... */
uint8_t Sofar_Fn42_PassiveCmd(uint8_t *req, uint8_t *resp);
/* FC 0x49 heartbeat: frame = addr 49 22 01 22 02 CRC CRC (Sofar2mqtt sends this every 9 s). */
uint8_t Sofar_Fn49_Heartbeat(uint8_t *req, uint8_t *resp);
/* command: set g_stateFlags.b4 bit 1, echo the request */
uint8_t Sofar_Fn34_ClearEvents(uint8_t *req, uint8_t *resp);
/* command: set g_sysFlags.b1 bit 3 and g_stateFlags.b4 bit 0, echo the request */
uint8_t Sofar_Fn33_ClearProduction(uint8_t *req, uint8_t *resp);
/* command: reset the energy counters (copies the totals into the saved bases), echo */
uint8_t Sofar_Fn31_ClearEnergy(uint8_t *req, uint8_t *resp);
/* command: set g_sysFlags.b1 bit 3 and g_stateFlags bit 6, echo */
uint8_t Sofar_Fn30_ClearAll(uint8_t *req, uint8_t *resp);
/* command ILink_CountryDefaultsLocked, echo on success */
uint8_t Sofar_Fn32_CountryDefaults(uint8_t *req, uint8_t *resp);

/* ---- src/app/modbus_sofar_fn2.c ---- */
/* FC 0x48: read the 16-bit value g_sofarFc47Value */
uint8_t Sofar_Fn48_Handler(uint8_t *req, uint8_t *resp);
/* FC 0x45: read the byte g_sofarFc46Value */
uint8_t Sofar_Fn45_Handler(uint8_t *req, uint8_t *resp);
/* FC 0x62: read up to 44 registers from one of six 0x40-register blocks at 0xA0B0..0xA21B */
uint8_t Sofar_Fn62_BatModules(uint8_t *req, uint8_t *resp);
/* FC 0x03 for the extended register map: up to 149 registers, exception 0x83 on error */
uint8_t Modbus_Fn03_ReadRegsExt(uint8_t *resp, uint16_t reg, uint16_t cnt);

/* ---- src/app/modbus_sofar_fn3.c ---- */
/* FC 0x38: addr 38 xx xx n <n bytes> crc: store n bytes in g_watchedEventCodes, save, echo */
uint8_t Sofar_Fn38_SetWatchedEvents(uint8_t *req, uint8_t *resp);
/* FC 0x39: set the Modbus address (1 byte at [5], <= 99), no reply */
uint8_t Sofar_Fn39_SetAddress(uint8_t *req, uint8_t *resp);
/* FC 0x44: set g_sofarFc44Value (EEPROM 0x2A) to [5] = 10..15, echo */
uint8_t Sofar_Fn44_Handler(uint8_t *req, uint8_t *resp);
/* FC 0x41: EPS mode, [6..7] = 0x0055 enables, anything else disables (0xAA); echo 10 */
uint8_t Sofar_Fn41_SetEpsMode(uint8_t *req, uint8_t *resp);
/* FC 0x43: language [5] < 10, echo */
uint8_t Sofar_Fn43_SetLanguage(uint8_t *req, uint8_t *resp);
/* FC 0x46: g_sofarFc46Value (EEPROM 0x2B) = [5] <= 7, echo */
uint8_t Sofar_Fn46_Handler(uint8_t *req, uint8_t *resp);
/* FC 0x47: g_sofarFc47Value (EEPROM 0x2E) = [4..5] <= 500 or 0xAAAA, echo */
uint8_t Sofar_Fn47_Handler(uint8_t *req, uint8_t *resp);
/* FC 0x36: g_sofarFc36Value (EEPROM 0x27) = [5], echo */
uint8_t Sofar_Fn36_Handler(uint8_t *req, uint8_t *resp);
/* FC 0x01 from the service address 0x88: DSP link commands 0x42 / 0x41 / 0x61 / 0x62 */
uint8_t Sofar_Fn01_DspSetting(uint8_t *req);
/* FC 0x37: read back the 100-byte block of FC 0x38 (unused bytes 0xFF) */
uint8_t Sofar_Fn37_GetWatchedEvents(uint8_t *req, uint8_t *resp);
/* FC 0x35: read g_sofarFc36Value */
uint8_t Sofar_Fn35_Handler(uint8_t *req, uint8_t *resp);
/* FC 0x21: write registers 0x2000..0x200F (data handed to Sofar_Fn21_StoreSerial), echo */
uint8_t Sofar_Fn21_WriteSerial(uint8_t *req, uint8_t *resp);
/* FC 0x07: write registers 0x3000..0x301F = DSP parameter block 0x3A, echo */
uint8_t Sofar_Fn07_WriteParam3A(uint8_t *req, uint8_t *resp);
/* FC 0x51: write one of the settings blocks 0x6000..0x6004, echo */
uint8_t Sofar_Fn51_SetEnergyHistory(uint8_t *req, uint8_t *resp);
/* FC 0x40: set the country code [5] (some codes are refused; codes 1/15/23/32 and 50..99 become 0x83 unless ... */
uint8_t Sofar_Fn40_SetCountry(uint8_t *req, uint8_t *resp);
/* FC 0x60: read a record from the SD card logs: register 0x7000 / 0x7002 (48 bytes) or 0x7001 (62 bytes); 1 ... */
uint8_t Sofar_Fn60_ReadSdRecord(uint8_t *req, uint8_t *resp);

/* ---- src/app/modbus_writeholding.c ---- */
uint8_t Modbus_WriteHoldingReg(uint16_t reg, uint16_t val);

/* ---- src/app/modbus_writeregs.c ---- */
uint8_t Modbus_WriteRegs(uint8_t *rx, uint8_t *tx);

/* ---- src/app/passive_ctrl.c ---- */
uint8_t Sofar_ExecPassiveCmd(uint16_t cmd, int16_t value, uint8_t src);

/* ---- src/app/sofar_fn61.c ---- */
/* Sofar FC 0x61 (registers 0xA070..0xA083): time stamp (packed binary), BMS and Pylon battery data */
uint8_t Sofar_Fn61_BatteryData(uint8_t *rx, uint8_t *tx);

/* ---- src/app/sofar_fn63.c ---- */
uint8_t Sofar_Fn63_BatClusters(uint8_t *rx, uint8_t *tx);
/* Sofar FC 0x63 reply: record [g][k] as big-endian registers */
uint8_t Sofar_Fn63_Record(uint8_t *rx, uint8_t *tx, uint8_t g, uint8_t k);
/* Sofar FC 0x62 reply: record b as big-endian registers */
uint8_t Sofar_Fn62_Record(uint8_t *rx, uint8_t *tx, uint8_t b);

/* ---- src/app/sys_helpers.c ---- */
void Uart0_SendAt(void);
void Uart0_AtPoll(void);
uint8_t Uart0_HandleFrame(void);

/* ---- src/app/sys_misc2.c ---- */
/* default for the FC 0x38 block: length 2, data 0C 38, rest 0; saved at 0xB00 */
void Fc38Block_Default(void);

/* ---- src/app/tick_timers.c ---- */
/* RS485 receive timeout: back to the idle state when it runs out */
void Rs485_RxTimeoutTick(void);

/* ---- src/app/uart0_rx.c ---- */
void Uart0_RxFrame(void);
/* RS485 (UART3) receive: the same frame assembly for our Modbus address, 0x88 or the broadcast address 0; a ... */
void Rs485_RxFrame(void);

/* ---- src/app/uart0_timeout.c ---- */
void Uart0Timeout_Nop(void);
void Uart0Timeout_Reinit(void);
void Uart0Timeout_Init(void);

/* ---- src/app/uart_getbyte.c ---- */
uint8_t Uart3_GetByte(uint8_t *c);
uint8_t Uart0_GetByte(uint8_t *c);

/* ---- src/app/uart_ring.c ---- */
/* UART1 line error callback (ignored) */
void UART1_IntErr(uint8_t bLSErrType);
/* UART1 receive callback: bytes to the rx ring, then wake the internal link task */
void UART1_IntReceive(void);
/* UART3 line error callback (ignored) */
void UART3_IntErr(uint8_t bLSErrType);
/* UART3 receive callback */
void UART3_IntReceive(void);
/* UART3 (RS485) with the configured line settings */
void Uart3_SetupFromSettings(void);
/* UART3 (RS485) 9600 8N1 */
void Uart3_SetupDefault(void);
/* UART3 UART_IntTransmit; drops the RS485 driver enable when done */
void Uart3_IntTransmit(void);
/* UART0 line error callback: stop here */
void UART0_IntErr(uint8_t bLSErrType);
/* UART0 receive callback */
void UART0_IntReceive(void);
/* UART0 9600 8N1, interrupt driven */
void Uart0_Setup(void);
/* UART0 UART_IntTransmit */
void Uart0_IntTransmit(void);

/* g_rs485Cfg: the RS485 line settings, EEPROM 0x1380 (12 bytes); the layout of NXP's UART_CFG_Type */
typedef struct {
	uint32_t baud;
	uint8_t parity, dataBits, stopBits, r7;
	uint8_t valid;                  /* +8 0xA5 */
} Rs485Cfg_t;

/* g_meterScale: the external meter's reading and scale */
typedef struct {
	uint8_t b0[8];
	float power;                    /* +0x08 */
	uint16_t ratio;                 /* +0x0C */
} MeterScale_t;
/* g_meterProto: the protocol of the external energy meter */
typedef struct MeterCfg {
	uint8_t addr;                   /* +0 Modbus address of the meter */
	uint8_t n1;                     /* +1 register count, request 0xA0 */
	uint8_t n2;                     /* +2 register count, request 0xA1 */
	uint8_t b3;                     /* +3 */
	uint16_t reg1;                  /* +4 first register, request 0xA0 */
	uint16_t reg2;                  /* +6 first register, request 0xA1 */
	uint16_t f8;                    /* +8 */
	uint16_t pad;
	void (*tx)(struct MeterCfg *cfg, uint8_t req);   /* +0x0C */
	uint8_t (*rx)(const uint8_t *req, const uint8_t *rx);  /* +0x10 */
} MeterCfg_t;
/* src/app/meter.c: one step of the meter polling */
void Meter_PollStep(MeterCfg_t *cfg);

/* g_mbReg0239_HSTemp: a view of the info registers from 0x239 on: +0..+3 registers
 * 0x239..0x23C, alarm[] the BMS alarm registers from 0x23D (an own symbol in config/symbols.txt) */
typedef struct { uint16_t a[4]; uint16_t alarm[8]; } MbReg0239_t;

/* The live data registers, function 0x03 (docs/rs485-modbus.md): numbers as a client sends them,
 * INFO_REG(INFOREG_SOC) is the register's word in g_mbInfoRegs, INFO_REG_S the same as int16_t */
enum {
	INFOREG_FIRST           = 0x200,
	INFOREG_STATE           = 0x200,   /* INVSTATE_* */
	INFOREG_FAULT1          = 0x201,   /* fault message lists 1..5 */
	INFOREG_FAULT2          = 0x202,
	INFOREG_FAULT3          = 0x203,
	INFOREG_FAULT4          = 0x204,
	INFOREG_FAULT5          = 0x205,
	INFOREG_GRID_V          = 0x206,   /* 0.1 V */
	INFOREG_GRID_I          = 0x207,   /* 0.01 A */
	INFOREG_GRID_B_V        = 0x208,   /* 0x208..0x20B: three-phase models */
	INFOREG_GRID_B_I        = 0x209,
	INFOREG_GRID_C_V        = 0x20A,
	INFOREG_GRID_C_I        = 0x20B,
	INFOREG_GRID_FREQ       = 0x20C,   /* 0.01 Hz */
	INFOREG_BATT_POWER      = 0x20D,   /* 0.01 kW, + = charge */
	INFOREG_BATT_V          = 0x20E,   /* 0.01 V */
	INFOREG_BATT_I          = 0x20F,   /* 0.01 A, + = charge */
	INFOREG_SOC             = 0x210,   /* % */
	INFOREG_BATT_TEMP       = 0x211,   /* C */
	INFOREG_GRID_POWER      = 0x212,   /* 0.01 kW, + = export */
	INFOREG_LOAD_POWER      = 0x213,   /* 0.01 kW */
	INFOREG_INV_POWER       = 0x214,   /* 0.01 kW, inverter AC side */
	INFOREG_PV_POWER        = 0x215,   /* 0.01 kW, generation */
	INFOREG_EPS_V           = 0x216,   /* 0.1 V */
	INFOREG_EPS_POWER       = 0x217,   /* 0.01 kW */
	INFOREG_PV_TODAY        = 0x218,   /* 0x218..0x21B: 0.01 kWh */
	INFOREG_SOLD_TODAY      = 0x219,   /* sold to the grid */
	INFOREG_BOUGHT_TODAY    = 0x21A,   /* bought from the grid */
	INFOREG_LOAD_TODAY      = 0x21B,
	INFOREG_PV_TOTAL_HI     = 0x21C,   /* _HI / _LO: 32 bits, kWh */
	INFOREG_PV_TOTAL_LO     = 0x21D,
	INFOREG_SOLD_TOTAL_HI   = 0x21E,
	INFOREG_SOLD_TOTAL_LO   = 0x21F,
	INFOREG_BOUGHT_TOTAL_HI = 0x220,
	INFOREG_BOUGHT_TOTAL_LO = 0x221,
	INFOREG_LOAD_TOTAL_HI   = 0x222,
	INFOREG_LOAD_TOTAL_LO   = 0x223,
	INFOREG_CHG_TODAY       = 0x224,   /* 0x224..0x229: battery charge / discharge (Sofar: reserved) */
	INFOREG_DISCHG_TODAY    = 0x225,
	INFOREG_CHG_TOTAL_HI    = 0x226,
	INFOREG_CHG_TOTAL_LO    = 0x227,
	INFOREG_DISCHG_TOTAL_HI = 0x228,
	INFOREG_DISCHG_TOTAL_LO = 0x229,
	INFOREG_WAIT            = 0x22A,   /* countdown (reconnect wait) */
	INFOREG_ALERTS          = 0x22B,   /* INVALERT_* */
	INFOREG_BATT_CYCLES     = 0x22C,
	INFOREG_BUS_V           = 0x22D,
	INFOREG_LLC_V           = 0x22E,   /* LLC bus voltage */
	INFOREG_BUCK_I          = 0x22F,
	INFOREG_GRID_R_V        = 0x230,   /* 0x230..0x235: 0.1 V, 0.01 A */
	INFOREG_GRID_R_I        = 0x231,
	INFOREG_GRID_S_V        = 0x232,
	INFOREG_GRID_S_I        = 0x233,
	INFOREG_GRID_T_V        = 0x234,
	INFOREG_GRID_T_I        = 0x235,
	INFOREG_PV_I            = 0x236,   /* 0.01 A, generation */
	INFOREG_SOH             = 0x237,   /* g_bms.soh, put there when a client reads (Sofar: reserved) */
	INFOREG_INNER_TEMP      = 0x238,   /* C */
	INFOREG_HEATSINK_TEMP   = 0x239,   /* C */
	INFOREG_COUNTRY         = 0x23A,   /* g_countryCode */
	INFOREG_DC_I            = 0x23B,   /* DC current component, mA */
	INFOREG_DC_V            = 0x23C,   /* DC voltage component, 0.1 V */
	INFOREG_BATT_FAULT1     = 0x23D,   /* battery fault messages 1..5 */
	INFOREG_BATT_FAULT2     = 0x23E,
	INFOREG_BATT_FAULT3     = 0x23F,
	INFOREG_BATT_FAULT4     = 0x240,
	INFOREG_BATT_FAULT5     = 0x241,
	INFOREG_ARM_FAULTS      = 0x242,   /* ARMFAULT_* */
	INFOREG_RUN_MIN_TODAY   = 0x243,   /* generation time today, minutes */
	INFOREG_RUN_HOURS_HI    = 0x244,   /* total generation time, hours */
	INFOREG_RUN_HOURS_LO    = 0x245,
	INFOREG_DSP_TODAY       = 0x246,   /* 0x246..0x255: the DSPs' eight "today" energy counters, 32 bits each */
	INFOREG_LAST            = 0x255,   /* the last one a client can read */
	INFOREG_COUNT           = 88       /* words of g_mbInfoRegs: 0x200..0x257 */
};
#define INFO_REG(r)     (g_mbInfoRegs[(r) - INFOREG_FIRST])
#define INFO_REG_S(r)   (((int16_t *)g_mbInfoRegs)[(r) - INFOREG_FIRST])

/* Modbus frames of the slave (RS485 and UART0) */
enum {
	MB_HEAD_LEN        = 6,      /* address, function, register (2), count or value (2) */
	MB_REQ_LEN         = 8,      /* a request without data: the head and the CRC; the functions that
	                              * set something answer by sending it back */
	MB_READ_MAX_REGS   = 97,     /* what fits in the 200-byte reply buffers: 3 + 2 * 97 + 2 = 199 */
	MB_REPLY_UNHANDLED = 0xFF,   /* reply length of the dispatchers: no handler with a reply ran */
	MB_RX_DATA_MAX     = 120,    /* longest rest of a request behind its head, with the CRC */
	MB_RX_TIMEOUT      = 50,     /* 10 ms ticks after the last byte: the frame is given up */
	MB_ACTIVITY_S      = 30      /* seconds the icon of a port stays after a frame (g_rs485ActivityTimer,
	                              * g_uart0ActivityTimer) */
};

/* g_rs485RxState, g_uart0RxState: the byte of the frame that comes next */
enum {
	MBRX_ADDR   = 0,   /* idle: waits for a frame with an address of ours */
	MBRX_FN     = 1,
	MBRX_REG_HI = 2,
	MBRX_REG_LO = 3,
	MBRX_CNT_HI = 4,
	MBRX_CNT_LO = 5,
	MBRX_DATA   = 6    /* the rest, up to the CRC */
};

/* bytes of the energy history blocks: functions 0x50, 0x51 and 0x60 */
enum {
	MBLEN_ENERGY_HOURS  = 24 * 2,
	MBLEN_ENERGY_DAYS   = 31 * 2,
	MBLEN_ENERGY_MONTHS = 12 * 4,
	MBLEN_ENERGY_TOTAL  = 4,       /* also one year */
	MBLEN_ENERGY_YEARS  = 20 * 4
};

/* g_meterType: which registers the external meter has (Meter_Probe) */
enum {
	METERTYPE_NONE     = 0,      /* Meter Control switched off */
	METERTYPE_MODEL_A6 = 0x55,   /* answers model id 0xA6: CT ratio at 8, power at 0x2004 */
	METERTYPE_OTHER    = 0x5A,   /* any other id: CT ratio at 6, power at 0x2012 */
	METER_REPLY_TMO    = 5       /* g_stateFlags.meterTmo: seconds without a reply until the meter is lost */
};

/* ---- data (RAM / flash addresses and notes from config/symbols.txt) ---- */
/* uint16_t[88] test values for the Modbus info registers (InfoRegs_LoadStartValues) */
extern const uint16_t k_mbTestRegs[88];   /* 0x59E04 */
/* Modbus CRC high-byte table (const, flash) */
extern const uint8_t auchCRCHi[256];   /* 0x5A124 */
/* Modbus CRC low-byte table (const, flash) */
extern const uint8_t auchCRCLo[256];   /* 0x5A224 */
extern uint8_t g_rs485RxIdx;   /* 0x10000002 */
/* length of the RS485 Modbus reply (0xFF / 0 = none); reply length */
extern uint8_t g_rs485ReplyLen;   /* 0x10000003 */
/* ticks; reloaded to 50 per received byte */
extern uint8_t g_rs485RxTimeout;   /* 0x10000004 */
/* receive state 0..6 */
extern uint8_t g_rs485RxState;   /* 0x10000005 */
/* cluster count seen on the Sofar CAN */
extern uint8_t g_sofarCanClusterCnt;   /* 0x10000421 */
/* g_sofarCanClusterCnt of the previous period */
extern uint8_t g_sofarCanClusterCntLast;   /* 0x10000422 */
/* meter polling counter; meter poll phase: 0 = request 0xA0, 1..59 = request 0xA1 */
extern uint8_t g_meterProbeCnt;   /* 0x10000872 */
extern Rs485Cfg_t g_rs485Cfg;   /* 0x10000EAC RS485 line settings (Rs485Cfg_t above) */
extern uint16_t g_mbInfoRegs[];   /* 0x1000153C the Modbus info registers 0x200..0x257 (88 words): register r at [r - 0x200] */
extern MbReg0239_t g_mbReg0239_HSTemp;   /* 0x100015AE SOFAR_REG_HSTEMP and the BMS alarm registers */
extern MeterScale_t g_meterScale;   /* 0x100016AC the meter's power and scale */
extern uint8_t g_rs485RxBuf[150];   /* 0x10004D38 */
/* 200 bytes */
extern uint8_t g_rs485TxBuf[200];   /* 0x10004DCE */
/* uint8_t 0..2 or 0xAA set by FC 0x36, read by FC 0x35 (only stored); EEPROM 0x27 */
extern uint8_t g_sofarFc36Value;   /* 0x2007C0A3 */
/* own RS485 slave address (menu "RS485 Address") */
extern uint8_t g_modbusAddr;   /* 0x2007C0A5 */
/* uint8_t 10..15 set by Sofar FC 0x44 (only stored and echoed); EEPROM 0x2A */
extern uint8_t g_sofarFc44Value;   /* 0x2007C0EB */
/* uint8_t <= 7 set by FC 0x46, read by FC 0x45 (only stored); EEPROM 0x2B */
extern uint8_t g_sofarFc46Value;   /* 0x2007C0EC */
/* uint16_t <= 500 or 0xAAAA set by FC 0x47, read by FC 0x48 (only stored); EEPROM 0x2E */
extern uint16_t g_sofarFc47Value;   /* 0x2007C0F6 */
/* uint8_t Meter Control: 0xAA = off, no external meter (Task07 runs the Modbus slave), 0x55 = on
 * (Meter_PollStep asks the meter), else RS485 is silent; EEPROM 0x1307, copy 0x5307 */
extern uint8_t g_meterCtrl;   /* 0x2007C179 */
extern int16_t g_meterPowerW;   /* 0x2007C17A power from the external meter, W (signed) */
extern uint8_t g_unk_2007c17c;   /* 0x2007C17C only cleared (meter_ctrl.c), never set or read */
/* meter type 0x55 / 0x5A */
extern uint8_t g_meterType;   /* 0x2007C17D */
/* set to 30 on a UART0 frame: the Wi-Fi logo on the status line (k_iconWifi) */
extern uint8_t g_uart0ActivityTimer;   /* 0x2007C188 */
/* set to 30 on a RS485 frame (status icon) */
extern uint8_t g_rs485ActivityTimer;   /* 0x2007C189 */
/* data bytes received */
extern uint8_t g_uart0RxIdx;   /* 0x2007C1FB */
/* UART0 reply length; data length after the header */
extern uint8_t g_uart0TxLen;   /* 0x2007C1FC */
/* UART0 receive timeout counter */
extern uint8_t g_uart0RxTimeout;   /* 0x2007C1FD */
/* UART0 receive state */
extern uint8_t g_uart0RxState;   /* 0x2007C1FE */
extern uint8_t g_uart0SilentPolls;   /* 0x2007C1FF */
/* set by Modbus_SlaveDispatch for unsupported function codes */
extern uint8_t g_modbusNoReply;   /* 0x2007C200 */
/* last holding register written (0xFFFF after an error); the low half of a 32-bit pair must follow
 * its high half */
extern uint16_t g_mbLastWriteReg;   /* 0x2007C202 */
extern uint8_t g_sysInfoRefreshCnt;   /* 0x2007C2F4 */
/* UART0 frame */
extern uint8_t g_uart0RxBuf[];   /* 0x2007E708 */
/* UART0 reply */
extern uint8_t g_uart0TxBuf[200];   /* 0x2007E79E */
extern MeterCfg_t g_meterProto;   /* 0x20080748 the meter protocol (MeterCfg_t above) */

#endif
