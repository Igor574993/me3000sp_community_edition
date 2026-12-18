/* SPDX-License-Identifier: 0BSD */
/* newlib hooks for the arm-none-eabi-gcc build. The firmware uses malloc / free (EEPROM
 * compare, FatFs is configured without them), sprintf / snprintf and mktime; no file I/O.
 * The heap lives in free RAM that the original did not use (see gcc\me3k.ld); the other
 * system calls come from libnosys. */
#include <errno.h>
#include <stddef.h>
#include <stdint.h>
#include "me3k/system.h"
#include "me3k/os.h"

static char *heap_top;

void *_sbrk(ptrdiff_t incr)
{
	char *prev;

	if (heap_top == 0)
		heap_top = __heap_start;
	if (incr < 0 || heap_top + incr > __heap_end) {
		errno = ENOMEM;
		return (void *)-1;
	}
	prev = heap_top;
	heap_top += incr;
	return prev;
}

/* Bytes of the heap area that malloc has never asked for. The area is handed out from the
 * bottom and never given back (freed blocks stay with malloc and are used again), so this is
 * the least that was free since the start: it only goes down, and 0 means a malloc has failed
 * or was about to. One read of a pointer: safe from any task. */
uint32_t Heap_NeverUsed(void)
{
	char *top = heap_top;

	return (uint32_t)(__heap_end - (top ? top : __heap_start));
}

/* malloc / free take these around every change of their lists. newlib's own versions do
 * nothing in this single-threaded library, but malloc runs in several tasks (every EEPROM
 * write compares through a malloc'd buffer, Eeprom_VerifyWrite) and, through Sofar's
 * daily restart time-out (DailyRestart_SaveFlags), in the TIMER3 interrupt: a task switch
 * or an interrupt in the middle of one could break the free list. A critical section
 * (BASEPRI, nested; see gcc/port/os_cpu_a.S) for the few hundred cycles of a malloc / free.
 * Usable from TIMER3 because the SVC keeps priority 0 and every interrupt is at 9 or lower.
 * Defined here, they replace newlib's at link time. */
struct _reent;

void __malloc_lock(struct _reent *r)
{
	(void)r;
	OS_ENTER_CRITICAL();
}

void __malloc_unlock(struct _reent *r)
{
	(void)r;
	OS_EXIT_CRITICAL();
}
