/* External meter (Modbus master on RS485) replies, 0x22638..0x2279B. */
#include <stdint.h>
#include "me3k_enums.h"

#define u8  uint8_t
#define u16 uint16_t
#define s16 int16_t

extern int Modbus_CrcMismatch(const u8 *p, u16 len);

typedef struct {
	u8 b0[8];
	float power;        /* +0x08 */
	u16 ratio;          /* +0x0C */
} Meter_t;
extern Meter_t g_meterScale;   /* 0x100016AC */
extern s16 g_meterPowerW;   /* 0x2007C17A */

/* 0x22680 - FC 3 reply with one register: the CT ratio */
u8 Meter_CheckReply(const u8 *req, const u8 *rx);

u8 Meter_ReplyCtRatio(const u8 *rx)
{
	if (Modbus_CrcMismatch(rx, 5))
		return 1;
	g_meterScale.ratio = (rx[3] << 8) | rx[4];
	return 0;
}

/* 0x226A8 - FC 3 reply with two registers: the power as a big-endian float */
u8 Meter_ReplyFloatPower(const u8 *rx)
{
	union { u8 b[4]; float f; } u;
	if (Modbus_CrcMismatch(rx, 7))
		return 1;
	u.b[0] = rx[6];
	u.b[1] = rx[5];
	u.b[2] = rx[4];
	u.b[3] = rx[3];
	g_meterScale.power = g_meterScale.ratio * u.f;
	g_meterPowerW = g_meterScale.power * 1000.0f + 5.0f;
	return 0;
}

/* 0x22638 - check address / function code 3 and dispatch on the byte count */
u8 Meter_CheckReply(const u8 *req, const u8 *rx)
{
	u8 r = 0;
	if (rx[0] == req[0] && rx[1] == 3)
	{
		if (rx[2] == req[2] * 2)
			r = Meter_ReplyFloatPower(rx);
		else if (rx[2] == req[1] * 2)
			r = Meter_ReplyCtRatio(rx);
		else
			r = 1;
	}
	else
		r = 1;
	return r;
}

typedef struct MeterCfg {
	u8 addr;            /* +0 Modbus address of the meter */
	u8 n1;              /* +1 register count, request 0xA0 */
	u8 n2;              /* +2 register count, request 0xA1 */
	u8 b3;              /* +3 */
	u16 reg1;           /* +4 first register, request 0xA0 */
	u16 reg2;           /* +6 first register, request 0xA1 */
	u16 f8;             /* +8 */
	u16 pad;
	void (*tx)(struct MeterCfg *cfg, u8 req);   /* +0x0C */
	u8 (*rx)(const u8 *req, const u8 *rx);      /* +0x10 */
} MeterCfg_t;
extern MeterCfg_t g_meterProto;   /* 0x20080748 */
extern u8 g_rs485TxBuf[];
extern void Rs485_SendReadRegs(u8 addr, u16 reg, u8 *buf, u8 n);
extern u8 g_meterType;           /* 0x2007C17D meter type: 0x55, 0x5A */
extern u8 Meter_CheckReply2(const u8 *req, const u8 *rx);   /* 0x5540C */

typedef struct {
	u8 b0[0x1A];
	u16 meterTmo;       /* +0x1A meter reply timeout */
} Flags14b0_t;
extern Flags14b0_t g_stateFlags;   /* 0x100014B0 */
typedef struct {
	u8 b0[0x47];
	struct { u8 f0 : 3; u8 meterLost : 1; u8 f4 : 4; } b47;
} Status14d6_t;
extern Status14d6_t g_invStatus;   /* 0x100014D6 */

/* 0x22718 - send request 0xA0 / 0xA1 */
void Meter_SendRequest(MeterCfg_t *cfg, u8 req)
{
	u8 addr = cfg->addr;
	u16 reg;
	u8 n;
	switch (req)
	{
	case 0xA0:
		reg = cfg->reg1;
		n = cfg->n1;
		Rs485_SendReadRegs(addr, reg, g_rs485TxBuf, n);
		break;
	case 0xA1:
		reg = cfg->reg2;
		n = cfg->n2;
		Rs485_SendReadRegs(addr, reg, g_rs485TxBuf, n);
		break;
	default:
		break;
	}
}

/* 0x22760 - reply timeout: meter lost */
void Meter_ReplyTimeout(void)
{
	if (g_stateFlags.meterTmo)
	{
		g_stateFlags.meterTmo--;
		if (g_stateFlags.meterTmo == 0)
		{
			g_invStatus.b47.meterLost = 1;
			g_meterPowerW = 0;
		}
	}
}

/* 0x2279C - meter protocol by type */
void Meter_SetProtocol(void)
{
	if (g_meterType == 0x55)
	{
		g_meterProto.addr = 1;
		g_meterProto.n1 = 1;
		g_meterProto.n2 = 2;
		g_meterProto.b3 = 12;
		g_meterProto.reg1 = 8;
		g_meterProto.reg2 = 0x2004;
		g_meterProto.f8 = 0x4000;
		g_meterProto.tx = Meter_SendRequest;
		g_meterProto.rx = Meter_CheckReply;
	}
	else if (g_meterType == 0x5A)
	{
		g_meterProto.addr = 1;
		g_meterProto.n1 = 1;
		g_meterProto.n2 = 2;
		g_meterProto.b3 = 4;
		g_meterProto.reg1 = 6;
		g_meterProto.reg2 = 0x2012;
		g_meterProto.f8 = 0x101E;
		g_meterProto.tx = Meter_SendRequest;
		g_meterProto.rx = Meter_CheckReply2;
	}
	else
	{
		g_meterProto.addr = 1;
		g_meterProto.n1 = 1;
		g_meterProto.n2 = 2;
		g_meterProto.b3 = 12;
		g_meterProto.reg1 = 8;
		g_meterProto.reg2 = 0x2004;
		g_meterProto.f8 = 0x4000;
		g_meterProto.tx = Meter_SendRequest;
		g_meterProto.rx = Meter_CheckReply;
	}
	g_stateFlags.meterTmo = 5;
}

void __svc(0) OS_Svc(int op);
extern void OS_SetUnprivileged(void);
typedef struct { volatile uint32_t ISER[8]; } NVIC_T;
#define NVIC ((NVIC_T *)(0xE000E000UL + 0x0100UL))

/* CMSIS 5 __NVIC_EnableIRQ (inlined at -O0; __COMPILER_BARRIER = __schedule_barrier) */
static __inline void NVIC_EnableIRQ(int IRQn)
{
	if ((int32_t)(IRQn) >= 0)
	{
		__schedule_barrier();
		NVIC->ISER[(((uint32_t)IRQn) >> 5UL)] = (uint32_t)(1UL << (((uint32_t)IRQn) & 0x1FUL));
		__schedule_barrier();
	}
}

/* 0x22848 - critical section: op 4, enable IRQ 1 (TIMER0), CONTROL = 1 */
void Timer0Irq_EnablePriv(void)
{
	OS_Svc(2);
	OS_Svc(4);
	NVIC_EnableIRQ(1);
	OS_SetUnprivileged();
	OS_Svc(3);
}
/* 0x5540C: clone of Meter_CheckReply (tools/clonegen.py) */
u8 Meter_ReplyFloatKw(const u8 *rx);
u8 Meter_ReplyCtRatio2(const u8 *rx);
u8 Meter_CheckReply2(const u8 *req, const u8 *rx)
{
	u8 r = 0;
	if (rx[0] == req[0] && rx[1] == 3)
	{
		if (rx[2] == req[2] * 2)
			r = Meter_ReplyFloatKw(rx);
		else if (rx[2] == req[1] * 2)
			r = Meter_ReplyCtRatio2(rx);
		else
			r = 1;
	}
	else
		r = 1;
	return r;
}

/* 0x57EE0: clone of Meter_ReplyCtRatio (tools/clonegen.py) */
u8 Meter_ReplyCtRatio2(const u8 *rx)
{
	if (Modbus_CrcMismatch(rx, 5))
		return 1;
	g_meterScale.ratio = (rx[3] << 8) | rx[4];
	return 0;
}

/* 0x57E74 - 4-byte float reply (power, already in kW*10?): power = ratio * value,
 * g_meterPowerW = (power + 5) / 10 */
u8 Meter_ReplyFloatKw(const u8 *rx)
{
	union { u8 b[4]; float f; } u;
	if (Modbus_CrcMismatch(rx, 7))
		return 1;
	u.b[0] = rx[6];
	u.b[1] = rx[5];
	u.b[2] = rx[4];
	u.b[3] = rx[3];
	g_meterScale.power = g_meterScale.ratio * u.f;
	g_meterPowerW = (s16)(g_meterScale.power + 5.0f) / 10;
	return 0;
}

#include <string.h>
typedef struct os_event OS_EVENT;
extern u16 Modbus_CRC16(u8 *buf, u8 len);
extern void OSSemSet(OS_EVENT *pevent, u16 cnt, u8 *err);
extern void OSTimeDly(u16 ticks);
extern OS_EVENT *g_semTask07;
extern void Uart3_Send(void *uart, u8 *buf, u16 n);
extern u8 Rs485_CollectRx(u8 *dst);
extern u8 g_rs485RxBuf[150];
extern u8 g_meterCtrl;
extern u8 g_meterProbeCnt;           /* 0x10000872 meter poll phase: 0 = request 0xA0, 1..59 = request 0xA1 */

/* 0x55454 - probe the RS485 meter: read holding register 0x000B of slave 1; 0x55 = it answers
 * 0x00A6 (meter model id), 0 = other value, 1 = no / bad reply */
/* NOT 1:1 (Meter_Probe): bic-r1 bit-clear shape of g_invStatus (3 instructions) */
u8 Meter_Probe(void)
{
	u8 err;
	u8 len = 0;
	u8 buf[20] = {0};
	unsigned int reg, n, crc;
	u16 val;
	val = 0;
	reg = 11;
	n = 1;
	buf[len++] = 1;
	buf[len++] = 3;
	buf[len++] = reg >> 8;
	buf[len++] = reg;
	buf[len++] = n >> 8;
	buf[len++] = n;
	crc = Modbus_CRC16(buf, len);
	buf[len++] = crc >> 8;
	buf[len++] = crc;
	OSSemSet(g_semTask07, 0, &err);
	Uart3_Send((void *)0x4009C000, buf, len);
	OSTimeDly(15);
	memset(g_rs485RxBuf, 0, 150);
	len = Rs485_CollectRx(g_rs485RxBuf);
	if (len == 7) {
		if (Modbus_CrcMismatch(g_rs485RxBuf, 7))
			return 1;
		if (g_rs485RxBuf[0] != 1 || g_rs485RxBuf[1] != 3)
			return 1;
		g_invStatus.b47.meterLost = 0;
		len = g_rs485RxBuf[2];
		if (len != 2)
			return 1;
		if (g_rs485RxBuf[0] == 1 && g_rs485RxBuf[1] == 3 && g_rs485RxBuf[2] == 2)
			val = (g_rs485RxBuf[3] << 8) | g_rs485RxBuf[4];
		if (val == 0xA6)
			return 0x55;
		return 0;
	}
	return 1;
}

/* 0x55268 - meter polling step (meter enabled: g_meterCtrl == 0x55): detect the meter model
 * (up to 3 probes), then send request 0xA0 once and 0xA1 for the next 59 steps */
/* NO BIN MATCH, SAME EFFECT (Meter_PollStep): same size; bic-r1 bit-clear shape of g_invStatus (3 places); not NEAR only because regmap cannot size the indirect calls */
void Meter_PollStep(MeterCfg_t *cfg)
{
	u8 len;
	int want = 0;
	u8 i = 0;
	u8 r = 0;
	if (g_meterCtrl != SETTING_ON) {
		g_meterProbeCnt = 0;
		return;
	}
	for (i = 0; i < 3; i++) {
		r = Meter_Probe();
		if (r == 0x55) {
			g_invStatus.b47.meterLost = 0;
			g_meterType = 0x55;
			g_meterProto.addr = 1;
			g_meterProto.n1 = 1;
			g_meterProto.n2 = 2;
			g_meterProto.b3 = 12;
			g_meterProto.reg1 = 8;
			g_meterProto.reg2 = 0x2004;
			g_meterProto.f8 = 0x4000;
			g_meterProto.tx = Meter_SendRequest;
			g_meterProto.rx = Meter_CheckReply;
			break;
		} else if (r == 0) {
			g_meterProto.addr = 1;
			g_meterProto.n1 = 1;
			g_meterProto.n2 = 2;
			g_meterProto.b3 = 4;
			g_meterProto.reg1 = 6;
			g_meterProto.reg2 = 0x2012;
			g_meterProto.f8 = 0x101E;
			g_meterProto.tx = Meter_SendRequest;
			g_meterProto.rx = Meter_CheckReply2;
			g_invStatus.b47.meterLost = 0;
			g_meterType = 0x5A;
			break;
		}
	}
	if (g_meterProbeCnt < 60) {
		if (g_meterProbeCnt == 0) {
			cfg->tx(cfg, 0xA0);
			OSTimeDly(15);
			memset(g_rs485RxBuf, 0, 150);
			len = Rs485_CollectRx(g_rs485RxBuf);
			want = cfg->n1 * 2;
			if (len == want + 5) {
				if (cfg->rx((const u8 *)cfg, g_rs485RxBuf) == 0) {
					g_stateFlags.meterTmo = 5;
					g_meterProbeCnt++;
				}
			}
		} else {
			cfg->tx(cfg, 0xA1);
			OSTimeDly(15);
			memset(g_rs485RxBuf, 0, 150);
			len = Rs485_CollectRx(g_rs485RxBuf);
			want = cfg->n2 * 2;
			if (len == want + 5) {
				if (cfg->rx((const u8 *)cfg, g_rs485RxBuf) == 0) {
					g_stateFlags.meterTmo = 5;
					g_invStatus.b47.meterLost = 0;
					g_meterProbeCnt++;
					if (g_meterProbeCnt == 60)
						g_meterProbeCnt = 0;
				}
			}
		}
	} else {
		g_meterProbeCnt = 0;
	}
}
