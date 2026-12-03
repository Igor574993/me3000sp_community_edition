/* Sofar application code: free-running seconds/minutes/hours counter (no 24 h wrap).
 * The firmware reaches all fields through one base address (0x2007C0C2) plus byte offsets,
 * which armcc -O0 only produces for members of one object - so this is a struct. */
#include <stdint.h>
#include "me3k/clock.h"

typedef struct
{
	uint8_t unk0;       /* +0 - not yet identified */
	uint8_t unk1;       /* +1 - not yet identified */
	uint8_t hours;      /* +2 */
	uint8_t minutes;    /* +3 */
	uint8_t seconds;    /* +4 */
} RunClock_t;

extern RunClock_t g_runClock;   /* 0x2007C0C2 */

/* 0x0003AD9C - called once per second. */
void RunClock_TickSecond(void)
{
	g_runClock.seconds++;
	if (g_runClock.seconds == 60)
	{
		g_runClock.seconds = 0;
		g_runClock.minutes++;
		if (g_runClock.minutes == 60)
		{
			g_runClock.minutes = 0;
			g_runClock.hours++;
		}
	}
}
