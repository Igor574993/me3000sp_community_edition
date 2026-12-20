/* uC/OS-II V2.52 types, configuration and kernel globals as used by the ME3000SP firmware
 * (reconstructed: the layout follows the firmware, see config/names_ucos2.tsv). */
#ifndef UCOS_II_H
#define UCOS_II_H
#include <stdint.h>

typedef unsigned char  BOOLEAN;
typedef unsigned char  INT8U;
typedef signed   char  INT8S;
typedef unsigned short INT16U;
typedef signed   short INT16S;
typedef unsigned int   INT32U;
typedef signed   int   INT32S;
typedef unsigned int   OS_STK;
typedef unsigned int   OS_CPU_SR;

/* port: critical sections and the context switch go through SVC 0 (r0 = op) */
void __svc(0) OS_Svc(int op);
#define OS_CRITICAL_METHOD   1
#define OS_ENTER_CRITICAL()  OS_Svc(2)
#define OS_EXIT_CRITICAL()   OS_Svc(3)
#define OS_SET_PRIVILEGED()  OS_Svc(4)   /* the caller privileged until OS_SET_UNPRIVILEGED() (me3k/os.h) */
#define OS_TASK_SW()         OS_Svc(0)
#define OS_STK_GROWTH        1

#define OS_VERSION              252
#define OS_LOWEST_PRIO          63
#define OS_MAX_EVENTS           68
#define OS_MAX_FLAGS            15
#define OS_MAX_MEM_PART         15
#define OS_MAX_QS               12
#define OS_MAX_TASKS            20
#define OS_N_SYS_TASKS          2
#define OS_TICKS_PER_SEC        100
#define OS_TASK_IDLE_STK_SIZE   256
#define OS_TASK_STAT_STK_SIZE   256
#define OS_EVENT_TBL_SIZE       ((OS_LOWEST_PRIO) / 8 + 1)
#define OS_RDY_TBL_SIZE         ((OS_LOWEST_PRIO) / 8 + 1)
#define OS_TASK_IDLE_ID         65535
#define OS_TASK_STAT_ID         65534
#define OS_IDLE_PRIO            (OS_LOWEST_PRIO)
#define OS_STAT_PRIO            (OS_LOWEST_PRIO - 1)
#define OS_TASK_OPT_STK_CHK     0x0001
#define OS_TASK_OPT_STK_CLR     0x0002

#define OS_TASK_CREATE_EXT_EN   1
#define OS_TASK_STAT_EN         1
#define OS_TASK_DEL_EN          1
#define OS_TIME_GET_SET_EN      1
#define OS_FLAG_EN              1
#define OS_MEM_EN               1
#define OS_Q_EN                 1
#define OS_MBOX_EN              1
#define OS_SEM_EN               1
#define OS_MUTEX_EN             1

#define FALSE 0
#define TRUE  1

#define OS_EVENT_TYPE_UNUSED    0
#define OS_EVENT_TYPE_MBOX      1
#define OS_EVENT_TYPE_Q         2
#define OS_EVENT_TYPE_SEM       3
#define OS_EVENT_TYPE_MUTEX     4
#define OS_EVENT_TYPE_FLAG      5

#define OS_STAT_RDY     0x00
#define OS_STAT_SEM     0x01
#define OS_STAT_MBOX    0x02
#define OS_STAT_Q       0x04
#define OS_STAT_SUSPEND 0x08
#define OS_STAT_MUTEX   0x10
#define OS_STAT_FLAG    0x20

#define OS_NO_ERR            0
#define OS_ERR_EVENT_TYPE    1
#define OS_ERR_PEND_ISR      2
#define OS_ERR_POST_NULL_PTR 3
#define OS_ERR_PEVENT_NULL   4
#define OS_TIMEOUT          10
#define OS_PRIO_EXIST       40
#define OS_PRIO_ERR         41
#define OS_PRIO_INVALID     42
#define OS_SEM_OVF          50
#define OS_TASK_DEL_ERR     60
#define OS_TASK_DEL_IDLE    61
#define OS_TASK_DEL_ISR     63
#define OS_NO_MORE_TCB      70
#define OS_TIME_NOT_DLY     80
#define OS_TIME_INVALID_MINUTES 81
#define OS_TIME_INVALID_SECONDS 82
#define OS_TIME_INVALID_MILLI   83
#define OS_TIME_ZERO_DLY        84
#define OS_ERR_NOT_MUTEX_OWNER 120

typedef INT16U OS_FLAGS;

typedef struct os_event {
	INT8U   OSEventType;                    /* 0 */
	INT8U   OSEventGrp;                     /* 1 */
	INT16U  OSEventCnt;                     /* 2 */
	void   *OSEventPtr;                     /* 4 */
	INT8U   OSEventTbl[OS_EVENT_TBL_SIZE];  /* 8 */
} OS_EVENT;

typedef struct {
	INT8U   OSFlagType;
	void   *OSFlagWaitList;
	OS_FLAGS OSFlagFlags;
} OS_FLAG_GRP;

typedef struct {
	void   *OSFlagNodeNext;
	void   *OSFlagNodePrev;
	void   *OSFlagNodeTCB;
	void   *OSFlagNodeFlagGrp;
	OS_FLAGS OSFlagNodeFlags;
	INT8U   OSFlagNodeWaitType;
} OS_FLAG_NODE;

typedef struct {
	void   *OSMemAddr;
	void   *OSMemFreeList;
	INT32U  OSMemBlkSize;
	INT32U  OSMemNBlks;
	INT32U  OSMemNFree;
} OS_MEM;

typedef struct os_q {
	struct os_q *OSQPtr;
	void   **OSQStart;
	void   **OSQEnd;
	void   **OSQIn;
	void   **OSQOut;
	INT16U  OSQSize;
	INT16U  OSQEntries;
} OS_Q;

typedef struct os_tcb {
	OS_STK  *OSTCBStkPtr;          /* 0x00 */
	void    *OSTCBExtPtr;          /* 0x04 */
	OS_STK  *OSTCBStkBottom;       /* 0x08 */
	INT32U   OSTCBStkSize;         /* 0x0C */
	INT16U   OSTCBOpt;             /* 0x10 */
	INT16U   OSTCBId;              /* 0x12 */
	struct os_tcb *OSTCBNext;      /* 0x14 */
	struct os_tcb *OSTCBPrev;      /* 0x18 */
	OS_EVENT *OSTCBEventPtr;       /* 0x1C */
	void    *OSTCBMsg;             /* 0x20 */
	OS_FLAG_NODE *OSTCBFlagNode;   /* 0x24 */
	OS_FLAGS OSTCBFlagsRdy;        /* 0x28 */
	INT16U   OSTCBDly;             /* 0x2A */
	INT8U    OSTCBStat;            /* 0x2C */
	INT8U    OSTCBPrio;            /* 0x2D */
	INT8U    OSTCBX;               /* 0x2E */
	INT8U    OSTCBY;               /* 0x2F */
	INT8U    OSTCBBitX;            /* 0x30 */
	INT8U    OSTCBBitY;            /* 0x31 */
	BOOLEAN  OSTCBDelReq;          /* 0x32 */
} OS_TCB;

extern INT32U   OSCtxSwCtr;
extern OS_EVENT *OSEventFreeList;
extern OS_EVENT OSEventTbl[OS_MAX_EVENTS];
extern OS_FLAG_GRP OSFlagTbl[OS_MAX_FLAGS];
extern OS_FLAG_GRP *OSFlagFreeList;
extern INT8S    OSCPUUsage;
extern INT32U   OSIdleCtrMax;
extern INT32U   OSIdleCtrRun;
extern BOOLEAN  OSStatRdy;
extern OS_STK   OSTaskStatStk[OS_TASK_STAT_STK_SIZE];
extern INT8U    OSIntNesting;
extern INT8U    OSIntExitY;
extern INT8U    OSLockNesting;
extern INT8U    OSPrioCur;
extern INT8U    OSPrioHighRdy;
extern INT8U    OSRdyGrp;
extern INT8U    OSRdyTbl[OS_RDY_TBL_SIZE];
extern BOOLEAN  OSRunning;
extern INT8U    OSTaskCtr;
extern volatile INT32U OSIdleCtr;
extern OS_STK   OSTaskIdleStk[OS_TASK_IDLE_STK_SIZE];
extern OS_TCB  *OSTCBCur;
extern OS_TCB  *OSTCBFreeList;
extern OS_TCB  *OSTCBHighRdy;
extern OS_TCB  *OSTCBList;
extern OS_TCB  *OSTCBPrioTbl[OS_LOWEST_PRIO + 1];
extern OS_TCB   OSTCBTbl[OS_MAX_TASKS + OS_N_SYS_TASKS];
extern OS_MEM  *OSMemFreeList;
extern OS_MEM   OSMemTbl[OS_MAX_MEM_PART];
extern OS_Q    *OSQFreeList;
extern OS_Q     OSQTbl[OS_MAX_QS];
extern volatile INT32U OSTime;

extern INT8U const OSMapTbl[];
extern INT8U const OSUnMapTbl[];

/* port hooks (os_cpu_c.c) */
void OSInitHookBegin(void);
void OSInitHookEnd(void);
void OSTaskIdleHook(void);
void OSTaskStatHook(void);
void OSIntCtxSw(void);
void OSTCBInitHook(OS_TCB *ptcb);
void OSTaskCreateHook(OS_TCB *ptcb);
void OSTaskDelHook(OS_TCB *ptcb);
void OSTimeTickHook(void);

void OSInit(void);
void OSIntEnter(void);
void OSIntExit(void);
void OS_Sched(void);
void OS_TaskIdle(void *pdata);
void OS_TaskStat(void *pdata);
void OS_EventWaitListInit(OS_EVENT *pevent);
void OS_FlagInit(void);
void OS_MemInit(void);
void OS_QInit(void);
void OSTimeDly(INT16U ticks);
#define OS_EVENT_EN 1
INT8U OS_EventTaskRdy(OS_EVENT *pevent, void *msg, INT8U msk);
void OS_EventTaskWait(OS_EVENT *pevent);
void OS_EventTO(OS_EVENT *pevent);
INT8U OS_TCBInit(INT8U prio, OS_STK *ptos, OS_STK *pbos, INT16U id, INT32U stk_size, void *pext, INT16U opt);
void OS_FlagUnlink(OS_FLAG_NODE *pnode);
INT8U OSTaskCreateExt(void (*task)(void *pd), void *pdata, OS_STK *ptos, INT8U prio, INT16U id,
                      OS_STK *pbos, INT32U stk_size, void *pext, INT16U opt);
#endif
