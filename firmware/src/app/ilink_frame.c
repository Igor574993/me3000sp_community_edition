/* Internal link (UART1, to the DSPs) frame transmit: 55 AA 01 len day cmd ... sum16. */
#include <stdint.h>
#include "me3k/dsplink.h"
#include "me3k/util.h"
#include "me3k/sys_flags.h"
#include "me3k/clock.h"
#include "me3k/os.h"
#include "me3k/hw.h"
#include "LPC17xx.h"


/* 0x5062C - send command 0xB2 <sub> <data> to the master DSP; 0 = sent, 0xFF = UART error */
uint8_t InternalLink_SendFrame(uint8_t sub, uint8_t *data, uint8_t len)
{
	uint8_t err;
	uint32_t sum;
	uint8_t n;
	SYSF_B1_SET(SYSF_B1_REQ_DONE, 0);   /* CE_MODIFIED: locked */
	LPC_GPIO2->FIOSET = P2_DSP_SELECT;   /* CE_MODIFIED: plain store, was |= (see Uart3_Send) */
	Uart1_FlushRx();
	g_ilinkTx[0] = DSPLINK_HEAD_0;
	g_ilinkTx[1] = DSPLINK_HEAD_1;
	g_ilinkTx[2] = DSPLINK_ADDRESS;
	g_ilinkTx[3] = len + 3;
	g_ilinkTx[4] = BcdToBin(g_clockBcd.day);
	g_ilinkTx[5] = DSPLINK_WRITE_VARS;
	g_ilinkTx[6] = sub;
	MemCopy16(&g_ilinkTx[7], data, len);
	len = len + 3;
	sum = ByteSum(&g_ilinkTx[2], len + 2);
	g_ilinkTx[4 + len] = sum;
	g_ilinkTx[5 + len] = sum >> 8;
	len = len + 6;
	OSSemSet(g_semInternalLinkRx, 0, &err);
	n = Uart1_Send((LPC_UART_TypeDef *)LPC_UART1, g_ilinkTx, len);
	if (n != len)
		return DSPLINK_FAILED;
	SYSF_B1_SET(SYSF_B1_REQ_DONE, 1);   /* CE_MODIFIED: locked */
	g_ilinkSendErrs = 0;
	return g_ilinkSendErrs;
}

/* 0x5055C: clone of InternalLink_SendFrame (tools/clonegen.py) */
uint8_t ILink_SendFrame2(uint8_t sub, uint8_t *data, uint8_t len)
{
	uint8_t err;
	uint32_t sum;
	uint8_t n;
	SYSF_B1_SET(SYSF_B1_REQ_DONE, 0);   /* CE_MODIFIED: locked */
	LPC_GPIO2->FIOSET = P2_DSP_SELECT;   /* CE_MODIFIED: plain store, was |= (see Uart3_Send) */
	Uart1_FlushRx();
	g_ilinkTx[0] = DSPLINK_HEAD_0;
	g_ilinkTx[1] = DSPLINK_HEAD_1;
	g_ilinkTx[2] = DSPLINK_ADDRESS;
	g_ilinkTx[3] = len + 3;
	g_ilinkTx[4] = BcdToBin(g_clockBcd.day);
	g_ilinkTx[5] = DSPLINK_WRITE_VARS;
	g_ilinkTx[6] = sub;
	MemCopy16(&g_ilinkTx[7], data, len);
	len = len + 3;
	sum = ByteSum(&g_ilinkTx[2], len + 2);
	g_ilinkTx[4 + len] = sum;
	g_ilinkTx[5 + len] = sum >> 8;
	len = len + 6;
	OSSemSet(g_semInternalLinkRx, 0, &err);
	n = Uart1_Send((LPC_UART_TypeDef *)LPC_UART1, g_ilinkTx, len);
	if (n != len)
		return DSPLINK_FAILED;
	SYSF_B1_SET(SYSF_B1_REQ_DONE, 1);   /* CE_MODIFIED: locked */
	g_ilinkSendErrs2 = 0;
	return g_ilinkSendErrs2;
}
