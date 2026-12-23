/* SPDX-License-Identifier: 0BSD */
/* Community Edition: RS485 bus guard (frees the bus when the inverter holds it without sending) and the
 * RS485 statistics of System Information page 4 (at the end of the file).
 *
 * RS485 is half duplex: while P2.13 (driver enable) is high the inverter drives the bus and
 * cannot hear anybody. Uart3_Send sets the pin, and only the end of a transmission
 * (Uart3_IntTransmit) clears it. If the pin is high with nothing left to send, nothing ever
 * clears it: no request is heard, so no reply is sent, so there is no next end of a
 * transmission. RS485 is dead until a restart, while everything else works.
 *
 * The one known way into that state is closed at its cause (the `FIOSET |=` on port 2, see
 * Uart3_Send in src/app/uart_ring.c). The guard is the net below it, for that and for anything
 * else that leaves the driver on: a transmit interrupt that never comes with bytes still in the
 * ring (TxIntStat stays SET, and Uart3_Send then only waits for that interrupt), or a cause
 * nobody has found yet. It touches UART3 and P2.13 only.
 *
 * How. Task07 calls it before it looks for received bytes, about every 160 ms, and only while
 * the inverter is the slave. The bus counts as stuck when at CE_BUSGUARD_CALLS calls in a row
 *   - P2.13 is high,
 *   - the transmitter is completely empty (TEMT: holding and shift register), and
 *   - neither index of the transmit ring has moved since the call before.
 * Then the transmit side goes back to its idle state. It is on purpose not decided by
 * TxIntStat, which is wrong in the case of the lost interrupt.
 *
 * Why it cannot cut a reply short. While bytes go out TEMT is 0: the interrupt refills the
 * transmitter as soon as it is empty and waits in the interrupt for the last byte, so the task
 * does not run in between. A call that did see TEMT = 1 would have to see it three times, at
 * least one period of Task07 apart, with the ring standing still. A stuck bus is free again
 * after about half a second; the master loses the request it was waiting for.
 *
 * CE_Rs485_GuardCount: how often the guard had to act since the start, Modbus register
 * CE_REG_RS485_GUARD. It should stay 0; a client that logs it shows whether the inverter ever
 * was in that state. */
#include <stdint.h>
#include <string.h>
#include "lpc17xx_uart.h"
#include "me3k_enums.h"
#include "me3k/ce.h"
#include "me3k/hw.h"
#include "me3k/modbus.h"
#include "me3k/os.h"
#include "ucos_ii.h"

#define CE_BUSGUARD_CALLS 3

static volatile uint16_t s_guardCount;
static uint8_t s_fastPass;                    /* Task07 is in a fast pass (CE_Rs485_Parse, below) */

void CE_Rs485_BusGuard(void)
{
	static uint32_t s_head, s_tail;
	static uint8_t s_calls;
	uint32_t head = g_uart3Ring.tx_head;
	uint32_t tail = g_uart3Ring.tx_tail;

	if (s_fastPass)
		return;                             /* counted on the 160 ms passes only: three calls = ~480 ms */

	if (!(LPC_GPIO2->FIOPIN & P2_RS485_TX) || UART_CheckBusy((LPC_UART_TypeDef *)LPC_UART3) == SET)
	{
		s_calls = 0;                        /* receiving, or sending: nothing wrong */
		return;
	}
	if (s_calls == 0 || head != s_head || tail != s_tail)
	{
		s_head = head;
		s_tail = tail;
		s_calls = 1;                        /* first call that looks stuck, or the ring has moved */
		return;
	}
	if (++s_calls < CE_BUSGUARD_CALLS)
		return;
	s_calls = 0;
	UART_IntConfig((LPC_UART_TypeDef *)LPC_UART3, UART_INTCFG_THRE, DISABLE);
	__BUF_RESET(g_uart3Ring.tx_head);       /* what was left of a reply is too old to be sent */
	__BUF_RESET(g_uart3Ring.tx_tail);
	g_uart3TxIntStat = RESET;               /* the transmit state of UART3 */
	LPC_GPIO2->FIOCLR = P2_RS485_TX;            /* listen again */
	if (s_guardCount != 0xFFFF)
		s_guardCount++;
}

uint16_t CE_Rs485_GuardCount(void)
{
	return s_guardCount;
}

/* ---- RS485 statistics: System Information page 4 (CE_Rs_Draw in ce_menu.c) ----
 *
 * Counts what the receive path of the RS485 Modbus slave sees, so that a client that gets no
 * answer can be told apart from an inverter that got no request (issue 6: a bridge that polls
 * with one request at a time and a 400 ms time-out). Counted since the start, or since OK on the
 * page. Only counting: nothing here changes what is received or answered, no card, no EEPROM, no
 * waits.
 *   answered   replies handed to UART3
 *   badCrc     frames for us whose CRC is wrong (not carried out; a 0x10 write gets an error reply,
 *              0x42 / 0x49 result 2); shifted: those that look moved by one stray byte (began with 0x00 / 0x88,
 *              or with our address followed by our address and a function code): Rs485_RxFrame
 *              takes 0x00 and 0x88 as a frame start, so a noise byte read as 0x00 makes the request
 *              behind it one byte late. A likely count, not a proof.
 *   broken     frames cut short (the 500 ms receive time-out with bytes collected, also a single stray
 *              byte that reads as a frame start; also, rarely, a handler that took over 500 ms, whose
 *              frame is answered all the same) or longer than Rs485_RxFrame takes (> 120 after the
 *              6-byte header)
 *   lineErr    UART3 line errors (overrun, parity, framing, break), and bytes lost to a full ring
 *   other      bytes that start no frame (another address, another device, noise)
 *   slowest    the last byte of a request in to its reply handed to UART3 (OSTime: 10 ms steps);
 *              function 0x60 (reads the SD card) left out. Functions that Task09 answers later
 *              (g_modbusNoReply: 0x01, 0x04, 0x07, 0x08, 0x13, 0x31, 0x32) count as a request, not as answered
 *   gap        the longest time between two 160 ms passes of Task07 (fast passes left out)
 * Writers: Task07 (answered .. other, slowest, gap, the reset), TIMER1 (s_brokenTmo), UART3
 * (s_lineErr, s_lastRxTick): each counter has one writer; the reset of the interrupt ones runs in
 * an OS critical section. The page only reads (32-bit reads are whole). */
#define CE_LSR_ERRORS (UART_LSR_OE | UART_LSR_PE | UART_LSR_FE | UART_LSR_BI)
#define CE_RX_MAX       (4 + MB_RX_DATA_MAX)  /* the CRC's position at most: Rs485_RxFrame takes 120 after the header */
#define CE_FRAME_SKIP   2                     /* CE_Rs485_FrameIn: length out of range, the CRC not read */

static uint32_t s_frames;                     /* complete frames for us, any CRC: CE_Rs485_Deferred; never reset */
static uint32_t s_answered, s_badCrc, s_shifted, s_brokenLen, s_other;
static uint32_t s_slowest, s_gap, s_lastReq, s_lastPass, s_brokenTmoBase, s_lineErrBase;
static uint8_t s_haveReq, s_passSeen, s_slowKnown;
static volatile uint8_t s_resetReq;
static uint32_t s_frameTick;                  /* the last byte's tick, taken when the frame is handed over */
static volatile uint32_t s_brokenTmo, s_lineErr, s_lastRxTick;   /* written by interrupts */

void CE_Rs485_Pass(void)
{
	uint32_t now = OSTime;

	if (s_resetReq)
	{
		s_answered = s_badCrc = s_shifted = s_brokenLen = s_other = s_slowest = s_gap = 0;
		s_slowKnown = s_passSeen = 0;
		OS_ENTER_CRITICAL();
		s_brokenTmoBase = s_brokenTmo;        /* the interrupts' counters are not written here */
		s_lineErrBase = s_lineErr;
		OS_EXIT_CRITICAL();
		s_resetReq = 0;
	}
	if (s_passSeen && now - s_lastPass > s_gap)
		s_gap = now - s_lastPass;
	s_lastPass = now;
	s_passSeen = 1;
}

void CE_Rs485_OtherByte(void)
{
	s_other++;
}

void CE_Rs485_TooLong(void)
{
	s_brokenLen++;
}

void CE_Rs485_Timeout(void)
{
	s_brokenTmo++;
}

void CE_Rs485_LineStatus(uint32_t lsr)
{
	if (lsr & CE_LSR_ERRORS)
		s_lineErr++;
}

static volatile uint8_t s_rxSeen;             /* UART3: a byte came in since TIMER1's last look */

void CE_Rs485_ByteIn(int stored)
{
	if (!stored)
		s_lineErr++;                          /* the ring was full: the byte is lost */
	s_lastRxTick = OSTime;
	s_rxSeen = 1;
}

uint8_t CE_Rs485_FrameIn(const uint8_t *rx, uint16_t len)
{
	s_frames++;
	s_frameTick = s_lastRxTick;               /* before the reply: a later byte must not move it */
	if (len > CE_RX_MAX)                      /* never now: Task09 no longer changes g_rs485ReplyLen (below, */
		return CE_FRAME_SKIP;                 /* CE_Rs485_Deferred); kept as a net: no read behind the frame */
	return Modbus_CrcMismatch(rx, (uint8_t)len);
}

void CE_Rs485_FrameDone(const uint8_t *rx, uint8_t bad, uint8_t sent)
{
	uint32_t now = OSTime, d;

	if (bad == CE_FRAME_SKIP)
		return;
	if (bad)
	{
		s_badCrc++;
		if (rx[0] != g_modbusAddr || (rx[1] == g_modbusAddr && (rx[2] == MBFN_READ_REGS
		    || rx[2] == MBFN_WRITE_REGS || rx[2] == MBFN_PASSIVE_CMD || rx[2] == MBFN_HEARTBEAT)))
			s_shifted++;
		return;
	}
	s_lastReq = now;
	s_haveReq = 1;
	if (!sent)
		return;
	s_answered++;
	d = now - s_frameTick;
	if (rx[1] != MBFN_READ_SD_RECORD && (int32_t)d >= 0 && (!s_slowKnown || d > s_slowest))
	{
		s_slowest = d;
		s_slowKnown = 1;
	}
}

void CE_Rs485_Get(CE_Rs485Stats *s)
{
	uint32_t now = OSTime;

	s->answered = s_answered;
	s->badCrc = s_badCrc;
	s->shifted = s_shifted;
	s->broken = s_brokenLen + (s_brokenTmo - s_brokenTmoBase);
	s->lineErr = s_lineErr - s_lineErrBase;
	s->other = s_other;
	s->slowestMs = s_slowest * (1000 / OS_TICKS_PER_SEC);
	s->slowestKnown = s_slowKnown;
	s->gapMs = s_gap * (1000 / OS_TICKS_PER_SEC);
	s->gapKnown = s_gap != 0;
	s->haveReq = s_haveReq;
	s->lastReqS = (now - s_lastReq) / OS_TICKS_PER_SEC;
}

void CE_Rs485_ResetRequest(void)
{
	s_resetReq = 1;
}

/* ---- The functions Task09 carries out (0x01, 0x04, 0x07, 0x08, 0x13, 0x31, 0x32) ----
 *
 * Task07 leaves such a request in g_rs485RxBuf and sets g_modbusNoReply; Task09 takes it within a
 * second. Sofar's Task09 worked in Task07's buffers and wrote its reply's length to g_rs485ReplyLen,
 * which is also the length of the frame Task07 is receiving. A request that came in meanwhile
 * changed the data of a DSP table after its CRC check (DspParam_Write copies them again at each
 * try), or was mixed into the reply; and the frame being received got a wrong length. Ordinary
 * clients too: a noise byte 0x00 before a request to address 1 reads as address 0, function 0x01;
 * Task09 then took a write (0x10) that was half in by now, and sent an error reply into it.
 * Here Task09 works on its own copy, and only on its own functions. The handlers check the CRC of
 * that copy, so a frame half overwritten when it is taken is refused (they return 0 for a wrong
 * CRC, no reply). The reply goes out only when Task07 has taken no other complete
 * frame for us since (the client has moved on); the same request once more is a client's retry, and
 * this reply answers it. A newer request that also is for Task09 keeps g_modbusNoReply set.
 * g_modbusNoReply is cleared after Uart3_Send, as in Sofar's: until then no fast wake of Task07 can
 * put its own reply into this one. As before: its 160 ms pass can, in the few instructions between
 * the last check and the end of Uart3_Send, and a request replaced before
 * Task09 takes it is lost (the client repeats it). */
static int is_deferred(uint8_t fn)            /* as in Modbus_SlaveDispatch (modbus_dispatch.c); 0x08 does nothing */
{
	return fn == MBFN_DSP_SETTING || fn == MBFN_READ_INPUT_REGS || fn == MBFN_WRITE_DSP_PARAMS
	    || fn == MBFN_WRITE_PARAM_3A || fn == MBFN_CLEAR_ENERGY || fn == MBFN_COUNTRY_DEFAULTS;
}

void CE_Rs485_Deferred(void)
{
	static uint8_t s_defRx[sizeof(g_rs485RxBuf)], s_defTx[sizeof(g_rs485TxBuf)];
	uint32_t seq;
	uint8_t len, current;

	OS_ENTER_CRITICAL();
	if (g_modbusNoReply == 0)                 /* Task07 has answered another request since Task09 looked */
	{
		OS_EXIT_CRITICAL();
		return;
	}
	memcpy(s_defRx, g_rs485RxBuf, sizeof(s_defRx));
	seq = s_frames;
	OS_EXIT_CRITICAL();

	memset(s_defTx, 0, sizeof(s_defTx));
	len = is_deferred(s_defRx[1]) ? Modbus_SlaveDispatchFull(s_defRx, s_defTx) : 0;

	OS_ENTER_CRITICAL();
	current = s_frames == seq || memcmp(s_defRx, g_rs485RxBuf, sizeof(s_defRx)) == 0;
	seq = s_frames;
	OS_EXIT_CRITICAL();
	if (current && len != MB_REPLY_UNHANDLED && len != 0 && g_meterCtrl == SETTING_OFF)
		Uart3_Send((LPC_UART_TypeDef *)LPC_UART3, s_defTx, len);
	OS_ENTER_CRITICAL();
	if (current && s_frames == seq)           /* else it is a newer request's (an unknown function leaves it: the next pass clears it) */
		g_modbusNoReply = 0;
	OS_EXIT_CRITICAL();
}

/* ---- Fast wake: a request answered 10..40 ms after its last byte (roadmap 30) ----
 *
 * Task07 runs every 160 ms (TIMER1 posts g_semTask07 on every 16th 10 ms tick), so a request waited
 * 0..160 ms before it was even parsed. Now TIMER1 also looks at the line on each tick: a tick with no
 * new byte after bytes came in (the frame is over; Modbus' gap is 3.5 characters, 4 ms at 9600 baud)
 * wakes Task07 once more, for the frame work only (CE_Rs485_Parse). The periodic work of the pass
 * (statistics' gap, bus guard, ADC, logic interface) stays on the 160 ms tick.
 * Worth a wake (s_ownTalk / burstOk): the burst began after 150 ms of quiet, or Task07's last parse was
 * one of ours answered and nothing else (a client polling back to back). Foreign traffic, noise, a bad
 * or unanswered frame: only the 160 ms tick until the line has been quiet 150 ms again.
 * How many (the bound, whatever the rule above says): a fast post only 4 ticks or more after any post,
 * so at most 3 fast passes between two 160 ms passes; none while the previous one is not taken, with Meter Control on
 * (Task07 is the meter's master) or while Task09 has a deferred function to answer
 * (g_modbusNoReply: until Task09 has copied its frame the next request would overwrite it; after
 * that a complete one would cost it its reply). A wake held back by the bound is
 * tried again at the next quiet tick (the ring still holds the bytes).
 * The two wakes are told apart by flags read in the same critical section as the semaphore's
 * collapse (CE_Rs485_Wake); a fast pass is one with the fast flag and not the tick flag, anything
 * else (the first pass at the start, a lost flag) is a full pass, as before.
 * Writers: TIMER1 (the throttle state, s_tickWake, s_fastWake set), UART3 (s_rxSeen set; TIMER1
 * clears it: TIMER1's priority is above UART3's), Task07 (the flags cleared in a critical section,
 * s_ownTalk). CE_RS485_FAST_WAKE 0 leaves the 160 ms passes only. */
#ifndef CE_RS485_FAST_WAKE
#define CE_RS485_FAST_WAKE 1
#endif
#define CE_FW_QUIET   15                      /* ticks of quiet before a burst that may be answered at once (150 ms) */
#define CE_FW_SPACING 4                       /* ticks from any post to a fast post: at most 3 fast passes between two 160 ms ones */
/* s_sincePost: the tick of a post counts as 1 (TickPost sets 0 just before Tick's increment in the same
 * interrupt, a fast post sets 1), so "4 ticks since the post" is s_sincePost > CE_FW_SPACING */

static volatile uint8_t s_tickWake, s_fastWake, s_ownTalk;
static uint8_t s_quiet, s_sincePost, s_burstOk;   /* TIMER1 only */
static volatile uint32_t s_fastPosts, s_fastAnswered;   /* for tests and later the page: wakes, and replies on them */

/* TIMER1, at its 16th-tick post of g_semTask07 */
void CE_Rs485_TickPost(void)
{
	s_tickWake = 1;
	s_sincePost = 0;
}

/* TIMER1, every 10 ms tick, after its own work */
void CE_Rs485_Tick(void)
{
	if (s_sincePost < 0xFF)
		s_sincePost++;
	if (s_rxSeen)
	{
		s_rxSeen = 0;                         /* bytes are coming: wait for a quiet tick */
		if (s_quiet >= CE_FW_QUIET)
			s_burstOk = 1;                    /* after 150 ms of quiet */
		s_quiet = 0;
		return;
	}
	if (s_quiet < 0xFF)
		s_quiet++;
	if (g_uart3Ring.rx_head == g_uart3Ring.rx_tail)
	{
		s_burstOk = 0;                        /* nothing left to parse: a pass took the burst */
		return;
	}
	if (!CE_RS485_FAST_WAKE || !(s_burstOk || s_ownTalk) || s_sincePost <= CE_FW_SPACING || s_fastWake
	    || g_meterCtrl != SETTING_OFF || g_modbusNoReply)
		return;
	s_burstOk = 0;
	s_sincePost = 1;
	s_fastWake = 1;
	s_fastPosts++;
	OSSemPost(g_semTask07);
}

/* Task07, right after its OSSemPend: the semaphore's collapse (Sofar's OSSemSet) and the wake's kind in
 * one critical section. 1 = a fast pass (frame work only), 0 = a full pass */
int CE_Rs485_Wake(void)
{
	uint8_t err, tick, fast;

	OS_ENTER_CRITICAL();
	OSSemSet(g_semTask07, 0, &err);
	tick = s_tickWake;
	fast = s_fastWake;
	s_tickWake = 0;
	s_fastWake = 0;
	OS_EXIT_CRITICAL();
	return fast && !tick;
}

/* Task07: Rs485_RxFrame, and from what it did whether the line carries only our conversation: bytes
 * taken, one more answered, nothing else counted and no frame left open = ours; anything else taken =
 * not (a foreign frame start 0x00 / 0x88 / our address swallows bytes without a count, so an open
 * frame counts against it too, once it ends); nothing taken, or only the start of a frame, = unchanged */
void CE_Rs485_Parse(int fast)
{
	uint32_t tail = g_uart3Ring.rx_tail, ans = s_answered, bad = s_badCrc, oth = s_other, len = s_brokenLen;
	int counted;

	if (fast && g_modbusNoReply)          /* posted before a pass handed a request to Task09: its frame */
		return;                           /* stays in g_rs485RxBuf until Task09 has copied it; new bytes wait for a 160 ms pass */
	s_fastPass = (uint8_t)fast;
	Rs485_RxFrame();
	s_fastPass = 0;
	if (g_uart3Ring.rx_tail == tail)
		return;
	counted = s_badCrc != bad || s_other != oth || s_brokenLen != len;
	if (!counted && s_answered == ans && g_rs485RxState != MBRX_ADDR)
		return;                               /* only a frame's start taken (a 160 ms pass in the middle of a
		                                       * request): the pass that closes it decides */
	s_ownTalk = s_answered != ans && !counted && g_rs485RxState == MBRX_ADDR;
	if (fast && s_answered != ans)
		s_fastAnswered++;
}
