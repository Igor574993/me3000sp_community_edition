/* uart_set_divisors (0x58B2E), Sofar's version (the NXP one computes the divisors). */
#include "lpc17xx_uart.h"

/* 0x58B2E - Sofar's replacement of NXP's uart_set_divisors: fixed DLL / FDR per baud rate for
 * an 18 MHz PCLK (no return value is set) */
void uart_set_divisors(LPC_UART_TypeDef *UARTx, uint32_t baudrate)
{
	if (baudrate == 9600) {
		UARTx->LCR = 0x83; UARTx->DLL = 0x68; UARTx->FDR = 0x21; UARTx->DLM = 0; UARTx->LCR = 3;
	} else if (baudrate == 38400) {
		UARTx->LCR = 0x83; UARTx->DLL = 0x1A; UARTx->FDR = 0x21; UARTx->DLM = 0; UARTx->LCR = 3;
	} else if (baudrate == 19200) {
		UARTx->LCR = 0x83; UARTx->DLL = 0x34; UARTx->FDR = 0x21; UARTx->DLM = 0; UARTx->LCR = 3;
	} else if (baudrate == 57600) {
		UARTx->LCR = 0x83; UARTx->DLL = 0x11; UARTx->FDR = 0xF8; UARTx->DLM = 0; UARTx->LCR = 3;
	} else if (baudrate == 115200) {
		UARTx->LCR = 0x83; UARTx->DLL = 0x08; UARTx->FDR = 0x85; UARTx->DLM = 0; UARTx->LCR = 3;
	}
}
