/* Sofar application code: UART2 (Pylontech / BMS RS485 port) interrupt-mode ring-buffer I/O.
 * Based on NXP's LPC17xx CMSIS example "UART/Interrupt" (uart_interrupt_test.c), adapted to UART2
 * and to a half-duplex RS485 bus:
 *   - P2.4 drives the RS485 transceiver: high before transmitting, low when the TX ring is empty;
 *   - the receive callback posts g_semUart2Rx when the FIFO is drained (the Pylontech request
 *     functions pend on it).
 * Uses the NXP driver library v2.x callback API (UART_SetupCbs). Functions are in address order. */
#include "lpc17xx_uart.h"
#include "LPC17xx.h"
#include "me3k_enums.h"

#define UART_RING_BUFSIZE 256
#define __BUF_MASK (UART_RING_BUFSIZE-1)
#define __BUF_IS_FULL(head, tail) ((tail&__BUF_MASK)==((head+1)&__BUF_MASK))
#define __BUF_IS_EMPTY(head, tail) ((head&__BUF_MASK)==(tail&__BUF_MASK))
#define __BUF_RESET(bufidx)	(bufidx=0)
#define __BUF_INCR(bufidx)	(bufidx=(bufidx+1)&__BUF_MASK)

typedef struct
{
    __IO uint32_t tx_head;
    __IO uint32_t tx_tail;
    __IO uint32_t rx_head;
    __IO uint32_t rx_tail;
    __IO uint8_t  tx[UART_RING_BUFSIZE];
    __IO uint8_t  rx[UART_RING_BUFSIZE];
} UART_RING_BUFFER_T;

/* NXP driver library v2.x (removed in v3) */
#define UART_CBS_RECEIVE    0
#define UART_CBS_TRANSMIT   1
#define UART_CBS_ERR        3
extern void UART_SetupCbs(LPC_UART_TypeDef *UARTx, uint8_t CbType, void *pfnCbs);

typedef struct os_event OS_EVENT;
extern uint8_t OSSemPost(OS_EVENT *pevent);
extern uint8_t NVIC_SetPriorityEnable(int32_t irq, uint32_t prio);
extern void SoftDelay(uint32_t n);

extern UART_RING_BUFFER_T g_uart2Ring;   /* 0x2007F0F8 */
extern __IO FlagStatus g_uart2TxIntStat; /* 0x100003FE */
extern OS_EVENT *g_semUart2Rx;           /* 0x2007C03C */
typedef struct { uint16_t batteryType; } BmsData_t;   /* 0x2007F49C, see pylon.c */
extern BmsData_t g_bms;
extern uint8_t g_uart2Ready;             /* 0x10000404 */

void Uart2_IntReceive(void);
void Uart2_IntErr(uint8_t bLSErrType);
void Uart2_IntTransmit(void);

/* 0x0004DECC - RX callback: drain the FIFO into the ring buffer, then wake the reader. */
void Uart2_IntReceive(void)
{
	uint8_t tmpc;
	uint32_t rLen;

	while(1){
		rLen = UART_Receive((LPC_UART_TypeDef *)LPC_UART2, &tmpc, 1, NONE_BLOCKING);
		if (rLen){
			if (!__BUF_IS_FULL(g_uart2Ring.rx_head,g_uart2Ring.rx_tail)){
				g_uart2Ring.rx[g_uart2Ring.rx_head] = tmpc;
				__BUF_INCR(g_uart2Ring.rx_head);
			}
		}
		else {
			OSSemPost(g_semUart2Rx);
			break;
		}
	}
}

/* 0x0004DF2C - 8N1, 115200 for Pylontech (battery type 1) else 9600; RX interrupt on. */
void Uart2_Setup(void)
{
	UART_CFG_Type UARTConfigStruct;
	UART_FIFO_CFG_Type UARTFIFOConfigStruct;
	uint32_t i;

	UARTConfigStruct.Baud_rate = 9600;
	if (g_bms.batteryType == BATTYPE_PYLON)
	{
		UARTConfigStruct.Baud_rate = 115200;
	}
	UARTConfigStruct.Databits = UART_DATABIT_8;
	UARTConfigStruct.Parity = UART_PARITY_NONE;
	UARTConfigStruct.Stopbits = UART_STOPBIT_1;
	UART_Init((LPC_UART_TypeDef *)LPC_UART2, &UARTConfigStruct);

	UART_FIFOConfigStructInit(&UARTFIFOConfigStruct);
	UART_FIFOConfig((LPC_UART_TypeDef *)LPC_UART2, &UARTFIFOConfigStruct);

	UART_SetupCbs((LPC_UART_TypeDef *)LPC_UART2, UART_CBS_RECEIVE, (void *)Uart2_IntReceive);
	UART_SetupCbs((LPC_UART_TypeDef *)LPC_UART2, UART_CBS_TRANSMIT, (void *)Uart2_IntTransmit);
	UART_SetupCbs((LPC_UART_TypeDef *)LPC_UART2, UART_CBS_ERR, (void *)Uart2_IntErr);

	UART_TxCmd((LPC_UART_TypeDef *)LPC_UART2, ENABLE);
	UART_IntConfig((LPC_UART_TypeDef *)LPC_UART2, UART_INTCFG_RBR, ENABLE);
	UART_IntConfig((LPC_UART_TypeDef *)LPC_UART2, UART_INTCFG_THRE, DISABLE);

	g_uart2TxIntStat = RESET;
	__BUF_RESET(g_uart2Ring.tx_head);
	__BUF_RESET(g_uart2Ring.tx_tail);
	__BUF_RESET(g_uart2Ring.rx_head);
	__BUF_RESET(g_uart2Ring.rx_tail);
	for (i = 0; i < UART_RING_BUFSIZE; i++)
	{
		g_uart2Ring.rx[i] = 0;
		g_uart2Ring.tx[i] = 0;
	}

	LPC_GPIO2->FIOSET |= 0x10;      /* P2.4 */
	NVIC_SetPriorityEnable(UART2_IRQn, 0x16);
	g_uart2Ready = 1;
}

/* 0x0004E00C - line-status error callback (does nothing) */
void Uart2_IntErr(uint8_t bLSErrType)
{
	__nop();
}

/* 0x0004E010 - TX callback (and first-byte kick from Uart2_Send). */
void Uart2_IntTransmit(void)
{
    UART_IntConfig((LPC_UART_TypeDef *)LPC_UART2, UART_INTCFG_THRE, DISABLE);

    while (UART_CheckBusy((LPC_UART_TypeDef *)LPC_UART2) == SET);

	while (!__BUF_IS_EMPTY(g_uart2Ring.tx_head,g_uart2Ring.tx_tail))
    {
    	if (UART_Send((LPC_UART_TypeDef *)LPC_UART2, (uint8_t *)&g_uart2Ring.tx[g_uart2Ring.tx_tail], 1, NONE_BLOCKING)){
        __BUF_INCR(g_uart2Ring.tx_tail);
    	} else {
    		break;
    	}
    }

	if (__BUF_IS_EMPTY(g_uart2Ring.tx_head, g_uart2Ring.tx_tail)) {
    	UART_IntConfig((LPC_UART_TypeDef *)LPC_UART2, UART_INTCFG_THRE, DISABLE);
    	g_uart2TxIntStat = RESET;
		SoftDelay(2);
		LPC_GPIO2->FIOCLR |= 0x10;  /* P2.4 low: back to receive */
    }
    else{
		g_uart2TxIntStat = SET;
    	UART_IntConfig((LPC_UART_TypeDef *)LPC_UART2, UART_INTCFG_THRE, ENABLE);
    }
}

/* 0x0004E0B8 - read up to buflen received bytes; returns the number read */
uint32_t Uart2_Read(LPC_UART_TypeDef *UARTPort, uint8_t *rxbuf, uint8_t buflen)
{
    uint8_t *data = (uint8_t *) rxbuf;
    uint32_t bytes = 0;

	UART_IntConfig(UARTPort, UART_INTCFG_RBR, DISABLE);

	while ((buflen > 0) && (!(__BUF_IS_EMPTY(g_uart2Ring.rx_head, g_uart2Ring.rx_tail))))
	{
		*data = g_uart2Ring.rx[g_uart2Ring.rx_tail];
		data++;
		__BUF_INCR(g_uart2Ring.rx_tail);
		bytes++;
		buflen--;
	}

	UART_IntConfig(UARTPort, UART_INTCFG_RBR, ENABLE);

    return bytes;
}

/* 0x0004E11C - queue up to buflen bytes for UART2; returns the number queued */
uint32_t Uart2_Send(LPC_UART_TypeDef *UARTPort, uint8_t *txbuf, uint8_t buflen)
{
    uint8_t *data = (uint8_t *) txbuf;
    uint32_t bytes = 0;

	LPC_GPIO2->FIOSET |= 0x10;      /* P2.4: RS485 driver enable */
    UART_IntConfig(UARTPort, UART_INTCFG_THRE, DISABLE);

	while ((buflen > 0) && (!__BUF_IS_FULL(g_uart2Ring.tx_head, g_uart2Ring.tx_tail)))
	{
		g_uart2Ring.tx[g_uart2Ring.tx_head] = *data;
		data++;
		__BUF_INCR(g_uart2Ring.tx_head);
		bytes++;
		buflen--;
	}

	if (g_uart2TxIntStat == RESET) {
		Uart2_IntTransmit();
	}
	else {
		UART_IntConfig(UARTPort, UART_INTCFG_THRE, ENABLE);
	}

    return bytes;
}

/* 0x4E8E4: clone of Uart2_Read (tools/clonegen.py) */
extern UART_RING_BUFFER_T g_uart1Ring;   /* 0x2007E188 0x2007F0F8 */
uint32_t Uart1_Read(LPC_UART_TypeDef *UARTPort, uint8_t *rxbuf, uint8_t buflen)
{
    uint8_t *data = (uint8_t *) rxbuf;
    uint32_t bytes = 0;

	UART_IntConfig(UARTPort, UART_INTCFG_RBR, DISABLE);

	while ((buflen > 0) && (!(__BUF_IS_EMPTY(g_uart1Ring.rx_head, g_uart1Ring.rx_tail))))
	{
		*data = g_uart1Ring.rx[g_uart1Ring.rx_tail];
		data++;
		__BUF_INCR(g_uart1Ring.rx_tail);
		bytes++;
		buflen--;
	}

	UART_IntConfig(UARTPort, UART_INTCFG_RBR, ENABLE);

    return bytes;
}
