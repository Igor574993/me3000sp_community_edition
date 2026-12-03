/* include/me3k/system.h - start-up, tasks, interrupts, timers, watchdogs, updates, restarts.
 * The prototypes of the functions defined in the files named below, with the types of their
 * definitions. Each C file includes the headers of the functions it defines, so the compiler
 * checks prototype and definition. A new function gets its prototype here, not an extern
 * declaration in the C files that call it. */
#ifndef ME3K_SYSTEM_H
#define ME3K_SYSTEM_H

#include <stdint.h>

/* ---- gcc/port/startup.c ---- */
__attribute__((noreturn)) void Reset_Handler(void);

/* ---- src/app/adc_app.c ---- */
void Adc_Setup(void);
/* read the five channels once any of them has a result (always returns 1) */
uint8_t Adc_Read(void);

/* ---- src/app/arm_update.c ---- */
/* "Start Update": find ARM.hex / ARM.bin on the SD card and mark the update for the boot loader */
void ArmUpdate_Start(void);

/* ---- src/app/can_bms.c ---- */
void CAN_IRQHandler(void);

/* ---- src/app/ee_misc.c ---- */
/* Sofar's link watchdog. */
void LinkWatchdog_Check(void);
/* Sofar's daily restart of the controller. */
void DailyRestart_Check(void);
/* the state test of the decision: 0 Wait, 6 Fault, 7 Permanent fault */
int DailyRestart_StateOk(void);
/* serviceHold: an update or a service screen runs; an update restarts by itself (the original returns at ... */
int DailyRestart_Held(void);
/* Sofar's EEPROM writes before the jump: done for today, the force-charge state, the 0x2000 mark */
void DailyRestart_SaveFlags(void);

/* ---- src/app/eint2.c ---- */
void EINT2_IRQHandler(void);
/* EINT2, edge sensitive, rising edge, priority 15 */
void Eint2_Setup(void);

/* ---- src/app/exceptions.c ---- */
void NMI_Handler(void);
void HardFault_Handler(void);
void MemManage_Handler(void);
void BusFault_Handler(void);
void UsageFault_Handler(void);
void DebugMon_Handler(void);

/* ---- src/app/ext_wdog.c ---- */
void maybe_ExtWatchdog_Poll(void);

/* ---- src/app/fw_update.c ---- */
/* firmware update by XMODEM on UART0: mode 1 = ARM (mark EEPROM, jump to the bootloader), 2 / 3 = DSP 'M' / ... */
int FwUpdate_Xmodem(void);

/* ---- src/app/gen_simple.c ---- */
void Nop_3997c(void);
void Timer3_Jobs(void);
void TIMER0_IRQHandler(void);

/* ---- src/app/gen_simple2.c ---- */
void Key_HoldAction(void);

/* ---- src/app/i2c_irq.c ---- */
void I2C0_IRQHandler(void);
void I2C1_IRQHandler(void);

/* ---- src/app/main.c ---- */
int main(void);

/* ---- src/app/meter.c ---- */
/* critical section: op 4, enable IRQ 1 (TIMER0), CONTROL = 1 */
void Timer0Irq_EnablePriv(void);

/* ---- src/app/misc_small.c ---- */
uint8_t Xm_GetByte(uint8_t *p);
/* up to n + 1 tries of Xm_GetByte */
uint8_t Xm_InByte(uint32_t n, uint8_t *p);
void Xm_FlushInput(void);
void Xm_OutByte(uint8_t c);

/* ---- src/app/nvic_enable.c ---- */
void NVIC_EnableIRQ2(int IRQn);
void NVIC_DisableIRQ2(int IRQn);

/* ---- src/app/nvic_setprio.c ---- */
uint8_t NVIC_SetPriorityEnable(int32_t irq, uint32_t prio);

/* ---- src/app/pin29_state.c ---- */
void Pin29State_Update(void);

/* ---- src/app/soft_clock.c ---- */
/* Task09: woken every second by the soft clock; runs the per-second jobs and the minute / hour / day / week ... */
void Task09_Calendar(void *pdata);

/* ---- src/app/sys_1d0.c ---- */
/* critical section: op 4, disable IRQ 1 (TIMER0), CONTROL = 1 */
void Timer0Irq_DisablePriv(void);
void Nop_1d1d8(void);

/* ---- src/app/sys_24x.c ---- */
void Nop_24f80(void);

/* ---- src/app/sys_4xx.c ---- */
/* uC/OS-II tick */
void SysTick_Handler(void);
__attribute__((noreturn)) void Sys_Reset(uint8_t mode);

/* ---- src/app/sys_misc2.c ---- */
/* TIMER1: 1 MHz tick (prescale 24), match 0 every 10000 ticks, interrupt + reset */
void Timer1_Setup(void);
/* TIMER3: prescale 24000 (1 kHz), match 0 every 250 ticks, interrupt + reset */
void Timer3_Setup(void);
/* TIMER0: prescale 24000 (1 kHz), match 0 every 20 ticks, interrupt + reset */
void Timer0_Setup(void);

/* ---- src/app/task05_keys.c ---- */
void Task05_Keys(void *pdata);

/* ---- src/app/task06.c ---- */
void Task06_InternalLink(void *pdata);

/* ---- src/app/task07_energy.c ---- */
void Task07_Rs485(void *pdata);

/* ---- src/app/task08.c ---- */
void Task08_Supervisor(void *pdata);

/* ---- src/app/task09.c ---- */
void Task09_PeriodicJobs(void);

/* ---- src/app/task09_minute.c ---- */
void Task09_MinuteJobs(void);

/* ---- src/app/task10_uart0.c ---- */
void Task10_Uart0(void *pdata);

/* ---- src/app/task11_leds.c ---- */
void Task11_Indicators(void *pdata);

/* ---- src/app/task12_13.c ---- */
/* every 5 ticks; likely_BatCan_PollStep every 21st pass while the battery type is 0 */
void Task12_Poll(void *pdata);
/* every 100 ticks: Meter_PollStep(g_meterProto), and the meter when enabled (0x55) */
void Task_Prio13(void *pdata);

/* ---- src/app/timer_irq.c ---- */
/* every 16th tick wakes Task07 and Task10 */
void TIMER1_IRQHandler(void);
void TIMER2_IRQHandler(void);
void TIMER3_IRQHandler(void);

/* ---- src/app/xmodem.c ---- */
int xmodemReceive(uint8_t *buf, int n);

#endif
