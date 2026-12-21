/* Internal link (UART1, to the DSPs) requests with a fixed 6-byte answer:
 *   send   55 AA 01 len+2 day cmd <data...> sum16
 *   answer 01 n cmd ... with sum16 over the frame, and a 0x55 (ack) byte at [3].
 * Each pend on g_semInternalLinkRx waits up to 100 ticks; a timeout or a bad answer counts an
 * error in a per-request counter: after 3 errors the counter is cleared, the link is marked
 * done (g_sysFlags.b1.reqDone = 1) and 0xFF is returned, else the counter value is returned (the
 * caller, LINK_LOCKED in ilink_locked.c, retries). 0 = acknowledged. */
#include <stdint.h>
#include "me3k_enums.h"
#include "me3k/battery.h"
#include "me3k/dsplink.h"
#include "me3k/util.h"
#include "me3k/energy.h"
#include "me3k/settings.h"
#include "me3k/sys_flags.h"
#include "me3k/inv_status.h"
#include "me3k/clock.h"
#include "me3k/system.h"
#include "me3k/os.h"
#include "me3k/hw.h"
#include "LPC17xx.h"


#define ILINK_REQ(name, CMD, RXCMD, LEN, cnt) \
uint8_t name(uint8_t *data) \
{ \
	uint8_t err; \
	uint8_t len; \
	uint32_t sum; \
	uint8_t i; \
	uint16_t tmo; \
	SYSF_B1_SET(SYSF_B1_REQ_DONE, 0);   /* CE_MODIFIED: locked */ \
	LPC_GPIO2->FIOSET = P2_DSP_SELECT;   /* CE_MODIFIED: plain store, was |= (see Uart3_Send) */ \
	tmo = 100; \
	Uart1_FlushRx(); \
	len = (LEN); \
	g_ilinkTx[0] = DSPLINK_HEAD_0; \
	g_ilinkTx[1] = DSPLINK_HEAD_1; \
	g_ilinkTx[2] = DSPLINK_ADDRESS; \
	g_ilinkTx[3] = len + 2; \
	g_ilinkTx[4] = BcdToBin(g_clockBcd.day); \
	g_ilinkTx[5] = (CMD); \
	MemCopy16(&g_ilinkTx[6], data, len); \
	len = len + 2; \
	sum = ByteSum(&g_ilinkTx[2], len + 2); \
	g_ilinkTx[4 + len] = sum; \
	g_ilinkTx[5 + len] = sum >> 8; \
	len = len + 6; \
	OSSemSet(g_semInternalLinkRx, 0, &err); \
	Uart1_Send((LPC_UART_TypeDef *)LPC_UART1, g_ilinkTx, len); \
	for (i = 0; i < 6; i++) { \
		OSSemPend(g_semInternalLinkRx, tmo, &err); \
		if (err == OS_TIMEOUT) { \
			SYSF_B0_SET(SYSF_B0_DSP_REPLIED, 0);   /* CE_MODIFIED: locked */ \
			cnt++; \
			if (cnt >= DSPLINK_MAX_ERRS) { \
				cnt = 0; \
				SYSF_B1_SET(SYSF_B1_REQ_DONE, 1);   /* CE_MODIFIED: locked */ \
				return DSPLINK_FAILED; \
			} \
			return cnt; \
		} \
	} \
	SYSF_B0_SET(SYSF_B0_DSP_REPLIED, 1);   /* CE_MODIFIED: locked */ \
	Uart1_Read((LPC_UART_TypeDef *)LPC_UART1, g_ilinkRx, 6); \
	if (g_ilinkRx[0] != DSPLINK_ADDRESS || g_ilinkRx[2] != (RXCMD)) { \
		cnt++; \
		if (cnt >= DSPLINK_MAX_ERRS) { \
			cnt = 0; \
			SYSF_B1_SET(SYSF_B1_REQ_DONE, 1);   /* CE_MODIFIED: locked */ \
			return DSPLINK_FAILED; \
		} \
		return cnt; \
	} \
	if (g_ilinkRx[1] != 2) { \
		Uart1_FlushRx(); \
		cnt++; \
		if (cnt >= DSPLINK_MAX_ERRS) { \
			cnt = 0; \
			SYSF_B1_SET(SYSF_B1_REQ_DONE, 1);   /* CE_MODIFIED: locked */ \
			return DSPLINK_FAILED; \
		} \
		return cnt; \
	} \
	len = g_ilinkRx[1]; \
	sum = g_ilinkRx[len + 2] | (g_ilinkRx[len + 3] << 8); \
	if (ByteSum(g_ilinkRx, len + 2) != sum) { \
		Uart1_FlushRx(); \
		cnt++; \
		if (cnt >= DSPLINK_MAX_ERRS) { \
			SYSF_B1_SET(SYSF_B1_REQ_DONE, 1);   /* CE_MODIFIED: locked */ \
			cnt = 0; \
			return DSPLINK_FAILED; \
		} \
		return cnt; \
	} \
	if (g_ilinkRx[3] != DSPLINK_ACK) { \
		Uart1_FlushRx(); \
		cnt++; \
		if (cnt >= DSPLINK_MAX_ERRS) { \
			SYSF_B1_SET(SYSF_B1_REQ_DONE, 1);   /* CE_MODIFIED: locked */ \
			cnt = 0; \
			return DSPLINK_FAILED; \
		} \
		return cnt; \
	} \
	SYSF_B1_SET(SYSF_B1_REQ_DONE, 1);   /* CE_MODIFIED: locked */ \
	cnt = 0; \
	return cnt; \
}

/* the same request without data bytes: len = 2 is the frame's length byte */
#define ILINK_REQ0(name, CMD, RXCMD, cnt) \
uint8_t name(void) \
{ \
	uint8_t err; \
	uint8_t len; \
	uint32_t sum; \
	uint8_t i; \
	uint16_t tmo; \
	SYSF_B1_SET(SYSF_B1_REQ_DONE, 0);   /* CE_MODIFIED: locked */ \
	LPC_GPIO2->FIOSET = P2_DSP_SELECT;   /* CE_MODIFIED: plain store, was |= (see Uart3_Send) */ \
	tmo = 100; \
	Uart1_FlushRx(); \
	len = 2; \
	g_ilinkTx[0] = DSPLINK_HEAD_0; \
	g_ilinkTx[1] = DSPLINK_HEAD_1; \
	g_ilinkTx[2] = DSPLINK_ADDRESS; \
	g_ilinkTx[3] = len; \
	g_ilinkTx[4] = BcdToBin(g_clockBcd.day); \
	g_ilinkTx[5] = (CMD); \
	sum = ByteSum(&g_ilinkTx[2], len + 2); \
	g_ilinkTx[4 + len] = sum; \
	g_ilinkTx[5 + len] = sum >> 8; \
	len = len + 6; \
	OSSemSet(g_semInternalLinkRx, 0, &err); \
	Uart1_Send((LPC_UART_TypeDef *)LPC_UART1, g_ilinkTx, len); \
	for (i = 0; i < 6; i++) { \
		OSSemPend(g_semInternalLinkRx, tmo, &err); \
		if (err == OS_TIMEOUT) { \
			SYSF_B0_SET(SYSF_B0_DSP_REPLIED, 0);   /* CE_MODIFIED: locked */ \
			cnt++; \
			if (cnt >= DSPLINK_MAX_ERRS) { \
				cnt = 0; \
				SYSF_B1_SET(SYSF_B1_REQ_DONE, 1);   /* CE_MODIFIED: locked */ \
				return DSPLINK_FAILED; \
			} \
			return cnt; \
		} \
	} \
	SYSF_B0_SET(SYSF_B0_DSP_REPLIED, 1);   /* CE_MODIFIED: locked */ \
	Uart1_Read((LPC_UART_TypeDef *)LPC_UART1, g_ilinkRx, 6); \
	if (g_ilinkRx[0] != DSPLINK_ADDRESS || g_ilinkRx[2] != (RXCMD)) { \
		cnt++; \
		if (cnt >= DSPLINK_MAX_ERRS) { \
			cnt = 0; \
			SYSF_B1_SET(SYSF_B1_REQ_DONE, 1);   /* CE_MODIFIED: locked */ \
			return DSPLINK_FAILED; \
		} \
		return cnt; \
	} \
	if (g_ilinkRx[1] != 2) { \
		Uart1_FlushRx(); \
		cnt++; \
		if (cnt >= DSPLINK_MAX_ERRS) { \
			cnt = 0; \
			SYSF_B1_SET(SYSF_B1_REQ_DONE, 1);   /* CE_MODIFIED: locked */ \
			return DSPLINK_FAILED; \
		} \
		return cnt; \
	} \
	len = g_ilinkRx[1]; \
	sum = g_ilinkRx[len + 2] | (g_ilinkRx[len + 3] << 8); \
	if (ByteSum(g_ilinkRx, len + 2) != sum) { \
		Uart1_FlushRx(); \
		cnt++; \
		if (cnt >= DSPLINK_MAX_ERRS) { \
			SYSF_B1_SET(SYSF_B1_REQ_DONE, 1);   /* CE_MODIFIED: locked */ \
			cnt = 0; \
			return DSPLINK_FAILED; \
		} \
		return cnt; \
	} \
	if (g_ilinkRx[3] != DSPLINK_ACK) { \
		Uart1_FlushRx(); \
		cnt++; \
		if (cnt >= DSPLINK_MAX_ERRS) { \
			SYSF_B1_SET(SYSF_B1_REQ_DONE, 1);   /* CE_MODIFIED: locked */ \
			cnt = 0; \
			return DSPLINK_FAILED; \
		} \
		return cnt; \
	} \
	SYSF_B1_SET(SYSF_B1_REQ_DONE, 1);   /* CE_MODIFIED: locked */ \
	cnt = 0; \
	return cnt; \
}

/* 0x1A650 - command 0x81, 2 data bytes: word 1 of DSP parameter table 0x34, the active power limit in
 * percent of the rated power (used by the DSPs when bit 0 of word 0 is set; docs/dsp.md) */
ILINK_REQ(ILink_SetPowerLimitPct, DSPLINK_SET_POWER_LIMIT, DSPLINK_SET_POWER_LIMIT, 2, g_ilinkSetPowerLimitPctErrs)
/* 0x3CB34 - command 0x84, but the answer is checked for 0x83 (as found): word 0 of DSP parameter table
 * 0x36, the reactive power mode bits (the controller sends 3 = on, 0 = off; docs/dsp.md) */
ILINK_REQ(ILink_SetReactiveMode, DSPLINK_SET_REACTIVE_MODE, DSPLINK_SET_REACTIVE_POWER, 2, g_ilinkSetReactiveModeErrs)
/* 0x3CD74 - command 0x82: word 1 of DSP parameter table 0x36; the power factor in percent,
 * signed, default 100 (DSPM computes Q = P * tan(phi) from it) */
ILINK_REQ(ILink_SetPowerFactor, DSPLINK_SET_POWER_FACTOR, DSPLINK_SET_POWER_FACTOR, 2, g_ilinkSetPowerFactorErrs)
/* 0x3CFB4 - command 0x83: word 2 of DSP parameter table 0x36, the reactive power set-point */
ILINK_REQ(ILink_SetReactivePower, DSPLINK_SET_REACTIVE_POWER, DSPLINK_SET_REACTIVE_POWER, 2, g_ilinkSetReactivePowerErrs)
/* 0x42864 - command 0x80, 1 data byte: word 2 of DSP parameter table 0x34, the remote switch: 0x55 run,
 * 0x66 stop (acted on when bit 1 of word 0 is set; alert bit 3 of register 0x22B) */
ILINK_REQ(ILink_SetRemoteSwitch, DSPLINK_SET_REMOTE_SWITCH, DSPLINK_SET_REMOTE_SWITCH, 1, g_ilinkSetRemoteSwitchErrs)

/* 0x1C680 - command 0x50, no data: the DSPs clear their eight "today" energy counters (docs/dsp.md) */
ILINK_REQ0(ILink_ClearEnergy, DSPLINK_CLEAR_ENERGY, DSPLINK_CLEAR_ENERGY, g_ilinkClearEnergyErrs)
/* 0x42B08 - command 0x40, no data: the DSPs copy the default parameter tables of the set country from
 * their flash (docs/dsp_country_tables.md) */
ILINK_REQ0(ILink_CountryDefaults, DSPLINK_COUNTRY_DEFAULTS, DSPLINK_COUNTRY_DEFAULTS, g_ilinkCountryDefaultsErrs)

/* 0x40F9C - read DSP parameter id (command 0x60): 64 data bytes for 0x36/0x37/0x3A/0x3B, else
 * 32 (0x39: 2 bytes, also kept in g_dspParam39) into dst; error counting as above */
uint8_t ILink_ReadParam(uint8_t id, uint8_t *dst)
{
	uint8_t err;
	uint8_t len;
	uint32_t sum;
	uint8_t i;
	uint16_t tmo;
	SYSF_B1_SET(SYSF_B1_REQ_DONE, 0);   /* CE_MODIFIED: locked */
	LPC_GPIO2->FIOSET = P2_DSP_SELECT;   /* CE_MODIFIED: plain store, was |= (see Uart3_Send) */
	tmo = 100;
	Uart1_FlushRx();
	len = 3;
	g_ilinkTx[0] = DSPLINK_HEAD_0;
	g_ilinkTx[1] = DSPLINK_HEAD_1;
	g_ilinkTx[2] = DSPLINK_ADDRESS;
	g_ilinkTx[3] = len;
	g_ilinkTx[4] = BcdToBin(g_clockBcd.day);
	g_ilinkTx[5] = DSPLINK_READ_PARAM;
	g_ilinkTx[6] = id;
	sum = ByteSum(&g_ilinkTx[2], len + 2);
	g_ilinkTx[4 + len] = sum;
	g_ilinkTx[5 + len] = sum >> 8;
	len = len + 6;
	OSSemSet(g_semInternalLinkRx, 0, &err);
	Uart1_Send((LPC_UART_TypeDef *)LPC_UART1, g_ilinkTx, len);
	if (DSPPARAM_IS_LONG(id))
		len = DSPPARAM_SIZE_LONG + 2;
	else
		len = 0x24;
	for (i = 0; i < len + 4; i++) {
		OSSemPend(g_semInternalLinkRx, tmo, &err);
		if (err == OS_TIMEOUT) {
			SYSF_B0_SET(SYSF_B0_DSP_REPLIED, 0);   /* CE_MODIFIED: locked */
			g_ilinkReadErrs++;
			if (g_ilinkReadErrs >= DSPLINK_MAX_ERRS) {
				g_ilinkReadErrs = 0;
				SYSF_B1_SET(SYSF_B1_REQ_DONE, 1);   /* CE_MODIFIED: locked */
				return DSPLINK_FAILED;
			}
			return g_ilinkReadErrs;
		}
	}
	SYSF_B0_SET(SYSF_B0_DSP_REPLIED, 1);   /* CE_MODIFIED: locked */
	Uart1_Read((LPC_UART_TypeDef *)LPC_UART1, g_ilinkRx, len + 4);
	if (g_ilinkRx[0] != DSPLINK_ADDRESS || g_ilinkRx[2] != DSPLINK_READ_PARAM || g_ilinkRx[3] != id) {
		g_ilinkReadErrs++;
		if (g_ilinkReadErrs >= DSPLINK_MAX_ERRS) {
			g_ilinkReadErrs = 0;
			SYSF_B1_SET(SYSF_B1_REQ_DONE, 1);   /* CE_MODIFIED: locked */
			return DSPLINK_FAILED;
		}
		return g_ilinkReadErrs;
	}
	if (g_ilinkRx[1] != len) {
		Uart1_FlushRx();
		g_ilinkReadErrs++;
		if (g_ilinkReadErrs >= DSPLINK_MAX_ERRS) {
			g_ilinkReadErrs = 0;
			SYSF_B1_SET(SYSF_B1_REQ_DONE, 1);   /* CE_MODIFIED: locked */
			return DSPLINK_FAILED;
		}
		return g_ilinkReadErrs;
	}
	len = g_ilinkRx[1];
	sum = g_ilinkRx[len + 2] | (g_ilinkRx[len + 3] << 8);
	if (ByteSum(g_ilinkRx, len + 2) != sum) {
		Uart1_FlushRx();
		g_ilinkReadErrs++;
		if (g_ilinkReadErrs >= DSPLINK_MAX_ERRS) {
			SYSF_B1_SET(SYSF_B1_REQ_DONE, 1);   /* CE_MODIFIED: locked */
			g_ilinkReadErrs = 0;
			return DSPLINK_FAILED;
		}
		return g_ilinkReadErrs;
	}
	if (DSPPARAM_IS_LONG(id)) {
		MemCopy16(dst, &g_ilinkRx[4], DSPPARAM_SIZE_LONG);
	} else if (id == 0x39) {
		g_dspParam39.w = g_ilinkRx[5] | (g_ilinkRx[4] << 8);
		MemCopy16(dst, &g_ilinkRx[4], 2);
	} else {
		MemCopy16(dst, &g_ilinkRx[4], DSPPARAM_SIZE);
	}
	SYSF_B1_SET(SYSF_B1_REQ_DONE, 1);   /* CE_MODIFIED: locked */
	g_ilinkReadErrs = 0;
	return g_ilinkReadErrs;
}

/* 0x50110 - write DSP parameter id (command 0x06): 64 data bytes for 0x36/0x37/0x3A/0x3B, else
 * 32; acknowledged with 0x55 at [4]; error counting as above */
uint8_t ILink_WriteParam(uint8_t id, uint8_t *src)
{
	uint8_t err;
	uint8_t len;
	uint32_t sum;
	uint8_t i;
	uint8_t n;
	uint16_t tmo;
	SYSF_B1_SET(SYSF_B1_REQ_DONE, 0);   /* CE_MODIFIED: locked */
	LPC_GPIO2->FIOSET = P2_DSP_SELECT;   /* CE_MODIFIED: plain store, was |= (see Uart3_Send) */
	tmo = 50;
	Uart1_FlushRx();
	if (DSPPARAM_IS_LONG(id))
		len = DSPPARAM_SIZE_LONG;
	else
		len = DSPPARAM_SIZE;
	g_ilinkTx[0] = DSPLINK_HEAD_0;
	g_ilinkTx[1] = DSPLINK_HEAD_1;
	g_ilinkTx[2] = DSPLINK_ADDRESS;
	g_ilinkTx[3] = len + 3;
	g_ilinkTx[4] = BcdToBin(g_clockBcd.day);
	g_ilinkTx[5] = DSPLINK_WRITE_PARAM;
	g_ilinkTx[6] = id;
	MemCopy16(&g_ilinkTx[7], src, len);
	len = len + 3;
	sum = ByteSum(&g_ilinkTx[2], len + 2);
	g_ilinkTx[4 + len] = sum;
	g_ilinkTx[5 + len] = sum >> 8;
	len = len + 6;
	OSSemSet(g_semInternalLinkRx, 0, &err);
	n = Uart1_Send((LPC_UART_TypeDef *)LPC_UART1, g_ilinkTx, len);
	if (n != len)
		return DSPLINK_FAILED;
	for (i = 0; i < 7; i++) {
		OSSemPend(g_semInternalLinkRx, tmo, &err);
		if (err == OS_TIMEOUT) {
			SYSF_B0_SET(SYSF_B0_DSP_REPLIED, 0);   /* CE_MODIFIED: locked */
			g_ilinkWriteErrs++;
			if (g_ilinkWriteErrs >= DSPLINK_MAX_ERRS) {
				g_ilinkWriteErrs = 0;
				SYSF_B1_SET(SYSF_B1_REQ_DONE, 1);   /* CE_MODIFIED: locked */
				return DSPLINK_FAILED;
			}
			return g_ilinkWriteErrs;
		}
	}
	SYSF_B0_SET(SYSF_B0_DSP_REPLIED, 1);   /* CE_MODIFIED: locked */
	n = Uart1_Read((LPC_UART_TypeDef *)LPC_UART1, g_ilinkRx, 7);
	if (n != 7)
		return DSPLINK_FAILED;
	if (g_ilinkRx[0] != DSPLINK_ADDRESS || g_ilinkRx[2] != DSPLINK_WRITE_PARAM || g_ilinkRx[3] != id) {
		g_ilinkWriteErrs++;
		if (g_ilinkWriteErrs >= DSPLINK_MAX_ERRS) {
			g_ilinkWriteErrs = 0;
			SYSF_B1_SET(SYSF_B1_REQ_DONE, 1);   /* CE_MODIFIED: locked */
			return DSPLINK_FAILED;
		}
		return g_ilinkWriteErrs;
	}
	if (g_ilinkRx[1] != 3) {
		Uart1_FlushRx();
		g_ilinkWriteErrs++;
		if (g_ilinkWriteErrs >= DSPLINK_MAX_ERRS) {
			g_ilinkWriteErrs = 0;
			SYSF_B1_SET(SYSF_B1_REQ_DONE, 1);   /* CE_MODIFIED: locked */
			return DSPLINK_FAILED;
		}
		return g_ilinkWriteErrs;
	}
	len = g_ilinkRx[1];
	sum = g_ilinkRx[len + 2] | (g_ilinkRx[len + 3] << 8);
	if (ByteSum(g_ilinkRx, len + 2) != sum) {
		Uart1_FlushRx();
		g_ilinkWriteErrs++;
		if (g_ilinkWriteErrs >= DSPLINK_MAX_ERRS) {
			SYSF_B1_SET(SYSF_B1_REQ_DONE, 1);   /* CE_MODIFIED: locked */
			g_ilinkWriteErrs = 0;
			return DSPLINK_FAILED;
		}
		return g_ilinkWriteErrs;
	}
	if (g_ilinkRx[4] != DSPLINK_ACK) {
		Uart1_FlushRx();
		g_ilinkWriteErrs++;
		if (g_ilinkWriteErrs >= DSPLINK_MAX_ERRS) {
			SYSF_B1_SET(SYSF_B1_REQ_DONE, 1);   /* CE_MODIFIED: locked */
			g_ilinkWriteErrs = 0;
			return DSPLINK_FAILED;
		}
		return g_ilinkWriteErrs;
	}
	SYSF_B1_SET(SYSF_B1_REQ_DONE, 1);   /* CE_MODIFIED: locked */
	g_ilinkWriteErrs = 0;
	return g_ilinkWriteErrs;
}


#define BE32(p, i) ((p)[i] << 24 | (p)[(i) + 1] << 16 | (p)[(i) + 2] << 8 | (p)[(i) + 3])

/* 0x4ADBC - DSP link hello (command 0x10: country, +0x44, CT direction) while the DSP ready pin
 * P2.11 is high and the link is not up yet; the 0x2B-byte answer brings the link up (0x55) or
 * refuses (0x66) and carries the DSP versions / serial */
void ILink_Hello(void)
{
	uint8_t err;
	uint8_t len;
	uint32_t sum;
	uint8_t i;
	uint16_t tmo;

	if (!(LPC_GPIO2->FIOPIN & P2_DSP_READY)) {
		SYSF_B0_SET(SYSF_B0_DSP_READY, 0);   /* CE_MODIFIED: locked */
		g_canStarted = 0;
		return;
	}
	if (g_sysFlags.b0.dspReady)
		return;
	tmo = 80;
	Uart1_FlushRx();
	LPC_GPIO2->FIOSET = P2_DSP_SELECT;   /* CE_MODIFIED: plain store, was |= (see Uart3_Send) */
	len = 5;
	g_ilinkTx[0] = DSPLINK_HEAD_0;
	g_ilinkTx[1] = DSPLINK_HEAD_1;
	g_ilinkTx[2] = DSPLINK_ADDRESS;
	g_ilinkTx[3] = len;
	g_ilinkTx[4] = BcdToBin(g_clockBcd.day);
	g_ilinkTx[5] = DSPLINK_HELLO;
	g_ilinkTx[6] = g_countryCode;
	g_ilinkTx[7] = g_invStatus.b44;
	g_ilinkTx[8] = g_ctDirection;
	sum = ByteSum(&g_ilinkTx[2], len + 2);
	g_ilinkTx[4 + len] = sum;
	g_ilinkTx[5 + len] = sum >> 8;
	len = len + 6;
	OSSemSet(g_semInternalLinkRx, 0, &err);
	Uart1_Send((LPC_UART_TypeDef *)LPC_UART1, g_ilinkTx, len);
	for (len = 0; len < DSPLINK_HELLO_LEN + DSPLINK_FRAME_EXTRA; len++) {
		OSSemPend(g_semInternalLinkRx, tmo, &err);
		if (err == OS_TIMEOUT) {
			SYSF_B0_SET(SYSF_B0_DSP_REPLIED, 0);   /* CE_MODIFIED: locked */
			return;
		}
	}
	SYSF_B0_SET(SYSF_B0_DSP_REPLIED, 1);   /* CE_MODIFIED: locked */
	Uart1_Read((LPC_UART_TypeDef *)LPC_UART1, g_ilinkRx, DSPLINK_HELLO_LEN + DSPLINK_FRAME_EXTRA);
	if (g_ilinkRx[0] != DSPLINK_ADDRESS || g_ilinkRx[1] != DSPLINK_HELLO_LEN)
		return;
	len = g_ilinkRx[1];
	sum = g_ilinkRx[len + 2] | (g_ilinkRx[len + 3] << 8);
	if (ByteSum(g_ilinkRx, len + 2) != sum) {
		Uart1_FlushRx();
		return;
	}
	if (g_ilinkRx[0x2C] == DSPLINK_ACK) {
		SYSF_B0_SET(SYSF_B0_DSP_READY, 1);   /* CE_MODIFIED: locked */
	} else if (g_ilinkRx[0x2C] == DSPLINK_REFUSED) {
		SYSF_B0_SET(SYSF_B0_DSP_READY, 0);   /* CE_MODIFIED: locked */
		g_canStarted = 0;
		return;
	}
	g_dspModelIdx = g_ilinkRx[3] & 0x7F;
	if (g_dspModelIdx > 4)
		g_dspModelIdx = 4;
	i = 12;
	g_dspEnergyAtHello[0] = BE32(g_ilinkRx, i);
	i += 4;
	g_dspEnergyAtHello[1] = BE32(g_ilinkRx, i);
	i += 4;
	g_dspEnergyAtHello[2] = BE32(g_ilinkRx, i);
	i += 4;
	g_dspEnergyAtHello[3] = BE32(g_ilinkRx, i);
	i += 4;
	g_dspEnergyAtHello[4] = BE32(g_ilinkRx, i);
	i += 4;
	g_dspEnergyAtHello[5] = BE32(g_ilinkRx, i);
	i += 4;
	g_dspEnergyAtHello[6] = BE32(g_ilinkRx, i);
	i += 4;
	g_dspEnergyAtHello[7] = BE32(g_ilinkRx, i);
	i += 4;
	MemCopy16(g_versionDigits, &g_ilinkRx[4], 8);
	if (MemCmp(k_fwVersion, &g_ilinkRx[4], 4) == 0 && MemCmp(k_fwVersion, &g_ilinkRx[8], 4) == 0)
		g_invStatus.armFaults.versionMismatch = 0;
	else if (g_sysFlags.b0.dspReady)
		g_invStatus.armFaults.versionMismatch = 1;
	BatParams_FromDsp(1);
	DspParam39_Read();
}
