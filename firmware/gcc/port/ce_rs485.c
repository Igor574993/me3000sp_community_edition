/* SPDX-License-Identifier: 0BSD */
/* Community Edition: RS485 bus guard. Frees the bus when the inverter holds it without sending.
 *
 * RS485 is half duplex: while P2.13 (driver enable) is high the inverter drives the bus and
 * cannot hear anybody. Uart3_Send sets the pin, and only the end of a transmission
 * (Uart3_IntTransmit) clears it. If the pin is high with nothing left to send, nothing ever
 * clears it: no request is heard, so no reply is sent, so there is no next end of a
 * transmission. RS485 is dead until a restart, while everything else works.
 *
 * The one known way into that state is closed at its cause (the `FIOSET |=` on port 2, see
 * Uart3_Send in src/app/uart_ring.c). The guard is the net below it, for that and for anything
 * else that leaves the driver on: a transmit interrupt that never comes with bytes still in the
 * ring (TxIntStat stays SET, and Uart3_Send then only waits for that interrupt), or a cause
 * nobody has found yet. It touches UART3 and P2.13 only.
 *
 * How. Task07 calls it before it looks for received bytes, about every 160 ms, and only while
 * the inverter is the slave. The bus counts as stuck when at CE_BUSGUARD_CALLS calls in a row
 *   - P2.13 is high,
 *   - the transmitter is completely empty (TEMT: holding and shift register), and
 *   - neither index of the transmit ring has moved since the call before.
 * Then the transmit side goes back to its idle state. It is on purpose not decided by
 * TxIntStat, which is wrong in the case of the lost interrupt.
 *
 * Why it cannot cut a reply short. While bytes go out TEMT is 0: the interrupt refills the
 * transmitter as soon as it is empty and waits in the interrupt for the last byte, so the task
 * does not run in between. A call that did see TEMT = 1 would have to see it three times, at
 * least one period of Task07 apart, with the ring standing still. A stuck bus is free again
 * after about half a second; the master loses the request it was waiting for.
 *
 * CE_Rs485_GuardCount: how often the guard had to act since the start, Modbus register
 * CE_REG_RS485_GUARD. It should stay 0; a client that logs it shows whether the inverter ever
 * was in that state. */
#include <stdint.h>
#include "lpc17xx_uart.h"
#include "me3k_enums.h"
#include "me3k/ce.h"
#include "me3k/hw.h"
#include "me3k/modbus.h"

#define CE_BUSGUARD_CALLS 3

static volatile uint16_t s_guardCount;

void CE_Rs485_BusGuard(void)
{
	static uint32_t s_head, s_tail;
	static uint8_t s_calls;
	uint32_t head = g_uart3Ring.tx_head;
	uint32_t tail = g_uart3Ring.tx_tail;

	if (!(LPC_GPIO2->FIOPIN & (1 << 13)) || UART_CheckBusy((LPC_UART_TypeDef *)LPC_UART3) == SET)
	{
		s_calls = 0;                        /* receiving, or sending: nothing wrong */
		return;
	}
	if (s_calls == 0 || head != s_head || tail != s_tail)
	{
		s_head = head;
		s_tail = tail;
		s_calls = 1;                        /* first call that looks stuck, or the ring has moved */
		return;
	}
	if (++s_calls < CE_BUSGUARD_CALLS)
		return;
	s_calls = 0;
	UART_IntConfig((LPC_UART_TypeDef *)LPC_UART3, UART_INTCFG_THRE, DISABLE);
	__BUF_RESET(g_uart3Ring.tx_head);       /* what was left of a reply is too old to be sent */
	__BUF_RESET(g_uart3Ring.tx_tail);
	g_uart3TxIntStat = RESET;               /* the transmit state of UART3 */
	LPC_GPIO2->FIOCLR = 1 << 13;            /* listen again */
	if (s_guardCount != 0xFFFF)
		s_guardCount++;
}

uint16_t CE_Rs485_GuardCount(void)
{
	return s_guardCount;
}
