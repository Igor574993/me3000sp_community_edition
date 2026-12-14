;********************************************************************************************************
; uC/OS-II Cortex-M3 port, assembly part (Sofar variant)             0x1825C .. 0x1838E in ARM.bin
;
; Differences from Micrium's os_cpu_a.asm:
;  - tasks run unprivileged (CONTROL = 1); privileged work goes through SVC_Handler, op in r0:
;      0 = context switch (PendSV_Handler body), 1 = start first task (rest of OSStartHighRdy),
;      2 = enter critical, 3 = exit critical, 4 = back to privileged mode
;  - critical sections use BASEPRI (= 8) with a nesting counter (OSCriticalNesting) that is saved
;    in every task's stack frame (pushed below r4-r11)
;  - OS_TaskEntry is the return address of every task: task(pdata), then OSTaskDel(prio)
; The first function is a "jump to image" helper (load SP and PC from a vector table).
;********************************************************************************************************

        IMPORT  OSRunning
        IMPORT  OSTCBCur
        IMPORT  OSTCBHighRdy
        IMPORT  OSPrioCur
        IMPORT  OSPrioHighRdy
        IMPORT  OSTaskSwHook
        IMPORT  OSTaskDel
        IMPORT  OSCriticalNesting

        EXPORT  JumpToImage
        EXPORT  SVC_Handler
        EXPORT  OSStartHighRdy
        EXPORT  PendSV_Handler
        EXPORT  OS_SvcEnterCritical
        EXPORT  OS_SvcExitCritical
        EXPORT  OS_SvcSetPrivileged
        EXPORT  OS_SetUnprivileged
        EXPORT  OS_TaskEntry

        PRESERVE8
        AREA    |.text|, CODE, READONLY, ALIGN=2
        THUMB

; void JumpToImage(const u32 *vectors): SP = vectors[0], PC = vectors[1]
JumpToImage
        LDR.W   sp, [r0, #0]
        LDR.W   pc, [r0, #4]

SVC_Handler
        CMP     r0, #5
        IT      CS
        BXCS    lr
        LSL.W   r0, r0, #2
        ADD     r0, pc
        LDR.W   pc, [r0, #2]
        DCD     PendSV_Handler
        DCD     OSStartHighRdy + 0xA      ; OSStartHighRdy_Svc (Thumb bit from the symbol)
        DCD     OS_SvcEnterCritical
        DCD     OS_SvcExitCritical
        DCD     OS_SvcSetPrivileged

OSStartHighRdy
        MOV.W   r0, #1
        MSR     CONTROL, r0
        SVC     #0
OSStartHighRdy_Svc
        LDR     r4, =OSRunning
        MOV.W   r5, #1
        STRB    r5, [r4]
        MOV     r7, lr
        BL      OSTaskSwHook
        MOV     lr, r7
        LDR     r6, =OSTCBHighRdy
        LDR     r6, [r6]
        LDR     r4, =OSTCBCur
        STR     r6, [r4]
        LDR.W   sp, [r6, #0]
        POP     {r0}
        LDR     r1, =OSCriticalNesting
        STR     r0, [r1]
        POP.W   {r4-r11}
        BX      lr
        NOP                             ; pad (bf00) before the pool
        LTORG

PendSV_Handler
        MOV.W   r2, #8
        MSR     BASEPRI, r2
        PUSH    {lr}
        BL      OSTaskSwHook
        POP.W   {lr}
        PUSH    {r4-r11}
        LDR     r1, =OSCriticalNesting
        LDR     r0, [r1]
        PUSH    {r0}
        LDR     r2, =OSTCBCur
        LDR     r2, [r2]
        STR.W   sp, [r2, #0]
        LDR     r4, =OSPrioCur
        LDR     r5, =OSPrioHighRdy
        LDRB    r6, [r5]
        STRB    r6, [r4]
        LDR     r6, =OSTCBHighRdy
        LDR     r6, [r6]
        LDR     r4, =OSTCBCur
        STR     r6, [r4]
        LDR.W   sp, [r6, #0]
        POP     {r0}
        STR     r0, [r1]
        CMP     r0, #0
        ITE     EQ
        MOVEQ   r2, #0
        MOVNE   r2, #8
        MSR     BASEPRI, r2
        POP.W   {r4-r11}
        BX      lr
        NOP
        LTORG

OS_SvcEnterCritical
        LDR     r1, =OSCriticalNesting
        LDR     r0, [r1]
        ADD.W   r0, r0, #1
        MOV.W   r2, #8
        MSR     BASEPRI, r2
        CMP     r0, #0
        IT      EQ
        BXEQ    lr
        STR     r0, [r1]
        BX      lr
        NOP
        LTORG

OS_SvcExitCritical
        LDR     r1, =OSCriticalNesting
        LDR     r0, [r1]
        CMP     r0, #0
        ITT     NE
        SUBNE   r0, #1
        STRNE   r0, [r1]
        CMP     r0, #0
        IT      NE
        BXNE    lr
        MOV.W   r2, #0
        MSR     BASEPRI, r2
        BX      lr
        LTORG

OS_SvcSetPrivileged
        MOV.W   r0, #0
        MSR     CONTROL, r0
        BX      lr

OS_SetUnprivileged
        MOV.W   r0, #1
        MSR     CONTROL, r0
        BX      lr

OS_TaskEntry
        BLX     r1
        MVN     r0, #0xFF
        BL      OSTaskDel

        END
