/* uC/OS-II Cortex-M3 port, assembly part - GNU as version of src\ucos2\os_cpu_a.s (Sofar
 * variant, see the comments there) for the arm-none-eabi-gcc build. Same logic and register
 * use; the SVC dispatch reads a word table instead of armasm's pc-relative trick. Also holds
 * the two "jump to image" helpers of the original and OS_Svc, which the C sources declare as
 * `void __svc(0) OS_Svc(int op);` (armcc inlines `svc 0`; here it is a 2-instruction function:
 * the operation is already in r0 when the svc executes). */
	.syntax unified
	.cpu cortex-m3
	.thumb

	.extern OSRunning
	.extern OSTCBCur
	.extern OSTCBHighRdy
	.extern OSPrioCur
	.extern OSPrioHighRdy
	.extern OSTaskSwHook
	.extern OSTaskDel
	.extern OSCriticalNesting

	.macro FUNC name
	.global \name
	.type \name, %function
	.thumb_func
\name:
	.endm

	.text

/* void JumpToImage(const uint32_t *vectors): SP = vectors[0], PC = vectors[1] */
	.p2align 1
FUNC JumpToImage
	ldr.w	sp, [r0, #0]
	ldr.w	pc, [r0, #4]

/* same helper, from the Keil startup file of the original */
	.p2align 1
FUNC JumpToImage2
	ldr.w	sp, [r0, #0]
	ldr.w	pc, [r0, #4]

/* void OS_Svc(int op) */
	.p2align 1
FUNC OS_Svc
	svc	#0
	bx	lr

/* SVC 0, op in r0: 0 = context switch, 1 = start the first task, 2 / 3 = enter / exit critical,
 * 4 = back to privileged mode; other values return at once. */
	.p2align 2
FUNC SVC_Handler
	cmp	r0, #5
	it	cs
	bxcs	lr
	ldr	r1, =svc_table
	ldr	pc, [r1, r0, lsl #2]
	.p2align 2
svc_table:
	.word	PendSV_Handler
	.word	OSStartHighRdy_Svc
	.word	OS_SvcEnterCritical
	.word	OS_SvcExitCritical
	.word	OS_SvcSetPrivileged
	.ltorg

	.p2align 1
FUNC OSStartHighRdy
	mov.w	r0, #1
	msr	CONTROL, r0
	svc	#0
FUNC OSStartHighRdy_Svc
	ldr	r4, =OSRunning
	mov.w	r5, #1
	strb	r5, [r4]
	mov	r7, lr
	bl	OSTaskSwHook
	mov	lr, r7
	ldr	r6, =OSTCBHighRdy
	ldr	r6, [r6]
	ldr	r4, =OSTCBCur
	str	r6, [r4]
	ldr.w	sp, [r6, #0]
	pop	{r0}
	ldr	r1, =OSCriticalNesting
	str	r0, [r1]
	pop.w	{r4-r11}
	bx	lr
	.ltorg

	.p2align 1
FUNC PendSV_Handler
	mov.w	r2, #8
	msr	BASEPRI, r2
	push	{lr}
	bl	OSTaskSwHook
	pop.w	{lr}
	push	{r4-r11}
	ldr	r1, =OSCriticalNesting
	ldr	r0, [r1]
	push	{r0}
	ldr	r2, =OSTCBCur
	ldr	r2, [r2]
	str.w	sp, [r2, #0]
	ldr	r4, =OSPrioCur
	ldr	r5, =OSPrioHighRdy
	ldrb	r6, [r5]
	strb	r6, [r4]
	ldr	r6, =OSTCBHighRdy
	ldr	r6, [r6]
	ldr	r4, =OSTCBCur
	str	r6, [r4]
	ldr.w	sp, [r6, #0]
	pop	{r0}
	str	r0, [r1]
	cmp	r0, #0
	ite	eq
	moveq	r2, #0
	movne	r2, #8
	msr	BASEPRI, r2
	pop.w	{r4-r11}
	bx	lr
	.ltorg

	.p2align 1
FUNC OS_SvcEnterCritical
	ldr	r1, =OSCriticalNesting
	ldr	r0, [r1]
	add.w	r0, r0, #1
	mov.w	r2, #8
	msr	BASEPRI, r2
	cmp	r0, #0
	it	eq
	bxeq	lr
	str	r0, [r1]
	bx	lr
	.ltorg

	.p2align 1
FUNC OS_SvcExitCritical
	ldr	r1, =OSCriticalNesting
	ldr	r0, [r1]
	cmp	r0, #0
	itt	ne
	subne	r0, #1
	strne	r0, [r1]
	cmp	r0, #0
	it	ne
	bxne	lr
	mov.w	r2, #0
	msr	BASEPRI, r2
	bx	lr
	.ltorg

	.p2align 1
FUNC OS_SvcSetPrivileged
	mov.w	r0, #0
	msr	CONTROL, r0
	bx	lr

	.p2align 1
FUNC OS_SetUnprivileged
	mov.w	r0, #1
	msr	CONTROL, r0
	bx	lr

/* return address of every task: task(pdata) via r1, then OSTaskDel(OS_PRIO_SELF) */
	.p2align 1
FUNC OS_TaskEntry
	blx	r1
	mvn	r0, #0xFF
	bl	OSTaskDel
	b	.
