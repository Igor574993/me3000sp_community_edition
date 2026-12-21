/* include/me3k/system.h - start-up, tasks, interrupts, timers, watchdogs, updates, restarts.
 * The prototypes of the functions defined in the files named below, with the types of their
 * definitions. Each C file includes the headers of the functions it defines, so the compiler
 * checks prototype and definition. A new function gets its prototype here, not an extern
 * declaration in the C files that call it. At the end: the global data of the subsystem with
 * plain C types, by address (most of it has no C definition: the build places it at its
 * address in the original image, config/symbols.txt). */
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
void ExtHeartbeat_Watch(void);

/* ---- src/app/fw_update.c ---- */
/* firmware update by XMODEM on UART0: mode 1 = ARM (mark EEPROM, jump to the bootloader), 2 / 3 = DSP 'M' / ... */
int FwUpdate_Xmodem(void);

/* ---- src/app/gen_simple.c ---- */
void SoftClock_HourHook(void);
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

/* ---- src/app/irq_priv.c ---- */
/* critical section: op 4, disable IRQ 1 (TIMER0), CONTROL = 1 */
void Timer0Irq_DisablePriv(void);
void SysInfo_NoLine(void);

/* ---- src/app/events_defaults.c ---- */
void SysInfo_PageHook(void);

/* ---- src/app/sys_helpers.c ---- */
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
/* every 5 ticks; BatCan_PollStep every 21st pass while the battery type is 0 */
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

/* ---- gcc/port/os_cpu_a.S ---- */
/* start the image whose vector table is at vectors: SP = vectors[0], PC = vectors[1] */
void JumpToImage(const uint32_t *vectors);

/* g_fwUpdateReq: a firmware update requested over Modbus */
typedef struct { uint8_t mode; uint8_t pad[3]; uint32_t baud; } FwUpdateReq_t;   /* mode: register 0x438 (1 ARM, 2 DSPM, 3 DSPS); baud: 100 x register 0x439 (0x60 = 9600; stored, never read) */

/* gcc/port/os_cpu_a.S: the same as JumpToImage, with the vector table's address as a number */
void JumpToImage2(uint32_t vectors);
void SystemInit(void);                  /* src/nxp/system_LPC17xx.c */
void Gpio_Init(void);                   /* src/nxp/gpio_init.c */

/* ---- data (RAM / flash addresses and notes from config/symbols.txt) ---- */
/* vector table (start of the application image); startup_lpc17xx.s */
extern uint32_t __Vectors[];   /* 0x18000 */
/* "P01651951.1301.1325" (firmware signature) */
extern const char k_fwSignature[];   /* 0x59DCC */
extern const uint8_t k_fwVersion[4];   /* 0x59DE0 "V364" (CE_MODIFIED, was "V360"; tools/gcc_gen.py CONST_PATCHES): the vendor version this is built from */
/* 0 = stop feeding the watchdog (reset); 0 = stop feeding (reset) */
extern uint8_t g_wdtFeedEnable;   /* 0x10000000 */
/* LED P0.8 mode: 1 off, 2 blink, 3 on (state 2/5 on, 0/1 blink) */
extern uint8_t g_ledMode0;   /* 0x1000000F */
/* LED P0.22 mode: 1 off, 2 blink, 3 on (state 4/5 on, 0/3 blink) */
extern uint8_t g_ledMode1;   /* 0x10000010 */
/* LED P0.9 (fault) mode: on in states 6/7 or on any fault flag */
extern uint8_t g_ledMode2;   /* 0x10000011 */
/* "AM" name seen once (type 4 handler) */
extern uint8_t g_rx359SeenType4;   /* 0x10000424 the same for the battery type 4 receiver */
/* "AM" seen once (AMASS) */
extern uint8_t g_rx359Seen;   /* 0x10000425 0x359 received since the last 0x35E (battery type detection: 'AM' then means Amass) */
/* index of g_taskAlive (not the task's number) */
enum {
	TASKALIVE_KEYS       = 0,   /* Task05 */
	TASKALIVE_UI         = 1,   /* Task06 */
	TASKALIVE_SUPERVISOR = 2,   /* Task08 */
	TASKALIVE_CLOCK      = 3,   /* soft_clock.c */
	TASKALIVE_RS485      = 4,   /* Task07 */
	TASKALIVE_WIFI       = 5,   /* Task10 */
	TASKALIVE_LEDS       = 6    /* Task11 */
};
extern uint16_t g_taskAlive[8];   /* 0x10001668 alive counters of the tasks */
/* ADC channels 0,1,2,3,5 in mV */
extern uint32_t g_adcMv[5];   /* 0x10005F68 */
/* CMSIS system_LPC17xx.c core clock (Hz) */
extern uint32_t SystemCoreClock;   /* 0x2007C000 */
/* CMSIS V1.x core clock (Hz), set by SystemInit; (RW data of the original; the gcc build pins it
 * there too) */
extern uint32_t SystemFrequency;   /* 0x2007C004 */
/* TIMER1 interrupt counter (wraps at 15) */
extern uint16_t g_timer1Cnt1;   /* 0x2007C008 */
/* TIMER1 interrupt counter (wraps at 15) */
extern uint16_t g_timer1Cnt2;   /* 0x2007C00A */
/* g_armUpdateFlag. Constants only (me3k_enums.h says why). */
enum {
	ARMUPD_NONE   = 0x55,
	ARMUPD_SERIAL = 0xA5,   /* the boot loader takes the image over UART0 */
	ARMUPD_CARD   = 0xAA    /* ... from the SD card */
};

/* g_fwUpdateReq.mode, register REG_FW_UPDATE_TARGET */
enum {
	FWUPD_ARM   = 1,
	FWUPD_DSP_M = 2,
	FWUPD_DSP_S = 3
};

/* ARM update flag, EEPROM 0x2000 (0xA5 requested, 0xAA pending, 0x55 none); = ARM update pending
 * (EEPROM 0x2000); = ARM update requested (EEPROM 0x2000) */
extern uint8_t g_armUpdateFlag;   /* 0x2007C0A2 */
/* 1 = the once-a-day bootloader jump is done; re-armed 00:00..00:04; EEPROM 0x130A */
extern uint8_t g_dailyRestartDone;   /* 0x2007C152 */
extern uint8_t g_unk_2007c164;   /* 0x2007C164 only cleared (Task08, test values), never set or read */
extern uint16_t g_dailyRestartTicks;   /* 0x2007C1B4 */
/* low count */
extern uint8_t g_pin29HighCnt;   /* 0x2007C1B6 */
/* high count */
extern uint8_t g_pin29LowCnt;   /* 0x2007C1B7 */
/* 0..30 counter */
extern uint8_t g_task09Seconds;   /* 0x2007C1BC */
/* passes since the last remote heartbeat (passive cmd 0x104 timeout) */
extern uint8_t g_remoteTimeoutCnt;   /* 0x2007C1BD */
extern uint16_t g_lastState;   /* 0x2007C1C0 */
/* second counter of Task08 */
extern uint32_t g_task08Seconds;   /* 0x2007C1C4 */
extern const char *g_txtInfoBattCycles[];   /* 0x2007DF20 "Batt Cycles:" */
extern FwUpdateReq_t g_fwUpdateReq;   /* 0x2007E154 a firmware update requested over Modbus */
extern uint8_t g_fwUpdatePending;   /* 0x2007E15C firmware update pending (set by Modbus); the XMODEM buffer follows it */
/* XMODEM packet buffer (1030 bytes) */
extern uint8_t g_xmodemBuf[1030];   /* 0x20081C30 */
extern uint32_t __bss_end[];   /* linker script gcc/me3k.ld */
extern uint32_t __bss_start[];   /* linker script gcc/me3k.ld */
extern uint32_t __data_end[];   /* linker script gcc/me3k.ld */
extern uint32_t __data_lma[];   /* linker script gcc/me3k.ld */
extern uint32_t __data_start[];   /* linker script gcc/me3k.ld */
extern char __heap_end[];   /* linker script gcc/me3k.ld */
extern char __heap_start[];   /* linker script gcc/me3k.ld */
/* gcc/port/syscalls.c: bytes of the heap area never handed to malloc (the least free since the start) */
uint32_t Heap_NeverUsed(void);
/* {lma, vma, bytes}..., {0, 0, 0} */
extern const uint32_t __me3k_copy_table[];   /* gcc/gen/ramdata.S */
/* {address, bytes}..., {0, 0} */
extern const uint32_t __me3k_zero_table[];   /* gcc/gen/ramdata.S */

#endif
