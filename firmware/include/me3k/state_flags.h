/* include/me3k/state_flags.h - g_stateFlags (RAM 0x100014B0): flags, job requests and small counters.
 * The meaning of every member, who sets and who reads it: docs/state_flags.md.
 *
 * Flag bytes are a union: .byte is the whole byte, the bit names (bit 0 first, GCC's layout) are
 * members of it directly (g_stateFlags.b5.serviceHold). A bit without a known meaning is fN
 * (bit N of its byte). tools/stateflags.py checks this declaration against docs/state_flags.md. */
#ifndef ME3K_STATE_FLAGS_H
#define ME3K_STATE_FLAGS_H

#include <stdint.h>

typedef struct {
	union {                         /* +0x00 */
		uint8_t byte;
		struct {
			uint8_t div0 : 1;       /* divider of the 0.25 s tick: toggles every tick */
			uint8_t div1 : 1;       /* ... every 0.5 s */
			uint8_t div2 : 1;       /* ... every second */
			uint8_t f3 : 1;
			uint8_t f4 : 1;
			uint8_t badBcd : 1;     /* a byte read from the EEPROM was not valid BCD */
			uint8_t clrAll : 1;     /* job: clear all counters, events and records (Modbus 0x30) */
			uint8_t clrToday : 1;   /* job: clear today's energy (Modbus 0x31) */
		};
	} b0;
	union {                         /* +0x01: the soft clock */
		uint8_t byte;
		struct {
			uint8_t tick : 1;       /* the TIMER3 interrupt has run (every 0.25 s) */
			uint8_t half : 1;       /* rollovers of the soft clock: half second, ... */
			uint8_t sec : 1;
			uint8_t min : 1;
			uint8_t hour : 1;
			uint8_t day : 1;        /* day .. year: handled by Task09_Calendar */
			uint8_t month : 1;
			uint8_t year : 1;
		};
	} b1;
	union {                         /* +0x02: the home screen */
		uint8_t byte;
		struct {
			uint8_t shown : 1;      /* the home screen is open */
			uint8_t f1 : 1;
			uint8_t f2 : 1;
			uint8_t blink : 1;      /* blink phase of the home screen */
			uint8_t week : 1;       /* week rollover of the soft clock */
			uint8_t f5 : 1;
			uint8_t f6 : 1;
			uint8_t f7 : 1;
		};
	} b2;
	uint8_t b3;                     /* +0x03 */
	union {                         /* +0x04: jobs, event page, country unlock, external watchdog */
		uint8_t byte;
		struct {
			uint8_t clrProd : 1;    /* job: clear the production data (Modbus 0x33) */
			uint8_t clrEvents : 1;  /* job: clear the event records */
			uint8_t eventPage : 1;  /* an event list page is open */
			uint8_t f3 : 1;         /* an event whose code is in the Event_IsWatched list was raised */
			uint8_t countryUnlock : 1; /* "Function To Set Country" is unlocked (24 h) */
			uint8_t pulse : 1;      /* pulse, level, last: the external watchdog pin */
			uint8_t level : 1;
			uint8_t last : 1;
		};
	} b4;
	union {                         /* +0x05: the DSP link and service holds */
		uint8_t byte;
		struct {
			uint8_t logOn : 1;      /* the DSP link has delivered data: the energy log may run */
			uint8_t linkStarted : 1; /* the first good exchange with the DSPs is done */
			uint8_t f2 : 1;         /* set at the first exchange when the run clock's date is today */
			uint8_t serviceHold : 1; /* an update or a service screen runs: no DSP exchange, no
			                          * daily restart, no link watchdog, factory passwords only */
			uint8_t f4 : 1;
			uint8_t f5 : 1;
			uint8_t f6 : 1;         /* a result flag of the auto test steps */
			uint8_t f7 : 1;
		};
	} b5;
	union {                         /* +0x06: password screen, auto test */
		uint8_t byte;
		struct {
			uint8_t sysInfoPwd : 1; /* the password screen is the one of System Information */
			uint8_t f1 : 1;
			uint8_t f2 : 1;
			uint8_t f3 : 1;
			uint8_t f4 : 1;
			uint8_t f5 : 1;
			uint8_t autotest : 1;   /* the auto test drives the DSPs */
			uint8_t autotestBegin1 : 1; /* the auto test was started by AutoTest_Begin */
		};
	} b6;
	union {                         /* +0x07: auto test */
		uint8_t byte;
		struct {
			uint8_t f0 : 1;         /* set by AutoTest_Begin2 (byte 6 bit 7 the other way round) */
			uint8_t f1 : 1;
			uint8_t f2 : 1;
			uint8_t f3 : 1;
			uint8_t f4 : 1;
			uint8_t f5 : 1;
			uint8_t f6 : 1;
			uint8_t f7 : 1;
		};
	} b7;
	uint8_t rtcSyncCnt;             /* +0x08 calls of Rtc_SyncEvery3 since the clock chip was written */
	uint8_t code;                   /* +0x09 key bits held (latched) */
	uint8_t debounce;               /* +0x0A key debounce counter */
	uint8_t released;               /* +0x0B the key release has been reported */
	uint8_t b0c[4];                 /* +0x0C */
	uint16_t cnt;                   /* +0x10 external watchdog counter */
	uint8_t cnt12;                  /* +0x12 countdown to reopen the home screen */
	uint8_t cnt13;                  /* +0x13 10 s divider of Task09_PeriodicJobs */
	uint8_t cnt14;                  /* +0x14 4 s divider: Uart0_AtPoll */
	uint8_t b15;                    /* +0x15 */
	uint16_t linkIdle;              /* +0x16 quarter seconds since the last frame to the DSPs; 241 = restart */
	uint8_t cnt18;                  /* +0x18 countdown; at 0, P2.9 is cleared */
	uint8_t b19;                    /* +0x19 */
	uint16_t meterTmo;              /* +0x1A reply timeout of the external energy meter */
} StateFlags_t;

extern StateFlags_t g_stateFlags;   /* 0x100014B0 */

/* The same layout with byte alignment: the auto test files were built with a view of only the
 * flag bytes (alignment 1). With the 2-byte alignment of StateFlags_t GCC writes the bits of
 * bytes 6 and 7 that are cleared together in one halfword (ldrh / bic / strh) instead of one
 * byte each; they use g_stateFlags through an ME3K_AS_BUILT_DATA alias of this type. */
typedef StateFlags_t StateFlagsAlign1_t __attribute__((aligned(1)));

#endif
