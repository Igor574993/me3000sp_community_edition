/* Cortex-M3 exception handlers (Sofar's own, the vector table at 0x18000 points here): the
 * faults loop forever; NMI_Handler is also the default for every unused interrupt. */
#include <stdint.h>
#include "me3k/system.h"
#include "me3k/ce.h"


/* 0x53C20 */
void NMI_Handler(void)
{
	CE_RESTART_NOTE_IF_NONE(CE_RR_CRASH);   /* CE_MODIFIED: one store, see me3k/ce.h */
	Sys_Reset(1);
}

/* 0x56B0C */
void HardFault_Handler(void)
{
	CE_RESTART_NOTE_IF_NONE(CE_RR_CRASH);   /* CE_MODIFIED: one store, then the watchdog as before (me3k/ce.h) */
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
