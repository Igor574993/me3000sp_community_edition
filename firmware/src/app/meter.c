/* External meter (Modbus master on RS485) replies, 0x22638..0x2279B. */
#include <stdint.h>
#include "me3k_enums.h"
#include "me3k/modbus.h"
#include "me3k/system.h"
#include "me3k/as_built.h"
#include "me3k/state_flags.h"
#include "me3k/inv_status.h"
#include "me3k/os.h"
#include "me3k/hw.h"
ME3K_AS_BUILT(int, Modbus_CrcMismatch_int, Modbus_CrcMismatch, (const uint8_t *buf, uint16_t len));   /* defined uint8_t (uint8_t *buf, uint8_t len); see me3k/as_built.h */

/* 0x22680 - FC 3 reply with one register: the CT ratio */

uint8_t Meter_ReplyCtRatio(const uint8_t *rx)
{
	if (Modbus_CrcMismatch_int(rx, 5))
		return 1;
	g_meterScale.ratio = (rx[3] << 8) | rx[4];
	return 0;
}

/* 0x226A8 - FC 3 reply with two registers: the power as a big-endian float */
uint8_t Meter_ReplyFloatPower(const uint8_t *rx)
{
	union { uint8_t b[4]; float f; } u;
	if (Modbus_CrcMismatch_int(rx, 7))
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
uint8_t Meter_CheckReply(const uint8_t *req, const uint8_t *rx)
{
	uint8_t r = 0;
	if (rx[0] == req[0] && rx[1] == MBFN_READ_REGS)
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

/* 0x22718 - send request 0xA0 / 0xA1 */
void Meter_SendRequest(MeterCfg_t *cfg, uint8_t req)
{
	uint8_t addr = cfg->addr;
	uint16_t reg;
	uint8_t n;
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
			g_invStatus.armFaults.meterLost = 1;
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


/* CMSIS 5 __NVIC_EnableIRQ (inlined at -O0; __COMPILER_BARRIER = __schedule_barrier) */
static __inline void NVIC_EnableIRQ(int IRQn)
{
	if ((int32_t)(IRQn) >= 0)
	{
		__schedule_barrier();
		NVIC_ENABLE->ISER[(((uint32_t)IRQn) >> 5UL)] = (uint32_t)(1UL << (((uint32_t)IRQn) & 0x1FUL));
		__schedule_barrier();
	}
}

/* 0x22848 - critical section: op 4, enable IRQ 1 (TIMER0), CONTROL = 1 */
void Timer0Irq_EnablePriv(void)
{
	OS_ENTER_CRITICAL();
	OS_SET_PRIVILEGED();
	NVIC_EnableIRQ(1);
	OS_SET_UNPRIVILEGED();
	OS_EXIT_CRITICAL();
}
/* 0x5540C: clone of Meter_CheckReply (tools/clonegen.py) */
uint8_t Meter_CheckReply2(const uint8_t *req, const uint8_t *rx)
{
	uint8_t r = 0;
	if (rx[0] == req[0] && rx[1] == MBFN_READ_REGS)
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
uint8_t Meter_ReplyCtRatio2(const uint8_t *rx)
{
	if (Modbus_CrcMismatch_int(rx, 5))
		return 1;
	g_meterScale.ratio = (rx[3] << 8) | rx[4];
	return 0;
}

/* 0x57E74 - 4-byte float reply (power in 0.1 W): power = ratio * value,
 * g_meterPowerW = (power + 5) / 10 */
uint8_t Meter_ReplyFloatKw(const uint8_t *rx)
{
	union { uint8_t b[4]; float f; } u;
	int32_t w;
	if (Modbus_CrcMismatch_int(rx, 7))
		return 1;
	u.b[0] = rx[6];
	u.b[1] = rx[5];
	u.b[2] = rx[4];
	u.b[3] = rx[3];
	g_meterScale.power = g_meterScale.ratio * u.f;
	/* CE_MODIFIED: divided before the cast to 16 bits. The original,
	 * (int16_t)(power + 5) / 10, cut the power in 0.1 W to 16 bits first: above 3,276.7 W
	 * (import or export) the value sent to the DSPs wrapped round, sign included. Sofar fixed this
	 * in V3.64 (with a float division); here an integer division gives the same result (both cut
	 * toward 0) without the C library's float division. Kept within +-32,767 W. */
	w = (int32_t)(g_meterScale.power + 5.0f) / 10;
	if (w > 32767)
		w = 32767;
	else if (w < -32767)
		w = -32767;
	g_meterPowerW = (int16_t)w;
	return 0;
}

#include <string.h>

/* 0x55454 - probe the RS485 meter: read holding register 0x000B of slave 1; 0x55 = it answers
 * 0x00A6 (meter model id), 0 = other value, 1 = no / bad reply */
/* NOT 1:1 (Meter_Probe): bic-r1 bit-clear shape of g_invStatus (3 instructions) */
uint8_t Meter_Probe(void)
{
	uint8_t err;
	uint8_t len = 0;
	uint8_t buf[20] = {0};
	unsigned int reg, n, crc;
	uint16_t val;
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
	Uart3_Send((void *)0x4009C000, buf, len);   /* LPC_UART3: this file defines NVIC_EnableIRQ itself and cannot include LPC17xx.h */
	OSTimeDly(15);
	memset(g_rs485RxBuf, 0, 150);
	len = Rs485_CollectRx(g_rs485RxBuf);
	if (len == 7) {
		if (Modbus_CrcMismatch_int(g_rs485RxBuf, 7))
			return 1;
		if (g_rs485RxBuf[0] != 1 || g_rs485RxBuf[1] != MBFN_READ_REGS)
			return 1;
		g_invStatus.armFaults.meterLost = 0;
		len = g_rs485RxBuf[2];
		if (len != 2)
			return 1;
		if (g_rs485RxBuf[0] == 1 && g_rs485RxBuf[1] == MBFN_READ_REGS && g_rs485RxBuf[2] == 2)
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
	uint8_t len;
	int want = 0;
	uint8_t i = 0;
	uint8_t r = 0;
	if (g_meterCtrl != SETTING_ON) {
		g_meterProbeCnt = 0;
		return;
	}
	for (i = 0; i < 3; i++) {
		r = Meter_Probe();
		if (r == 0x55) {
			g_invStatus.armFaults.meterLost = 0;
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
			g_invStatus.armFaults.meterLost = 0;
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
				if (cfg->rx((const uint8_t *)cfg, g_rs485RxBuf) == 0) {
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
				if (cfg->rx((const uint8_t *)cfg, g_rs485RxBuf) == 0) {
					g_stateFlags.meterTmo = 5;
					g_invStatus.armFaults.meterLost = 0;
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
