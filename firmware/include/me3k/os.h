/* include/me3k/os.h - the uC/OS-II calls of the application and its semaphores and mutexes.
 * The kernel (src/ucos2) has the full types in ucos_ii.h; this header gives the application what it
 * uses, with the parameter types of the definitions in src/ucos2/ucos_ii.c (INT8U = uint8_t,
 * INT16U = uint16_t). Both headers may be included together. */
#ifndef ME3K_OS_H
#define ME3K_OS_H

#include <stdint.h>

typedef struct os_event OS_EVENT;
typedef unsigned int OS_STK;

#define OS_NO_ERR            0
#define OS_TIMEOUT          10

void __svc(0) OS_Svc(int op);           /* the SVC handler of the port (os_cpu_a.s) */
#define OS_ENTER_CRITICAL()  OS_Svc(2)
#define OS_EXIT_CRITICAL()   OS_Svc(3)
#define OS_SET_PRIVILEGED()  OS_Svc(4)   /* the caller privileged until OS_SET_UNPRIVILEGED() */

void OSInit(void);
void OSStart(void);
void OSIntEnter(void);
void OSIntExit(void);
void OSTimeTick(void);
void OSTimeDly(uint16_t ticks);
uint8_t OSTimeDlyHMSM(uint8_t hours, uint8_t minutes, uint8_t seconds, uint16_t milli);
uint8_t OSTaskCreate(void (*task)(void *pd), void *pdata, OS_STK *ptos, uint8_t prio);
OS_EVENT *OSSemCreate(uint16_t cnt);
void OSSemPend(OS_EVENT *pevent, uint16_t timeout, uint8_t *err);
uint8_t OSSemPost(OS_EVENT *pevent);
void OSSemSet(OS_EVENT *pevent, uint16_t cnt, uint8_t *err);
OS_EVENT *OSMutexCreate(uint8_t prio, uint8_t *err);
void OSMutexPend(OS_EVENT *pevent, uint16_t timeout, uint8_t *err);
uint8_t OSMutexPost(OS_EVENT *pevent);
void OS_SetUnprivileged(void);         /* gcc/port/os_cpu_a.S: CONTROL = 1 (thread mode unprivileged) */
#define OS_SET_UNPRIVILEGED()  OS_SetUnprivileged()

/* the semaphores and mutexes (created in main and the tasks) */
extern OS_EVENT *g_semTask05;           /* 0x2007C010 wakes task 5 */
extern OS_EVENT *g_semTask06;           /* 0x2007C014 task 6 (internal link, menu keys) */
extern OS_EVENT *g_semTask07;           /* 0x2007C02C task 7 */
extern OS_EVENT *g_semTask08;           /* 0x2007C018 task 8 */
extern OS_EVENT *g_semTask09;           /* 0x2007C038 task 9 */
extern OS_EVENT *g_semTask10;           /* 0x2007C040 task 10 */
extern OS_EVENT *g_semTask11;           /* 0x2007C034 task 11 */
extern OS_EVENT *g_semInternalLinkRx;   /* 0x2007C030 a byte from the DSPs (UART1); set to 0 before each frame */
extern OS_EVENT *g_semUart2Rx;          /* 0x2007C03C a byte from the battery (UART2); set to 0 before each request */
extern OS_EVENT *g_mtx0;                /* 0x2007C3C8 mutex, priority 0 */
extern OS_EVENT *g_mtx1;                /* 0x2007C01C mutex, priority 1 */
extern OS_EVENT *g_mtx3;                /* 0x2007C024 mutex, priority 3 */
extern OS_EVENT *g_mtx4;                /* 0x2007C020 mutex, priority 4 */
extern OS_EVENT *g_mtxInternalLink;     /* 0x2007C028 mutex, priority 2: the UART1 senders to the DSPs */

void OS_Sched(void);
/* the task stacks (main). CE_MODIFIED: Task07 (256 words in the original) and Task10 (256) grow in
 * place into the slots of Task11 and Task12, which move to RAM2F (.stacks in gcc/me3k.ld; Task11
 * 128 -> 256 words): with a chain of nested interrupts on top of their deepest path these three
 * would not fit (tools/stackcheck.py). */
extern OS_STK g_stkTask05[256], g_stkTask06[1024], g_stkTask07[384], g_stkTask08[512], g_stkTask09[512];
extern OS_STK g_stkTask10[512], g_stkTask11[256], g_stkTask12[256], g_stkTask13[256];

#endif
