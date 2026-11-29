/* Cortex-M3 exception handlers (Sofar's own, the vector table at 0x18000 points here): the
 * faults loop forever; NMI_Handler is also the default for every unused interrupt. */
#include <stdint.h>

extern __declspec(noreturn) void Sys_Reset(int code);   /* 0x4CFF4 */

/* 0x53C20 */
void NMI_Handler(void)
{
	Sys_Reset(1);
}

/* 0x56B0C */
void HardFault_Handler(void)
{
	while (1);
}

/* 0x57108 */
void MemManage_Handler(void)
{
	while (1);
}

/* 0x5098A */
void BusFault_Handler(void)
{
	while (1);
}

/* 0x58BC4 */
void UsageFault_Handler(void)
{
	while (1);
}

/* 0x53C1C */
void DebugMon_Handler(void)
{
	while (1);
}
