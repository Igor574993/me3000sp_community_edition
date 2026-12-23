/* uC/OS-II V2.52 kernel (Micrium, Jean J. Labrosse) as built into the ME3000SP firmware:
 * os_core.c / os_flag.c / os_mem.c / os_q.c ... rewritten from the V2.52 structure and checked
 * against the firmware function by function. */
#include "ucos_ii.h"

/* ------------------------------------------------------------------ os_core.c */

static void OS_InitEventList(void);
static void OS_InitMisc(void);
static void OS_InitRdyList(void);
static void OS_InitTaskIdle(void);
static void OS_InitTaskStat(void);
static void OS_InitTCBList(void);

/* 0x376A8 */
void  OSInit (void)
{
#if OS_VERSION >= 204
    OSInitHookBegin();
#endif
    OS_InitMisc();
    OS_InitRdyList();
    OS_InitTCBList();
    OS_InitEventList();
#if (OS_VERSION >= 251) && (OS_FLAG_EN > 0) && (OS_MAX_FLAGS > 0)
    OS_FlagInit();
#endif
#if (OS_MEM_EN > 0) && (OS_MAX_MEM_PART > 0)
    OS_MemInit();
#endif
#if (OS_Q_EN > 0) && (OS_MAX_QS > 0)
    OS_QInit();
#endif
    OS_InitTaskIdle();
#if OS_TASK_STAT_EN > 0
    OS_InitTaskStat();
#endif
#if OS_VERSION >= 204
    OSInitHookEnd();
#endif
}

/* 0x376D8 - Sofar's port does the interrupt-level context switch in C: pend PendSV */
void  OSIntCtxSw (void)
{
    *(volatile INT32U *)0xE000ED04 = 0x10000000;
}

/* 0x376E8 */
void  OSIntEnter (void)
{
    if (OSRunning == TRUE) {
        if (OSIntNesting < 255) {
            OSIntNesting++;
        }
    }
}

/* 0x3770C */
void  OSIntExit (void)
{
    if (OSRunning == TRUE) {
        OS_ENTER_CRITICAL();
        if (OSIntNesting > 0) {
            OSIntNesting--;
        }
        if ((OSIntNesting == 0) && (OSLockNesting == 0)) {
            OSIntExitY    = OSUnMapTbl[OSRdyGrp];
            OSPrioHighRdy = (INT8U)((OSIntExitY << 3) + OSUnMapTbl[OSRdyTbl[OSIntExitY]]);
            /* CE_MODIFIED: OSTCBHighRdy is set together with OSPrioHighRdy, also when no switch
             * is asked for. V2.52 (and Sofar's firmware) set it only inside the "if" below. On
             * this port the switch is done later, by PendSV, from the pair OSPrioHighRdy /
             * OSTCBHighRdy. A second interrupt before PendSV runs could make the current task
             * the highest ready one again: OSPrioHighRdy was then the current priority, but
             * OSTCBHighRdy still pointed to the task chosen by the first interrupt. PendSV
             * resumed that task under the priority of the current one; the current task was
             * never resumed (it counted as running) and the tasks below it starved. Seen in
             * the emulator for Task07 (RS485): no reply any more, until a key was pressed.
             * Later versions of uC/OS-II have the assignment here. With it PendSV switches to
             * the current task itself in that case, which changes nothing. */
            OSTCBHighRdy  = OSTCBPrioTbl[OSPrioHighRdy];
            if (OSPrioHighRdy != OSPrioCur) {
                OSCtxSwCtr++;
                OSIntCtxSw();
            }
        }
        OS_EXIT_CRITICAL();
    }
}

/* 0x39144 */
void  OS_EventWaitListInit (OS_EVENT *pevent)
{
    INT8U  *ptbl;

    pevent->OSEventGrp = 0x00;
    ptbl               = &pevent->OSEventTbl[0];

#if OS_EVENT_TBL_SIZE > 0
    *ptbl++            = 0x00;
#endif
#if OS_EVENT_TBL_SIZE > 1
    *ptbl++            = 0x00;
#endif
#if OS_EVENT_TBL_SIZE > 2
    *ptbl++            = 0x00;
#endif
#if OS_EVENT_TBL_SIZE > 3
    *ptbl++            = 0x00;
#endif
#if OS_EVENT_TBL_SIZE > 4
    *ptbl++            = 0x00;
#endif
#if OS_EVENT_TBL_SIZE > 5
    *ptbl++            = 0x00;
#endif
#if OS_EVENT_TBL_SIZE > 6
    *ptbl++            = 0x00;
#endif
#if OS_EVENT_TBL_SIZE > 7
    *ptbl              = 0x00;
#endif
}

/* 0x391C8 */
static  void  OS_InitEventList (void)
{
    INT16U     i;
    OS_EVENT  *pevent1;
    OS_EVENT  *pevent2;

    pevent1 = &OSEventTbl[0];
    pevent2 = &OSEventTbl[1];
    for (i = 0; i < (OS_MAX_EVENTS - 1); i++) {
        pevent1->OSEventType = OS_EVENT_TYPE_UNUSED;
        pevent1->OSEventPtr  = pevent2;
        pevent1++;
        pevent2++;
    }
    pevent1->OSEventType = OS_EVENT_TYPE_UNUSED;
    pevent1->OSEventPtr  = (OS_EVENT *)0;
    OSEventFreeList      = &OSEventTbl[0];
}

/* 0x391FC */
static  void  OS_InitMisc (void)
{
#if OS_TIME_GET_SET_EN > 0
    OSTime        = 0L;
#endif
    OSIntNesting  = 0;
    OSLockNesting = 0;
    OSTaskCtr     = 0;
    OSRunning     = FALSE;
    OSCtxSwCtr    = 0;
    OSIdleCtr     = 0L;
#if (OS_TASK_STAT_EN > 0) && (OS_TASK_CREATE_EXT_EN > 0)
    OSIdleCtrRun  = 0L;
    OSIdleCtrMax  = 0L;
    OSStatRdy     = FALSE;
#endif
}

/* 0x39250 */
static  void  OS_InitRdyList (void)
{
    INT16U   i;
    INT8U   *prdytbl;

    OSRdyGrp      = 0x00;
    prdytbl       = &OSRdyTbl[0];
    for (i = 0; i < OS_RDY_TBL_SIZE; i++) {
        *prdytbl++ = 0x00;
    }

    OSPrioCur     = 0;
    OSPrioHighRdy = 0;

    OSTCBHighRdy  = (OS_TCB *)0;
    OSTCBCur      = (OS_TCB *)0;
}

/* 0x392E8 */
static  void  OS_InitTaskIdle (void)
{
    (void)OSTaskCreateExt(OS_TaskIdle,
                          (void *)0,
                          &OSTaskIdleStk[OS_TASK_IDLE_STK_SIZE - 1],
                          OS_IDLE_PRIO,
                          OS_TASK_IDLE_ID,
                          &OSTaskIdleStk[0],
                          OS_TASK_IDLE_STK_SIZE,
                          (void *)0,
                          OS_TASK_OPT_STK_CHK | OS_TASK_OPT_STK_CLR);
}

/* 0x39320 */
static  void  OS_InitTaskStat (void)
{
    (void)OSTaskCreateExt(OS_TaskStat,
                          (void *)0,
                          &OSTaskStatStk[OS_TASK_STAT_STK_SIZE - 1],
                          OS_STAT_PRIO,
                          OS_TASK_STAT_ID,
                          &OSTaskStatStk[0],
                          OS_TASK_STAT_STK_SIZE,
                          (void *)0,
                          OS_TASK_OPT_STK_CHK | OS_TASK_OPT_STK_CLR);
}

/* 0x39298 */
static  void  OS_InitTCBList (void)
{
    INT8U    i;
    OS_TCB  *ptcb1;
    OS_TCB  *ptcb2;

    OSTCBList     = (OS_TCB *)0;
    for (i = 0; i < (OS_LOWEST_PRIO + 1); i++) {
        OSTCBPrioTbl[i] = (OS_TCB *)0;
    }
    ptcb1 = &OSTCBTbl[0];
    ptcb2 = &OSTCBTbl[1];
    for (i = 0; i < (OS_MAX_TASKS + OS_N_SYS_TASKS - 1); i++) {
        ptcb1->OSTCBNext = ptcb2;
        ptcb1++;
        ptcb2++;
    }
    ptcb1->OSTCBNext = (OS_TCB *)0;
    OSTCBFreeList    = &OSTCBTbl[0];
}

/* 0x393CC */
void  OS_Sched (void)
{
    INT8U      y;

    OS_ENTER_CRITICAL();
    if ((OSIntNesting == 0) && (OSLockNesting == 0)) {
        y             = OSUnMapTbl[OSRdyGrp];
        OSPrioHighRdy = (INT8U)((y << 3) + OSUnMapTbl[OSRdyTbl[y]]);
        if (OSPrioHighRdy != OSPrioCur) {
            OSTCBHighRdy = OSTCBPrioTbl[OSPrioHighRdy];
            OSCtxSwCtr++;
            OS_TASK_SW();
        }
    }
    OS_EXIT_CRITICAL();
}

/* 0x39538 */
void  OS_TaskIdle (void *pdata)
{
    pdata = pdata;
    for (;;) {
        OS_ENTER_CRITICAL();
        OSIdleCtr++;
        OS_EXIT_CRITICAL();
        OSTaskIdleHook();
    }
}

/* 0x39558 */
void  OS_TaskStat (void *pdata)
{
    INT32U     run;
    INT32U     max;
    INT8S      usage;

    pdata = pdata;
    while (OSStatRdy == FALSE) {
        OSTimeDly(2 * OS_TICKS_PER_SEC);
    }
    max = OSIdleCtrMax / 100L;
    for (;;) {
        OS_ENTER_CRITICAL();
        OSIdleCtrRun = OSIdleCtr;
        run          = OSIdleCtr;
        OSIdleCtr    = 0L;
        OS_EXIT_CRITICAL();
        if (max > 0L) {
            usage = (INT8S)(100L - run / max);
            if (usage >= 0) {
                OSCPUUsage = usage;
            } else {
                OSCPUUsage = 0;
            }
        } else {
            OSCPUUsage = 0;
            max        = OSIdleCtrMax / 100L;
        }
        OSTaskStatHook();
        OSTimeDly(OS_TICKS_PER_SEC);
    }
}

/* ------------------------------------------------------------------ os_flag.c */

/* 0x39170 */
void  OS_FlagInit (void)
{
    INT8U        i;
    OS_FLAG_GRP *pgrp1;
    OS_FLAG_GRP *pgrp2;

    pgrp1 = &OSFlagTbl[0];
    pgrp2 = &OSFlagTbl[1];
    for (i = 0; i < (OS_MAX_FLAGS - 1); i++) {
        pgrp1->OSFlagType     = OS_EVENT_TYPE_UNUSED;
        pgrp1->OSFlagWaitList = (void *)pgrp2;
        pgrp1++;
        pgrp2++;
    }
    pgrp1->OSFlagWaitList = (void *)0;
    OSFlagFreeList        = &OSFlagTbl[0];
}

/* ------------------------------------------------------------------ os_mem.c */

/* 0x39358 */
void  OS_MemInit (void)
{
    OS_MEM  *pmem;
    INT16U   i;

    pmem = (OS_MEM *)&OSMemTbl[0];
    for (i = 0; i < (OS_MAX_MEM_PART - 1); i++) {
        pmem->OSMemFreeList = (void *)&OSMemTbl[i+1];
        pmem->OSMemAddr     = (void *)0;
        pmem->OSMemNFree    = 0;
        pmem->OSMemNBlks    = 0;
        pmem->OSMemBlkSize  = 0;
        pmem++;
    }
    pmem->OSMemFreeList = (void *)0;
    pmem->OSMemAddr     = (void *)0;
    pmem->OSMemNFree    = 0;
    pmem->OSMemNBlks    = 0;
    pmem->OSMemBlkSize  = 0;
    OSMemFreeList       = (OS_MEM *)&OSMemTbl[0];
}

/* ------------------------------------------------------------------ os_q.c */

/* 0x3939C */
void  OS_QInit (void)
{
    INT16U  i;
    OS_Q   *pq1;
    OS_Q   *pq2;

    pq1 = &OSQTbl[0];
    pq2 = &OSQTbl[1];
    for (i = 0; i < (OS_MAX_QS - 1); i++) {
        pq1->OSQPtr = pq2;
        pq1++;
        pq2++;
    }
    pq1->OSQPtr = (OS_Q *)0;
    OSQFreeList = &OSQTbl[0];
}

/* 0x38FF8 */
INT8U  OS_EventTaskRdy (OS_EVENT *pevent, void *msg, INT8U msk)
{
    OS_TCB *ptcb;
    INT8U   x;
    INT8U   y;
    INT8U   bitx;
    INT8U   bity;
    INT8U   prio;

    y    = OSUnMapTbl[pevent->OSEventGrp];
    bity = OSMapTbl[y];
    x    = OSUnMapTbl[pevent->OSEventTbl[y]];
    bitx = OSMapTbl[x];
    prio = (INT8U)((y << 3) + x);
    if ((pevent->OSEventTbl[y] &= ~bitx) == 0x00) {
        pevent->OSEventGrp &= ~bity;
    }
    ptcb                 =  OSTCBPrioTbl[prio];
    ptcb->OSTCBDly       =  0;
    ptcb->OSTCBEventPtr  = (OS_EVENT *)0;
#if ((OS_Q_EN > 0) && (OS_MAX_QS > 0)) || (OS_MBOX_EN > 0)
    ptcb->OSTCBMsg       = msg;
#else
    msg                  = msg;
#endif
    ptcb->OSTCBStat     &= ~msk;
    if (ptcb->OSTCBStat == OS_STAT_RDY) {
        OSRdyGrp        |=  bity;
        OSRdyTbl[y]     |=  bitx;
    }
    return (prio);
}

/* 0x390C4 */
void  OS_EventTaskWait (OS_EVENT *pevent)
{
    OSTCBCur->OSTCBEventPtr = pevent;
    if ((OSRdyTbl[OSTCBCur->OSTCBY] &= ~OSTCBCur->OSTCBBitX) == 0x00) {
        OSRdyGrp &= ~OSTCBCur->OSTCBBitY;
    }
    pevent->OSEventTbl[OSTCBCur->OSTCBY] |= OSTCBCur->OSTCBBitX;
    pevent->OSEventGrp                   |= OSTCBCur->OSTCBBitY;
}

/* 0x38FAC */
void  OS_EventTO (OS_EVENT *pevent)
{
    if ((pevent->OSEventTbl[OSTCBCur->OSTCBY] &= ~OSTCBCur->OSTCBBitX) == 0x00) {
        pevent->OSEventGrp &= ~OSTCBCur->OSTCBBitY;
    }
    OSTCBCur->OSTCBStat     = OS_STAT_RDY;
    OSTCBCur->OSTCBEventPtr = (OS_EVENT *)0;
}

/* 0x3944C */
INT8U  OS_TCBInit (INT8U prio, OS_STK *ptos, OS_STK *pbos, INT16U id, INT32U stk_size, void *pext, INT16U opt)
{
    OS_TCB    *ptcb;

    OS_ENTER_CRITICAL();
    ptcb = OSTCBFreeList;
    if (ptcb != (OS_TCB *)0) {
        OSTCBFreeList        = ptcb->OSTCBNext;
        OS_EXIT_CRITICAL();
        ptcb->OSTCBStkPtr    = ptos;
        ptcb->OSTCBPrio      = (INT8U)prio;
        ptcb->OSTCBStat      = OS_STAT_RDY;
        ptcb->OSTCBDly       = 0;

#if OS_TASK_CREATE_EXT_EN > 0
        ptcb->OSTCBExtPtr    = pext;
        ptcb->OSTCBStkSize   = stk_size;
        ptcb->OSTCBStkBottom = pbos;
        ptcb->OSTCBOpt       = opt;
        ptcb->OSTCBId        = id;
#else
        pext                 = pext;
        stk_size             = stk_size;
        pbos                 = pbos;
        opt                  = opt;
        id                   = id;
#endif

#if OS_TASK_DEL_EN > 0
        ptcb->OSTCBDelReq    = OS_NO_ERR;
#endif

        ptcb->OSTCBY         = prio >> 3;
        ptcb->OSTCBBitY      = OSMapTbl[ptcb->OSTCBY];
        ptcb->OSTCBX         = prio & 0x07;
        ptcb->OSTCBBitX      = OSMapTbl[ptcb->OSTCBX];

#if OS_EVENT_EN > 0
        ptcb->OSTCBEventPtr  = (OS_EVENT *)0;
#endif

#if (OS_VERSION >= 251) && (OS_FLAG_EN > 0) && (OS_MAX_FLAGS > 0) && (OS_TASK_DEL_EN > 0)
        ptcb->OSTCBFlagNode  = (OS_FLAG_NODE *)0;
#endif

#if (OS_MBOX_EN > 0) || ((OS_Q_EN > 0) && (OS_MAX_QS > 0))
        ptcb->OSTCBMsg       = (void *)0;
#endif

#if OS_VERSION >= 204
        OSTCBInitHook(ptcb);
#endif

        OSTaskCreateHook(ptcb);

        OS_ENTER_CRITICAL();
        OSTCBPrioTbl[prio] = ptcb;
        ptcb->OSTCBNext    = OSTCBList;
        ptcb->OSTCBPrev    = (OS_TCB *)0;
        if (OSTCBList != (OS_TCB *)0) {
            OSTCBList->OSTCBPrev = ptcb;
        }
        OSTCBList               = ptcb;
        OSRdyGrp               |= ptcb->OSTCBBitY;
        OSRdyTbl[ptcb->OSTCBY] |= ptcb->OSTCBBitX;
        OS_EXIT_CRITICAL();
        return (OS_NO_ERR);
    }
    OS_EXIT_CRITICAL();
    return (OS_NO_MORE_TCB);
}

/* ------------------------------------------------------------------ os_flag.c */

/* 0x391A4 */
void  OS_FlagUnlink (OS_FLAG_NODE *pnode)
{
#if OS_TASK_DEL_EN > 0
    OS_TCB       *ptcb;
#endif
    OS_FLAG_GRP  *pgrp;
    OS_FLAG_NODE *pnode_prev;
    OS_FLAG_NODE *pnode_next;

    pnode_prev = (OS_FLAG_NODE *)pnode->OSFlagNodePrev;
    pnode_next = (OS_FLAG_NODE *)pnode->OSFlagNodeNext;
    if (pnode_prev == (OS_FLAG_NODE *)0) {
        pgrp                 = (OS_FLAG_GRP *)pnode->OSFlagNodeFlagGrp;
        pgrp->OSFlagWaitList = (void *)pnode_next;
        if (pnode_next != (OS_FLAG_NODE *)0) {
            pnode_next->OSFlagNodePrev = (OS_FLAG_NODE *)0;
        }
    } else {
        pnode_prev->OSFlagNodeNext = pnode_next;
        if (pnode_next != (OS_FLAG_NODE *)0) {
            pnode_next->OSFlagNodePrev = pnode_prev;
        }
    }
#if OS_TASK_DEL_EN > 0
    ptcb                = (OS_TCB *)pnode->OSFlagNodeTCB;
    ptcb->OSTCBFlagNode = (OS_FLAG_NODE *)0;
#endif
}

/* ------------------------------------------------------------------ os_time.c */

/* 0x38E1C */
void  OSTimeDly (INT16U ticks)
{
    if (ticks > 0) {
        OS_ENTER_CRITICAL();
        if ((OSRdyTbl[OSTCBCur->OSTCBY] &= ~OSTCBCur->OSTCBBitX) == 0) {
            OSRdyGrp &= ~OSTCBCur->OSTCBBitY;
        }
        OSTCBCur->OSTCBDly = ticks;
        OS_EXIT_CRITICAL();
        OS_Sched();
    }
}

/* 0x38E7C */
INT8U  OSTimeDlyHMSM (INT8U hours, INT8U minutes, INT8U seconds, INT16U milli)
{
    INT32U ticks;
    INT16U loops;

    if (hours > 0 || minutes > 0 || seconds > 0 || milli > 0) {
        if (minutes > 59) {
            return (OS_TIME_INVALID_MINUTES);
        }
        if (seconds > 59) {
            return (OS_TIME_INVALID_SECONDS);
        }
        if (milli > 999) {
            return (OS_TIME_INVALID_MILLI);
        }
        ticks = ((INT32U)hours * 3600L + (INT32U)minutes * 60L + (INT32U)seconds) * OS_TICKS_PER_SEC
              + OS_TICKS_PER_SEC * ((INT32U)milli + 500L / OS_TICKS_PER_SEC) / 1000L;
        loops = (INT16U)(ticks / 65536L);
        ticks = ticks % 65536L;
        OSTimeDly((INT16U)ticks);
        while (loops > 0) {
            OSTimeDly(32768);
            OSTimeDly(32768);
            loops--;
        }
        return (OS_NO_ERR);
    }
    return (OS_TIME_ZERO_DLY);
}

/* 0x38F1C */
void  OSTimeTick (void)
{
    OS_TCB    *ptcb;

    OSTimeTickHook();
#if OS_TIME_GET_SET_EN > 0
    OS_ENTER_CRITICAL();
    OSTime++;
    OS_EXIT_CRITICAL();
#endif
    if (OSRunning == TRUE) {
        ptcb = OSTCBList;
        while (ptcb->OSTCBPrio != OS_IDLE_PRIO) {
            OS_ENTER_CRITICAL();
            if (ptcb->OSTCBDly != 0) {
                if (--ptcb->OSTCBDly == 0) {
                    if ((ptcb->OSTCBStat & OS_STAT_SUSPEND) == OS_STAT_RDY) {
                        OSRdyGrp               |= ptcb->OSTCBBitY;
                        OSRdyTbl[ptcb->OSTCBY] |= ptcb->OSTCBBitX;
                    } else {
                        ptcb->OSTCBDly = 1;
                    }
                }
            }
            ptcb = ptcb->OSTCBNext;
            OS_EXIT_CRITICAL();
        }
    }
}
/* ------------------------------------------------------------------ os_core.c: OSStart */

extern void OS_CPU_StartWithSysTick(void);

/* 0x37CCC */
void  OSStart (void)
{
    INT8U y;
    INT8U x;

    if (OSRunning == FALSE) {
        y             = OSUnMapTbl[OSRdyGrp];
        x             = OSUnMapTbl[OSRdyTbl[y]];
        OSPrioHighRdy = (INT8U)((y << 3) + x);
        OSPrioCur     = OSPrioHighRdy;
        OSTCBHighRdy  = OSTCBPrioTbl[OSPrioHighRdy];
        OSTCBCur      = OSTCBHighRdy;
        OS_CPU_StartWithSysTick();
    }
}

/* ------------------------------------------------------------------ os_sem.c */

/* 0x37B44 */
OS_EVENT  *OSSemCreate (INT16U cnt)
{
    OS_EVENT  *pevent;

    if (OSIntNesting > 0) {
        return ((OS_EVENT *)0);
    }
    OS_ENTER_CRITICAL();
    pevent = OSEventFreeList;
    if (OSEventFreeList != (OS_EVENT *)0) {
        OSEventFreeList = (OS_EVENT *)OSEventFreeList->OSEventPtr;
    }
    OS_EXIT_CRITICAL();
    if (pevent != (OS_EVENT *)0) {
        pevent->OSEventType = OS_EVENT_TYPE_SEM;
        pevent->OSEventCnt  = cnt;
        pevent->OSEventPtr  = (void *)0;
        OS_EventWaitListInit(pevent);
    }
    return (pevent);
}

/* 0x37B8C */
void  OSSemPend (OS_EVENT *pevent, INT16U timeout, INT8U *err)
{
    if (OSIntNesting > 0) {
        *err = OS_ERR_PEND_ISR;
        return;
    }
    if (pevent == (OS_EVENT *)0) {
        *err = OS_ERR_PEVENT_NULL;
        return;
    }
    if (pevent->OSEventType != OS_EVENT_TYPE_SEM) {
        *err = OS_ERR_EVENT_TYPE;
        return;
    }
    OS_ENTER_CRITICAL();
    if (pevent->OSEventCnt > 0) {
        pevent->OSEventCnt--;
        OS_EXIT_CRITICAL();
        *err = OS_NO_ERR;
        return;
    }
    OSTCBCur->OSTCBStat |= OS_STAT_SEM;
    OSTCBCur->OSTCBDly   = timeout;
    OS_EventTaskWait(pevent);
    OS_EXIT_CRITICAL();
    OS_Sched();
    OS_ENTER_CRITICAL();
    if (OSTCBCur->OSTCBStat & OS_STAT_SEM) {
        OS_EventTO(pevent);
        OS_EXIT_CRITICAL();
        *err = OS_TIMEOUT;
        return;
    }
    OSTCBCur->OSTCBEventPtr = (OS_EVENT *)0;
    OS_EXIT_CRITICAL();
    *err = OS_NO_ERR;
}

/* 0x37C38 */
INT8U  OSSemPost (OS_EVENT *pevent)
{
    if (pevent == (OS_EVENT *)0) {
        return (OS_ERR_PEVENT_NULL);
    }
    if (pevent->OSEventType != OS_EVENT_TYPE_SEM) {
        return (OS_ERR_EVENT_TYPE);
    }
    OS_ENTER_CRITICAL();
    if (pevent->OSEventGrp != 0x00) {
        OS_EventTaskRdy(pevent, (void *)0, OS_STAT_SEM);
        OS_EXIT_CRITICAL();
        OS_Sched();
        return (OS_NO_ERR);
    }
    if (pevent->OSEventCnt < 65535) {
        pevent->OSEventCnt++;
        OS_EXIT_CRITICAL();
        return (OS_NO_ERR);
    }
    OS_EXIT_CRITICAL();
    return (OS_SEM_OVF);
}

#define OS_ERR_TASK_WAITING 8

/* 0x37C8A */
void  OSSemSet (OS_EVENT *pevent, INT16U cnt, INT8U *err)
{
    if (pevent == (OS_EVENT *)0) {
        *err = OS_ERR_PEVENT_NULL;
        return;
    }
    if (pevent->OSEventType != OS_EVENT_TYPE_SEM) {
        *err = OS_ERR_EVENT_TYPE;
        return;
    }
    OS_ENTER_CRITICAL();
    *err = OS_NO_ERR;
    if (pevent->OSEventCnt != 0) {
        pevent->OSEventCnt = cnt;
    } else {
        if (pevent->OSEventGrp == 0) {
            pevent->OSEventCnt = cnt;
        } else {
            *err              = OS_ERR_TASK_WAITING;
        }
    }
    OS_EXIT_CRITICAL();
}
/* ------------------------------------------------------------------ os_mutex.c */

#define OS_MUTEX_KEEP_LOWER_8   0x00FF
#define OS_MUTEX_KEEP_UPPER_8   0xFF00
#define OS_MUTEX_AVAILABLE      0x00FF
#define OS_ERR_CREATE_ISR       141
#define OS_ERR_POST_ISR         5

/* 0x377B8 */
OS_EVENT  *OSMutexCreate (INT8U prio, INT8U *err)
{
    OS_EVENT  *pevent;

    if (OSIntNesting > 0) {
        *err = OS_ERR_CREATE_ISR;
        return ((OS_EVENT *)0);
    }
    if (prio >= OS_LOWEST_PRIO) {
        *err = OS_PRIO_INVALID;
        return ((OS_EVENT *)0);
    }
    OS_ENTER_CRITICAL();
    if (OSTCBPrioTbl[prio] != (OS_TCB *)0) {
        OS_EXIT_CRITICAL();
        *err = OS_PRIO_EXIST;
        return ((OS_EVENT *)0);
    }
    OSTCBPrioTbl[prio] = (OS_TCB *)1;
    pevent             = OSEventFreeList;
    if (pevent == (OS_EVENT *)0) {
        OSTCBPrioTbl[prio] = (OS_TCB *)0;
        OS_EXIT_CRITICAL();
        *err               = OS_ERR_PEVENT_NULL;
        return (pevent);
    }
    OSEventFreeList     = (OS_EVENT *)OSEventFreeList->OSEventPtr;
    OS_EXIT_CRITICAL();
    pevent->OSEventType = OS_EVENT_TYPE_MUTEX;
    pevent->OSEventCnt  = (prio << 8) | OS_MUTEX_AVAILABLE;
    pevent->OSEventPtr  = (void *)0;
    OS_EventWaitListInit(pevent);
    *err                = OS_NO_ERR;
    return (pevent);
}

/* 0x3784C */
void  OSMutexPend (OS_EVENT *pevent, INT16U timeout, INT8U *err)
{
    INT8U      pip;
    INT8U      mprio;
    BOOLEAN    rdy;
    OS_TCB    *ptcb;
    OS_EVENT  *pwait;

    if (OSIntNesting > 0) {
        *err = OS_ERR_PEND_ISR;
        return;
    }
    if (pevent == (OS_EVENT *)0) {
        *err = OS_ERR_PEVENT_NULL;
        return;
    }
    if (pevent->OSEventType != OS_EVENT_TYPE_MUTEX) {
        *err = OS_ERR_EVENT_TYPE;
        return;
    }
    OS_ENTER_CRITICAL();
    if ((INT8U)(pevent->OSEventCnt & OS_MUTEX_KEEP_LOWER_8) == OS_MUTEX_AVAILABLE) {
        pevent->OSEventCnt &= OS_MUTEX_KEEP_UPPER_8;
        pevent->OSEventCnt |= OSTCBCur->OSTCBPrio;
        pevent->OSEventPtr  = (void *)OSTCBCur;
        OS_EXIT_CRITICAL();
        *err  = OS_NO_ERR;
        return;
    }
    pip   = (INT8U)(pevent->OSEventCnt >> 8);
    mprio = (INT8U)(pevent->OSEventCnt & OS_MUTEX_KEEP_LOWER_8);
    ptcb  = (OS_TCB *)(pevent->OSEventPtr);
    if (ptcb->OSTCBPrio != pip && mprio > OSTCBCur->OSTCBPrio) {
        if ((OSRdyTbl[ptcb->OSTCBY] & ptcb->OSTCBBitX) != 0x00) {
            if ((OSRdyTbl[ptcb->OSTCBY] &= ~ptcb->OSTCBBitX) == 0x00) {
                OSRdyGrp &= ~ptcb->OSTCBBitY;
            }
            rdy = TRUE;
        } else {
            rdy = FALSE;
        }
        /* CE_MODIFIED: an owner that itself waits (for another mutex or a semaphore) is moved in that wait list
         * too. The original left its old bit there: the post then made the old number ready, a bit that the task's
         * next waits did not clear, so they "timed out" at once; after a real time-out the old bit stayed in the
         * list and took a later post. Fixed in uC/OS-II after V2.52 too (its bug V2.52-005). Here the bit is moved
         * whenever it is in the list, also for an owner that has timed out but has not run yet. */
        pwait = ptcb->OSTCBEventPtr;
        if (pwait != (OS_EVENT *)0 && (pwait->OSEventTbl[ptcb->OSTCBY] & ptcb->OSTCBBitX) != 0x00) {
            if ((pwait->OSEventTbl[ptcb->OSTCBY] &= ~ptcb->OSTCBBitX) == 0x00) {
                pwait->OSEventGrp &= ~ptcb->OSTCBBitY;
            }
        } else {
            pwait = (OS_EVENT *)0;
        }
        ptcb->OSTCBPrio         = pip;
        ptcb->OSTCBY            = ptcb->OSTCBPrio >> 3;
        ptcb->OSTCBBitY         = OSMapTbl[ptcb->OSTCBY];
        ptcb->OSTCBX            = ptcb->OSTCBPrio & 0x07;
        ptcb->OSTCBBitX         = OSMapTbl[ptcb->OSTCBX];
        if (rdy == TRUE) {
            OSRdyGrp               |= ptcb->OSTCBBitY;
            OSRdyTbl[ptcb->OSTCBY] |= ptcb->OSTCBBitX;
        }
        if (pwait != (OS_EVENT *)0) {   /* CE_MODIFIED: see above */
            pwait->OSEventGrp               |= ptcb->OSTCBBitY;
            pwait->OSEventTbl[ptcb->OSTCBY] |= ptcb->OSTCBBitX;
        }
        OSTCBPrioTbl[pip]       = (OS_TCB *)ptcb;
    }
    OSTCBCur->OSTCBStat |= OS_STAT_MUTEX;
    OSTCBCur->OSTCBDly   = timeout;
    OS_EventTaskWait(pevent);
    OS_EXIT_CRITICAL();
    OS_Sched();
    OS_ENTER_CRITICAL();
    if (OSTCBCur->OSTCBStat & OS_STAT_MUTEX) {
        OS_EventTO(pevent);
        OS_EXIT_CRITICAL();
        *err = OS_TIMEOUT;
        return;
    }
    OSTCBCur->OSTCBEventPtr = (OS_EVENT *)0;
    OS_EXIT_CRITICAL();
    *err = OS_NO_ERR;
}

/* 0x379CC */
INT8U  OSMutexPost (OS_EVENT *pevent)
{
    INT8U      pip;
    INT8U      prio;

    if (OSIntNesting > 0) {
        return (OS_ERR_POST_ISR);
    }
    if (pevent == (OS_EVENT *)0) {
        return (OS_ERR_PEVENT_NULL);
    }
    if (pevent->OSEventType != OS_EVENT_TYPE_MUTEX) {
        return (OS_ERR_EVENT_TYPE);
    }
    OS_ENTER_CRITICAL();
    pip  = (INT8U)(pevent->OSEventCnt >> 8);
    prio = (INT8U)(pevent->OSEventCnt & OS_MUTEX_KEEP_LOWER_8);
    /* CE_MODIFIED: the owner is asked for by its TCB. The original compared priorities (neither this mutex's
     * pip nor the stored one: refused); a task holding two mutexes that was raised through one of them could not
     * give the other back, which stayed taken for good and stopped Task09 or the menus. The same test is in
     * uC/OS-II after V2.52 (its bug V2.52-004). */
    if ((OS_TCB *)pevent->OSEventPtr != OSTCBCur) {
        OS_EXIT_CRITICAL();
        return (OS_ERR_NOT_MUTEX_OWNER);
    }
    if (OSTCBCur->OSTCBPrio == pip) {
        if ((OSRdyTbl[OSTCBCur->OSTCBY] &= ~OSTCBCur->OSTCBBitX) == 0) {
            OSRdyGrp &= ~OSTCBCur->OSTCBBitY;
        }
        OSTCBCur->OSTCBPrio         = prio;
        OSTCBCur->OSTCBY            = prio >> 3;
        OSTCBCur->OSTCBBitY         = OSMapTbl[OSTCBCur->OSTCBY];
        OSTCBCur->OSTCBX            = prio & 0x07;
        OSTCBCur->OSTCBBitX         = OSMapTbl[OSTCBCur->OSTCBX];
        OSRdyGrp                   |= OSTCBCur->OSTCBBitY;
        OSRdyTbl[OSTCBCur->OSTCBY] |= OSTCBCur->OSTCBBitX;
        OSTCBPrioTbl[prio]          = (OS_TCB *)OSTCBCur;
    }
    OSTCBPrioTbl[pip] = (OS_TCB *)1;
    if (pevent->OSEventGrp != 0x00) {
        prio                = OS_EventTaskRdy(pevent, (void *)0, OS_STAT_MUTEX);
        pevent->OSEventCnt &= OS_MUTEX_KEEP_UPPER_8;
        pevent->OSEventCnt |= prio;
        pevent->OSEventPtr  = OSTCBPrioTbl[prio];
        OS_EXIT_CRITICAL();
        OS_Sched();
        return (OS_NO_ERR);
    }
    pevent->OSEventCnt |= OS_MUTEX_AVAILABLE;
    pevent->OSEventPtr  = (void *)0;
    OS_EXIT_CRITICAL();
    return (OS_NO_ERR);
}
/* ------------------------------------------------------------------ os_task.c */

#include <string.h>
#define OS_PRIO_SELF 0xFF
extern OS_STK *OSTaskStkInit(void (*task)(void *pd), void *pdata, OS_STK *ptos, INT16U opt);

/* 0x38FA8 */
void  OS_Dummy (void)
{
}

/* 0x37D98 */
INT8U  OSTaskCreate (void (*task)(void *pd), void *pdata, OS_STK *ptos, INT8U prio)
{
    OS_STK    *psp;
    INT8U      err;

    if (prio > OS_LOWEST_PRIO) {
        return (OS_PRIO_INVALID);
    }
    OS_ENTER_CRITICAL();
    if (OSTCBPrioTbl[prio] == (OS_TCB *)0) {
        OSTCBPrioTbl[prio] = (OS_TCB *)1;
        OS_EXIT_CRITICAL();
        psp = (OS_STK *)OSTaskStkInit(task, pdata, ptos, 0);
        err = OS_TCBInit(prio, psp, (OS_STK *)0, 0, 0, (void *)0, 0);
        if (err == OS_NO_ERR) {
            OS_ENTER_CRITICAL();
            OSTaskCtr++;
            OS_EXIT_CRITICAL();
            if (OSRunning == TRUE) {
                OS_Sched();
            }
        } else {
            OS_ENTER_CRITICAL();
            OSTCBPrioTbl[prio] = (OS_TCB *)0;
            OS_EXIT_CRITICAL();
        }
        return (err);
    }
    OS_EXIT_CRITICAL();
    return (OS_PRIO_EXIST);
}

/* 0x37E38 */
INT8U  OSTaskCreateExt (void   (*task)(void *pd),
                        void    *pdata,
                        OS_STK  *ptos,
                        INT8U    prio,
                        INT16U   id,
                        OS_STK  *pbos,
                        INT32U   stk_size,
                        void    *pext,
                        INT16U   opt)
{
    OS_STK    *psp;
    INT8U      err;

    if (prio > OS_LOWEST_PRIO) {
        return (OS_PRIO_INVALID);
    }
    OS_ENTER_CRITICAL();
    if (OSTCBPrioTbl[prio] == (OS_TCB *)0) {
        OSTCBPrioTbl[prio] = (OS_TCB *)1;
        OS_EXIT_CRITICAL();

        if (((opt & OS_TASK_OPT_STK_CHK) != 0x0000) ||
            ((opt & OS_TASK_OPT_STK_CLR) != 0x0000)) {
            (void)memset(pbos, 0, stk_size * sizeof(OS_STK));
        }

        psp = (OS_STK *)OSTaskStkInit(task, pdata, ptos, opt);
        err = OS_TCBInit(prio, psp, pbos, id, stk_size, pext, opt);
        if (err == OS_NO_ERR) {
            OS_ENTER_CRITICAL();
            OSTaskCtr++;
            OS_EXIT_CRITICAL();
            if (OSRunning == TRUE) {
                OS_Sched();
            }
        } else {
            OS_ENTER_CRITICAL();
            OSTCBPrioTbl[prio] = (OS_TCB *)0;
            OS_EXIT_CRITICAL();
        }
        return (err);
    }
    OS_EXIT_CRITICAL();
    return (OS_PRIO_EXIST);
}

/* 0x37EF4 */
INT8U  OSTaskDel (INT8U prio)
{
    OS_EVENT     *pevent;
    OS_FLAG_NODE *pnode;
    OS_TCB       *ptcb;

    if (OSIntNesting > 0) {
        return (OS_TASK_DEL_ISR);
    }
    if (prio == OS_IDLE_PRIO) {
        return (OS_TASK_DEL_IDLE);
    }
    if (prio >= OS_LOWEST_PRIO && prio != OS_PRIO_SELF) {
        return (OS_PRIO_INVALID);
    }
    OS_ENTER_CRITICAL();
    if (prio == OS_PRIO_SELF) {
        prio = OSTCBCur->OSTCBPrio;
    }
    ptcb = OSTCBPrioTbl[prio];
    if (ptcb != (OS_TCB *)0) {
        if ((OSRdyTbl[ptcb->OSTCBY] &= ~ptcb->OSTCBBitX) == 0x00) {
            OSRdyGrp &= ~ptcb->OSTCBBitY;
        }
        pevent = ptcb->OSTCBEventPtr;
        if (pevent != (OS_EVENT *)0) {
            if ((pevent->OSEventTbl[ptcb->OSTCBY] &= ~ptcb->OSTCBBitX) == 0) {
                pevent->OSEventGrp &= ~ptcb->OSTCBBitY;
            }
        }
        pnode = ptcb->OSTCBFlagNode;
        if (pnode != (OS_FLAG_NODE *)0) {
            OS_FlagUnlink(pnode);
        }
        ptcb->OSTCBDly  = 0;
        ptcb->OSTCBStat = OS_STAT_RDY;
        if (OSLockNesting < 255) {
            OSLockNesting++;
        }
        OS_EXIT_CRITICAL();
        OS_Dummy();
        OS_ENTER_CRITICAL();
        if (OSLockNesting > 0) {
            OSLockNesting--;
        }
        OSTaskDelHook(ptcb);
        OSTaskCtr--;
        OSTCBPrioTbl[prio] = (OS_TCB *)0;
        if (ptcb->OSTCBPrev == (OS_TCB *)0) {
            ptcb->OSTCBNext->OSTCBPrev = (OS_TCB *)0;
            OSTCBList                  = ptcb->OSTCBNext;
        } else {
            ptcb->OSTCBPrev->OSTCBNext = ptcb->OSTCBNext;
            ptcb->OSTCBNext->OSTCBPrev = ptcb->OSTCBPrev;
        }
        ptcb->OSTCBNext = OSTCBFreeList;
        OSTCBFreeList   = ptcb;
        OS_EXIT_CRITICAL();
        OS_Sched();
        return (OS_NO_ERR);
    }
    OS_EXIT_CRITICAL();
    return (OS_TASK_DEL_ERR);
}