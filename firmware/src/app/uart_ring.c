/* Interrupt-driven UART transmit with ring buffers (NXP uart_interrupt example code, one copy per
 * UART). UART1 = internal link to the DSPs. */
#include "lpc17xx_uart.h"
#include "me3k/dsplink.h"
#include "me3k/modbus.h"
#include "me3k/system.h"
#include "me3k/util.h"
#include "me3k/state_flags.h"
#include "me3k/os.h"
#include "me3k/ce.h"   /* CE_MODIFIED: RS485 statistics */
#include "me3k/hw.h"




#define rb g_uart1Ring
#define TxIntStat g_uart1TxIntStat

/* 0x4E854 - UART1 UART_IntTransmit */
void Uart1_IntTransmit(void)
{
	// Disable THRE interrupt
	UART_IntConfig((LPC_UART_TypeDef *)LPC_UART1, UART_INTCFG_THRE, DISABLE);

	/* Wait for FIFO buffer empty, transfer UART_TX_FIFO_SIZE bytes
	 * of data or break whenever ring buffers are empty */
	/* Wait until THR empty */
	while (UART_CheckBusy((LPC_UART_TypeDef *)LPC_UART1) == SET);

	while (!__BUF_IS_EMPTY(rb.tx_head,rb.tx_tail))
	{
		/* Move a piece of data into the transmit FIFO */
		if (UART_Send((LPC_UART_TypeDef *)LPC_UART1, (uint8_t *)&rb.tx[rb.tx_tail], 1, NONE_BLOCKING)){
		/* Update transmit ring FIFO tail pointer */
		__BUF_INCR(rb.tx_tail);
		} else {
			break;
		}
	}

	/* If there is no more data to send, disable the transmit
	   interrupt - else enable it or keep it enabled */
	if (__BUF_IS_EMPTY(rb.tx_head, rb.tx_tail)) {
		UART_IntConfig((LPC_UART_TypeDef *)LPC_UART1, UART_INTCFG_THRE, DISABLE);
		// Reset Tx Interrupt state
		TxIntStat = RESET;
	}
	else{
		// Set Tx Interrupt state
		TxIntStat = SET;
		UART_IntConfig((LPC_UART_TypeDef *)LPC_UART1, UART_INTCFG_THRE, ENABLE);
	}
}

/* 0x4E948 - UART1 UARTSend */
uint32_t Uart1_Send(LPC_UART_TypeDef *UARTPort, uint8_t *txbuf, uint8_t buflen)
{
	uint8_t *data = (uint8_t *) txbuf;
	uint32_t bytes = 0;

	g_stateFlags.linkIdle = 0;
	/* Temporarily lock out UART transmit interrupts during this
	   read so the UART transmit interrupt won't cause problems
	   with the index values */
	UART_IntConfig(UARTPort, UART_INTCFG_THRE, DISABLE);

	/* Loop until transmit run buffer is full or until n_bytes
	   expires */
	while ((buflen > 0) && (!__BUF_IS_FULL(rb.tx_head, rb.tx_tail)))
	{
		/* Write data from buffer into ring buffer */
		rb.tx[rb.tx_head] = *data;
		data++;

		/* Increment head pointer */
		__BUF_INCR(rb.tx_head);

		/* Increment data count and decrement buffer size count */
		bytes++;
		buflen--;
	}

	/*
	 * Check if current Tx interrupt enable is reset,
	 * that means the Tx interrupt must be re-enabled
	 * due to call UART_IntTransmit() function to trigger
	 * this interrupt type
	 */
	if (TxIntStat == RESET) {
		Uart1_IntTransmit();
	}
	/*
	 * Otherwise, re-enables Tx Interrupt
	 */
	else {
		UART_IntConfig(UARTPort, UART_INTCFG_THRE, ENABLE);
	}

	return bytes;
}

/* 0x4E7F0 - UART1 line error callback (ignored) */
void UART1_IntErr(uint8_t bLSErrType)
{
	bLSErrType = bLSErrType;
}

/* 0x4E7F4 - UART1 receive callback: bytes to the rx ring, then wake the internal link task */
void UART1_IntReceive(void)
{
	uint8_t tmpc;
	uint32_t rLen;

	while(1){
		// Call UART read function in UART driver
		rLen = UART_Receive((LPC_UART_TypeDef *)LPC_UART1, &tmpc, 1, NONE_BLOCKING);
		// If data received
		if (rLen){
			/* Check if buffer is more space
			 * If no more space, remaining character will be trimmed out
			 */
			if (!__BUF_IS_FULL(rb.rx_head,rb.rx_tail)){
				rb.rx[rb.rx_head] = tmpc;
				__BUF_INCR(rb.rx_head);
			}
		}
		// no more data
		else {
			OSSemPost(g_semInternalLinkRx);
			break;
		}
	}
}

/* 0x4E73C - UART1 9600 8N1, interrupt driven */
void Uart1_Setup(void)
{
	UART_CFG_Type UARTConfigStruct;
	UART_FIFO_CFG_Type UARTFIFOConfigStruct;
	uint32_t i;

	UARTConfigStruct.Baud_rate = 9600;
	UARTConfigStruct.Databits = UART_DATABIT_8;
	UARTConfigStruct.Parity = UART_PARITY_NONE;
	UARTConfigStruct.Stopbits = UART_STOPBIT_1;
	UART_Init((LPC_UART_TypeDef *)LPC_UART1, &UARTConfigStruct);
	UART_FIFOConfigStructInit(&UARTFIFOConfigStruct);
	UART_FIFOConfig((LPC_UART_TypeDef *)LPC_UART1, &UARTFIFOConfigStruct);
	UART_SetupCbs((LPC_UART_TypeDef *)LPC_UART1, UART_CBS_RECEIVE, (void *)UART1_IntReceive);
	UART_SetupCbs((LPC_UART_TypeDef *)LPC_UART1, UART_CBS_TRANSMIT, (void *)Uart1_IntTransmit);
	UART_SetupCbs((LPC_UART_TypeDef *)LPC_UART1, UART_CBS_ERR, (void *)UART1_IntErr);
	UART_TxCmd((LPC_UART_TypeDef *)LPC_UART1, ENABLE);
	UART_IntConfig((LPC_UART_TypeDef *)LPC_UART1, UART_INTCFG_RBR, ENABLE);
	UART_IntConfig((LPC_UART_TypeDef *)LPC_UART1, UART_INTCFG_THRE, DISABLE);
	TxIntStat = RESET;
	__BUF_RESET(rb.tx_head);
	__BUF_RESET(rb.tx_tail);
	__BUF_RESET(rb.rx_head);
	__BUF_RESET(rb.rx_tail);
	for (i = 0; i < UART_RING_BUFSIZE; i++)
	{
		rb.rx[i] = 0;
		rb.tx[i] = 0;
	}
	NVIC_SetPriorityEnable(UART1_IRQn, 16);
}
#undef rb
#undef TxIntStat

/* UART3 = RS485 (Modbus): P2.13 is the driver enable */
#define rb g_uart3Ring
#define TxIntStat g_uart3TxIntStat


/* 0x4EA94 - UART3 line error callback (ignored) */
void UART3_IntErr(uint8_t bLSErrType)
{
	bLSErrType = bLSErrType;
}

/* 0x4EA98 - UART3 receive callback */
void UART3_IntReceive(void)
{
	uint8_t tmpc;
	uint32_t rLen;

	while(1){
		/* CE_MODIFIED (added): the line errors of the byte at the top of the FIFO, counted for the RS485
		 * statistics (gcc/port/ce_rs485.c); UART_Receive's own read of the LSR would clear them unseen.
		 * Nothing else changes: the byte is fetched as before. */
		CE_Rs485_LineStatus(LPC_UART3->LSR);
		// Call UART read function in UART driver
		rLen = UART_Receive((LPC_UART_TypeDef *)LPC_UART3, &tmpc, 1, NONE_BLOCKING);
		// If data received
		if (rLen){
			/* Check if buffer is more space
			 * If no more space, remaining character will be trimmed out
			 */
			if (!__BUF_IS_FULL(rb.rx_head,rb.rx_tail)){
				rb.rx[rb.rx_head] = tmpc;
				__BUF_INCR(rb.rx_head);
				CE_Rs485_ByteIn(1);   /* CE_MODIFIED (added) */
			} else
				CE_Rs485_ByteIn(0);   /* CE_MODIFIED (added): the byte is lost */
		}
		// no more data
		else {
			break;
		}
	}
}

#define UART3_SETUP_TAIL() \
	UART_Init((LPC_UART_TypeDef *)LPC_UART3, &UARTConfigStruct); \
	UART_FIFOConfigStructInit(&UARTFIFOConfigStruct); \
	UART_FIFOConfig((LPC_UART_TypeDef *)LPC_UART3, &UARTFIFOConfigStruct); \
	UART_SetupCbs((LPC_UART_TypeDef *)LPC_UART3, UART_CBS_RECEIVE, (void *)UART3_IntReceive); \
	UART_SetupCbs((LPC_UART_TypeDef *)LPC_UART3, UART_CBS_TRANSMIT, (void *)Uart3_IntTransmit); \
	UART_SetupCbs((LPC_UART_TypeDef *)LPC_UART3, UART_CBS_ERR, (void *)UART3_IntErr); \
	UART_TxCmd((LPC_UART_TypeDef *)LPC_UART3, ENABLE); \
	UART_IntConfig((LPC_UART_TypeDef *)LPC_UART3, UART_INTCFG_RBR, ENABLE); \
	UART_IntConfig((LPC_UART_TypeDef *)LPC_UART3, UART_INTCFG_THRE, DISABLE); \
	TxIntStat = RESET; \
	__BUF_RESET(rb.tx_head); \
	__BUF_RESET(rb.tx_tail); \
	__BUF_RESET(rb.rx_head); \
	__BUF_RESET(rb.rx_tail); \
	for (i = 0; i < UART_RING_BUFSIZE; i++) \
	{ \
		rb.rx[i] = 0; \
		rb.tx[i] = 0; \
	} \
	LPC_GPIO2->FIOCLR = P2_RS485_TX;   /* CE_MODIFIED: plain store, was |= (see Uart3_Send) */ \
	NVIC_SetPriorityEnable(UART3_IRQn, 0x12);


/* 0x4E9C4 - UART3 (RS485) with the configured line settings */
void Uart3_SetupFromSettings(void)
{
	UART_CFG_Type UARTConfigStruct;
	UART_FIFO_CFG_Type UARTFIFOConfigStruct;
	uint32_t i;

	UARTConfigStruct.Baud_rate = g_rs485Cfg.baud;
	UARTConfigStruct.Databits = g_rs485Cfg.dataBits;
	UARTConfigStruct.Parity = g_rs485Cfg.parity;
	UARTConfigStruct.Stopbits = g_rs485Cfg.stopBits;
	UART3_SETUP_TAIL()
}

/* 0x4EB94 - UART3 (RS485) 9600 8N1 */
void Uart3_SetupDefault(void)
{
	UART_CFG_Type UARTConfigStruct;
	UART_FIFO_CFG_Type UARTFIFOConfigStruct;
	uint32_t i;

	UARTConfigStruct.Baud_rate = 9600;
	UARTConfigStruct.Databits = UART_DATABIT_8;
	UARTConfigStruct.Parity = UART_PARITY_NONE;
	UARTConfigStruct.Stopbits = UART_STOPBIT_1;
	UART3_SETUP_TAIL()
}
/* 0x4EAEC - UART3 UART_IntTransmit; drops the RS485 driver enable when done */
void Uart3_IntTransmit(void)
{
	UART_IntConfig((LPC_UART_TypeDef *)LPC_UART3, UART_INTCFG_THRE, DISABLE);
	while (UART_CheckBusy((LPC_UART_TypeDef *)LPC_UART3) == SET);
	while (!__BUF_IS_EMPTY(rb.tx_head,rb.tx_tail))
	{
		if (UART_Send((LPC_UART_TypeDef *)LPC_UART3, (uint8_t *)&rb.tx[rb.tx_tail], 1, NONE_BLOCKING)){
		__BUF_INCR(rb.tx_tail);
		} else {
			break;
		}
	}
	if (__BUF_IS_EMPTY(rb.tx_head, rb.tx_tail)) {
		UART_IntConfig((LPC_UART_TypeDef *)LPC_UART3, UART_INTCFG_THRE, DISABLE);
		TxIntStat = RESET;
		SoftDelay(2);
		LPC_GPIO2->FIOCLR = P2_RS485_TX;   /* CE_MODIFIED: plain store, was |= (see Uart3_Send) */
	}
	else{
		TxIntStat = SET;
		UART_IntConfig((LPC_UART_TypeDef *)LPC_UART3, UART_INTCFG_THRE, ENABLE);
	}
}

/* 0x4EC58 - UART3 UARTSend; raises the RS485 driver enable first
 *
 * CE_MODIFIED: every write to FIOSET / FIOCLR of port 2 outside the start-up is a plain store.
 * Sofar's code has `FIOSET |= bit`, which reads the output latch of the whole port, ors the bit
 * in and writes all of it back. P2.13 (RS485 driver enable) is cleared by the transmit interrupt
 * at the end of a reply. When that interrupt came between the read and the write of another
 * `FIOSET |=` on port 2 (the DSP link sets P2.10 that way about twice a second), the write set
 * P2.13 again: the inverter kept driving the RS485 bus, heard no request any more and therefore
 * never sent again, which is the only thing that would have cleared the pin. RS485 stayed dead
 * until a restart, everything else kept working. The same held for P2.4, the driver enable of
 * the battery's RS485 port (UART2). FIOSET and FIOCLR are made to be written with the mask alone. */
uint32_t Uart3_Send(LPC_UART_TypeDef *UARTPort, uint8_t *txbuf, uint8_t buflen)
{
	uint8_t *data = (uint8_t *) txbuf;
	uint32_t bytes = 0;

	LPC_GPIO2->FIOSET = P2_RS485_TX;   /* CE_MODIFIED: plain store, was |= (see above) */
	UART_IntConfig(UARTPort, UART_INTCFG_THRE, DISABLE);
	while ((buflen > 0) && (!__BUF_IS_FULL(rb.tx_head, rb.tx_tail)))
	{
		rb.tx[rb.tx_head] = *data;
		data++;
		__BUF_INCR(rb.tx_head);
		bytes++;
		buflen--;
	}
	if (TxIntStat == RESET) {
		Uart3_IntTransmit();
	}
	else {
		UART_IntConfig(UARTPort, UART_INTCFG_THRE, ENABLE);
	}
	return bytes;
}

#undef rb
#undef TxIntStat

/* UART0: posts g_uart0Timeout when the transmit is complete */
#define rb g_uart0Ring
#define TxIntStat g_uart0TxIntStat


/* 0x4F070 - UART0 line error callback: stop here */
void UART0_IntErr(uint8_t bLSErrType)
{
	while (1);
}

/* 0x4F074 - UART0 receive callback */
void UART0_IntReceive(void)
{
	uint8_t tmpc;
	uint32_t rLen;

	while(1){
		// Call UART read function in UART driver
		rLen = UART_Receive((LPC_UART_TypeDef *)LPC_UART0, &tmpc, 1, NONE_BLOCKING);
		// If data received
		if (rLen){
			/* Check if buffer is more space
			 * If no more space, remaining character will be trimmed out
			 */
			if (!__BUF_IS_FULL(rb.rx_head,rb.rx_tail)){
				rb.rx[rb.rx_head] = tmpc;
				__BUF_INCR(rb.rx_head);
			}
		}
		// no more data
		else {
			break;
		}
	}
}


/* 0x4EFB0 - UART0 9600 8N1, interrupt driven */
void Uart0_Setup(void)
{
	UART_CFG_Type UARTConfigStruct;
	UART_FIFO_CFG_Type UARTFIFOConfigStruct;
	uint32_t i;

	UARTConfigStruct.Baud_rate = 9600;
	UARTConfigStruct.Databits = UART_DATABIT_8;
	UARTConfigStruct.Parity = UART_PARITY_NONE;
	UARTConfigStruct.Stopbits = UART_STOPBIT_1;
	UART_Init((LPC_UART_TypeDef *)LPC_UART0, &UARTConfigStruct);
	UART_FIFOConfigStructInit(&UARTFIFOConfigStruct);
	UART_FIFOConfig((LPC_UART_TypeDef *)LPC_UART0, &UARTFIFOConfigStruct);
	UART_SetupCbs((LPC_UART_TypeDef *)LPC_UART0, UART_CBS_RECEIVE, (void *)UART0_IntReceive);
	UART_SetupCbs((LPC_UART_TypeDef *)LPC_UART0, UART_CBS_TRANSMIT, (void *)Uart0_IntTransmit);
	UART_SetupCbs((LPC_UART_TypeDef *)LPC_UART0, UART_CBS_ERR, (void *)UART0_IntErr);
	UART_TxCmd((LPC_UART_TypeDef *)LPC_UART0, ENABLE);
	UART_IntConfig((LPC_UART_TypeDef *)LPC_UART0, UART_INTCFG_RBR, ENABLE);
	UART_IntConfig((LPC_UART_TypeDef *)LPC_UART0, UART_INTCFG_THRE, DISABLE);
	TxIntStat = RESET;
	__BUF_RESET(rb.tx_head);
	__BUF_RESET(rb.tx_tail);
	__BUF_RESET(rb.rx_head);
	__BUF_RESET(rb.rx_tail);
	for (i = 0; i < UART_RING_BUFSIZE; i++)
	{
		rb.rx[i] = 0;
		rb.tx[i] = 0;
	}
	NVIC_SetPriorityEnable(UART0_IRQn, 0x17);
	Timeout_Enable(&g_uart0Timeout);
}
/* 0x4F0C8 - UART0 UART_IntTransmit */
void Uart0_IntTransmit(void)
{
	UART_IntConfig((LPC_UART_TypeDef *)LPC_UART0, UART_INTCFG_THRE, DISABLE);
	while (UART_CheckBusy((LPC_UART_TypeDef *)LPC_UART0) == SET);
	while (!__BUF_IS_EMPTY(rb.tx_head,rb.tx_tail))
	{
		if (UART_Send((LPC_UART_TypeDef *)LPC_UART0, (uint8_t *)&rb.tx[rb.tx_tail], 1, NONE_BLOCKING)){
		__BUF_INCR(rb.tx_tail);
		} else {
			break;
		}
	}
	if (__BUF_IS_EMPTY(rb.tx_head, rb.tx_tail)) {
		UART_IntConfig((LPC_UART_TypeDef *)LPC_UART0, UART_INTCFG_THRE, DISABLE);
		TxIntStat = RESET;
		Timeout_Clear(&g_uart0Timeout);
	}
	else{
		TxIntStat = SET;
		UART_IntConfig((LPC_UART_TypeDef *)LPC_UART0, UART_INTCFG_THRE, ENABLE);
	}
}

/* 0x4F164 - UART0 UARTSend */
uint32_t Uart0_Send(LPC_UART_TypeDef *UARTPort, uint8_t *txbuf, uint8_t buflen)
{
	uint8_t *data = (uint8_t *) txbuf;
	uint32_t bytes = 0;

	UART_IntConfig(UARTPort, UART_INTCFG_THRE, DISABLE);
	while ((buflen > 0) && (!__BUF_IS_FULL(rb.tx_head, rb.tx_tail)))
	{
		rb.tx[rb.tx_head] = *data;
		data++;
		__BUF_INCR(rb.tx_head);
		bytes++;
		buflen--;
	}
	if (TxIntStat == RESET) {
		Uart0_IntTransmit();
	}
	else {
		UART_IntConfig(UARTPort, UART_INTCFG_THRE, ENABLE);
	}
	return bytes;
}