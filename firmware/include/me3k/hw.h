/* include/me3k/hw.h - the application's calls with hardware types: its UART senders (src/app), the NXP
 * driver calls it makes (src/nxp) and the CAN message of this build.
 * The NXP calls are declared as the application was built: enum parameters (CAN_INT_EN_Type,
 * FunctionalState, ...) as uint32_t and Status results as uint32_t; the values are the same
 * (reviewed in config/proto_reviewed.txt). */
#ifndef ME3K_HW_H
#define ME3K_HW_H

#include <stdint.h>
/* the peripheral types of LPC17xx.h (tagged there, so both can be included) */
typedef struct LPC_UART_TypeDef LPC_UART_TypeDef;
typedef struct LPC_CAN_TypeDef LPC_CAN_TypeDef;
typedef struct LPC_CANAF_TypeDef LPC_CANAF_TypeDef;
typedef struct LPC_TIM_TypeDef LPC_TIM_TypeDef;

/* GPIO pins, as masks: Pn_ = port n. docs/hardware.md */
#define P0_LED0        (1 << 8)
#define P0_LED1        (1 << 22)
#define P0_LED_FAULT   (1 << 9)
#define P0_SD_CS       (1 << 16)
#define P0_LCD_RD      (1 << 6)     /* /RD, held high */
#define P0_LCD_A0      (1 << 7)     /* 0 command, 1 data */
#define P1_LCD_CS      (1 << 0)     /* /CS */
#define P1_LCD_RESET   (1 << 1)
#define P1_LCD_BACKLIGHT (1 << 4)   /* low = on */
#define P1_LCD_WR      (1 << 8)     /* /WR */
#define P0_KEY_DOWN    (1 << 23)    /* the keys of the older board (g_keyPinsAlt 0) */
#define P0_KEY_OK      (1 << 24)
#define P0_KEY_BACK    (1 << 25)
#define P0_KEY_UP      (1 << 26)
#define P1_KEY_DOWN    (1 << 18)    /* the keys of the newer board (g_keyPinsAlt 1) */
#define P1_KEY_OK      (1 << 19)
#define P1_KEY_BACK    (1 << 20)
#define P1_KEY_UP      (1 << 21)
#define P0_STRAP_REV_A (1 << 19)    /* board straps, read once by main: either one high = the newer revision */
#define P0_STRAP_REV_B (1 << 20)
#define P0_STRAP_RTC   (1 << 21)    /* clock chip type, g_rtcType */
#define P2_HEARTBEAT   (1 << 2)     /* input, ExtHeartbeat_Watch */
#define P2_FAULT_OUT   (1 << 3)
#define P2_UART2_TX    (1 << 4)     /* RS485 driver of UART2: high = send */
#define P2_DSP_SELECT  (1 << 10)
#define P2_DSP_READY   (1 << 11)    /* input */
#define P2_RS485_TX    (1 << 13)    /* RS485 driver of UART3: high = send */
#define P3_EXT_WDOG    (1 << 26)

/* a CAN message as lpc17xx_can.c of this build has it (NXP v3.1's CAN_MSG_Type has dataB at +8).
 * The BMS receivers name the data bytes d0 / d4 and some unused bytes unkN: both name sets. */
typedef struct {
	uint32_t id;
	union { uint8_t dataA[4]; uint8_t d0[4]; };    /* CAN data bytes 0..3 */
	uint8_t unk8, unk9;
	union { uint8_t dataB[4]; uint8_t d4[4]; };    /* CAN data bytes 4..7 */
	uint8_t len;
	union { uint8_t format; uint8_t unkF; };
	union { uint8_t type; uint32_t unk10; };
} CanMsg_t;
typedef CanMsg_t BmsCanMsg_t;
/* CanMsg_t.format (also BmsCanPollCfg_t.format) and .type */
enum {
	CANMSG_STD_ID = 0,   /* 11-bit identifier */
	CANMSG_EXT_ID = 1,   /* 29-bit identifier */
	CANMSG_DATA   = 0    /* .type: a data frame */
};
/* arguments of the CAN driver calls below (lpc17xx_can.h has them as enums; it cannot be included) */
enum {
	CANDRV_INT_RX    = 0,   /* CAN_IRQCmd: the receive interrupt (CANINT_RIE) */
	CANDRV_AF_BYPASS = 2,   /* CAN_SetAFMode: every frame is received (CAN_AccBP) */
	CANDRV_STS_SR    = 3    /* CAN_GetCTRLStatus: the status register CANxSR (CANCTRL_STS) */
};

/* the callback types of UART_SetupCbs (NXP driver library v2.x, removed in v3) */
#define UART_CBS_RECEIVE    0
#define UART_CBS_TRANSMIT   1
#define UART_CBS_ERR        3

/* the ring buffers of the UARTs (src/app/uart_ring.c, uart2.c, uart_getbyte.c) */
#define UART_RING_BUFSIZE 256
#define __BUF_MASK (UART_RING_BUFSIZE-1)
#define __BUF_IS_FULL(head, tail) ((tail&__BUF_MASK)==((head+1)&__BUF_MASK))
#define __BUF_WILL_FULL(head, tail) ((tail&__BUF_MASK)==((head+2)&__BUF_MASK))
#define __BUF_IS_EMPTY(head, tail) ((head&__BUF_MASK)==(tail&__BUF_MASK))
#define __BUF_RESET(bufidx)	(bufidx=0)
#define __BUF_INCR(bufidx)	(bufidx=(bufidx+1)&__BUF_MASK)
typedef struct {
	volatile uint32_t tx_head;
	volatile uint32_t tx_tail;
	volatile uint32_t rx_head;
	volatile uint32_t rx_tail;
	volatile uint8_t tx[UART_RING_BUFSIZE];
	volatile uint8_t rx[UART_RING_BUFSIZE];
} UART_RING_BUFFER_T;

/* src/app/uart_ring.c, uart2.c: send / read buflen bytes; the number of bytes */
uint32_t Uart0_Send(LPC_UART_TypeDef *UARTPort, uint8_t *txbuf, uint8_t buflen);
uint32_t Uart1_Send(LPC_UART_TypeDef *UARTPort, uint8_t *txbuf, uint8_t buflen);
uint32_t Uart3_Send(LPC_UART_TypeDef *UARTPort, uint8_t *txbuf, uint8_t buflen);
uint32_t Uart1_Read(LPC_UART_TypeDef *UARTPort, uint8_t *rxbuf, uint8_t buflen);

/* src/nxp */
#ifndef LPC17XX_CAN_H_                  /* (lpc17xx_can.h has them with its enum types) */
void CAN_Init(LPC_CAN_TypeDef *CANx, uint32_t baudrate);
void CAN_SetAFMode(LPC_CANAF_TypeDef *CANAFx, uint32_t AFMode);
void CAN_IRQCmd(LPC_CAN_TypeDef *CANx, uint32_t arg, uint32_t NewState);
uint32_t CAN_SendMsg(LPC_CAN_TypeDef *CANx, CanMsg_t *msg);
uint32_t CAN_ReceiveMsg(LPC_CAN_TypeDef *CANx, CanMsg_t *msg);
uint32_t CAN_IntGetStatus(LPC_CAN_TypeDef *CANx);
uint32_t CAN_GetCTRLStatus(LPC_CAN_TypeDef *CANx, uint32_t arg);
#endif
#ifndef __LPC17XX_TIMER_H_
void TIM_ClearIntPending(LPC_TIM_TypeDef *TIMx, uint32_t IntFlag);
#endif
void UART_SetupCbs(LPC_UART_TypeDef *UARTx, uint8_t CbType, void *pfnCbs);   /* (not in lpc17xx_uart.h) */
#ifndef LPC17XX_WDT_H_
void WDT_Feed(void);
#endif

/* src/nxp/lpc17xx_can.c (this build's additions) */
void Can_ClearErrCounters(LPC_CAN_TypeDef *CANx);
void Can_EnterReset(LPC_CAN_TypeDef *CANx);
void Can_LeaveReset(LPC_CAN_TypeDef *CANx);
/* src/app/uart2.c */
uint32_t Uart2_Send(LPC_UART_TypeDef *UARTPort, uint8_t *txbuf, uint8_t buflen);
uint32_t Uart2_Read(LPC_UART_TypeDef *UARTPort, uint8_t *rxbuf, uint8_t buflen);
/* the external interrupt and watchdog calls of the application, as built (enums as bytes) */
typedef struct { uint8_t line; uint8_t mode; uint8_t polarity; } ExtiCfg_t;
#ifndef __LPC17XX_EXTI_H_
void EXTI_Init(void);
void EXTI_Config(ExtiCfg_t *cfg);
void EXTI_ClearEXTIFlag(int line);
#endif
#ifndef LPC17XX_WDT_H_
void WDT_Init(uint8_t clk, uint8_t mode);
void WDT_Start(uint32_t timeout);
void WDT_UpdateTimeOut(uint32_t timeout);
#endif

/* The NVIC enable registers for the two files that define NVIC_EnableIRQ / NVIC_DisableIRQ as
 * functions, as the original does (src/app/meter.c, irq_priv.c): they cannot include core_cm3.h,
 * whose versions are inline. Everywhere else: NVIC of include/nxp/LPC17xx.h. */
typedef struct { volatile uint32_t ISER[8]; uint32_t r0[24]; volatile uint32_t ICER[8]; } NvicEnable_t;
#define NVIC_ENABLE ((NvicEnable_t *)0xE000E100)

/* ---- data (RAM / flash addresses and notes from config/symbols.txt) ---- */
extern UART_RING_BUFFER_T g_uart3Ring;   /* 0x10004E98 UART3 (RS485) */
extern UART_RING_BUFFER_T g_uart1Ring;   /* 0x2007E188 UART1 (the DSPs) */
extern UART_RING_BUFFER_T g_uart0Ring;   /* 0x2007E4F8 UART0 */
extern UART_RING_BUFFER_T g_uart2Ring;   /* 0x2007F0F8 UART2 (the battery) */
extern CanMsg_t g_canRxMsg;   /* 0x2007F474 the CAN2 message received */
#ifdef LPC_TYPES_H
/* the UART drivers' "transmit interrupt active" flags (src/app/uart_ring.c, uart2.c) */
extern __IO FlagStatus g_uart0TxIntStat, g_uart1TxIntStat, g_uart2TxIntStat, g_uart3TxIntStat;
#endif

#endif
