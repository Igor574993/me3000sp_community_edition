/* Sofar application code from their modified copy of NXP lpc17xx_can.c (the object's assert
 * strings say "LPC17xx\\lpc17xx_can.c"; these functions sit between the driver functions at
 * 0x1B0D4..0x1B549): the CAN2 interrupt handler for the battery (BMS) port and the setup of the
 * BMS CAN driver table. */
#include <stdint.h>
#include "me3k_enums.h"

/* CAN_MSG_Type as this (v2.x-era) driver lays it out: dataB at +0xA, 20 bytes in all. */
typedef struct
{
	uint32_t id;
	uint8_t  dataA[4];
	uint8_t  unk8;
	uint8_t  unk9;
	uint8_t  dataB[4];
	uint8_t  len;
	uint8_t  format;
	uint8_t  type;
} CanMsg_t;

typedef void (*BmsCanRxFn)(CanMsg_t msg);

typedef struct
{
	CanMsg_t    txMsg;         /* +0x00 */
	uint8_t     testMode;      /* +0x14 */
	void      (*poll)(void);   /* +0x18 */
	void      (*poll2)(void);  /* +0x1C */
	BmsCanRxFn  onRx;          /* +0x20 */
	BmsCanRxFn  rx[7];         /* +0x24 */
} BmsOps_t;

typedef struct LPC_CAN_TypeDef LPC_CAN_TypeDef;
#define LPC_CAN2 ((LPC_CAN_TypeDef *)0x40048000)

extern uint32_t CAN_IntGetStatus(LPC_CAN_TypeDef *CANx);
extern uint32_t CAN_ReceiveMsg(LPC_CAN_TypeDef *CANx, CanMsg_t *msg);
extern uint32_t CAN_GetCTRLStatus(LPC_CAN_TypeDef *CANx, uint32_t arg);
extern void Can_EnterReset(LPC_CAN_TypeDef *CANx);
extern void Can_ClearErrCounters(LPC_CAN_TypeDef *CANx);
extern void Can_LeaveReset(LPC_CAN_TypeDef *CANx);
extern void OSIntEnter(void);
extern void OSIntExit(void);

typedef struct LPC_CANAF_TypeDef LPC_CANAF_TypeDef;
#define LPC_CANAF ((LPC_CANAF_TypeDef *)0x4003C000)

extern void CAN_Init(LPC_CAN_TypeDef *CANx, uint32_t baudrate);
extern void CAN_SetAFMode(LPC_CANAF_TypeDef *CANAFx, uint32_t AFMode);
extern void CAN_IRQCmd(LPC_CAN_TypeDef *CANx, uint32_t arg, uint32_t NewState);
extern uint8_t NVIC_SetPriorityEnable(int32_t irq, uint32_t prio);
extern void BmsCan_InitOps(void);

typedef struct
{
	uint16_t batteryType;          /* +0x00 */
	uint8_t  pad02[0x1A];
	uint16_t unk1C;                /* +0x1C */
} BmsCanView_t;

extern BmsCanView_t g_bms;           /* 0x2007F49C */
extern uint8_t g_canStarted;         /* 0x2007C163 */

/* 0x0001B004: battery CAN (CAN2) start-up: 250 kbit/s for battery type 3, else 500 kbit/s; acceptance
 * filter bypassed (all frames received); the RX interrupt only once g_canStarted is set. */
void BmsCan_Init(void)
{
	BmsCan_InitOps();
	g_bms.unk1C = 0;
	if (g_bms.batteryType == BATTYPE_ALPHA)
	{
		CAN_Init(LPC_CAN2, 250000);
	}
	else
	{
		CAN_Init(LPC_CAN2, 500000);
	}
	NVIC_SetPriorityEnable(25, 24);                   /* CAN_IRQn */
	CAN_SetAFMode(LPC_CANAF, 2);                      /* CAN_AccBP */
	if (g_canStarted)
	{
		CAN_IRQCmd(LPC_CAN2, 0, 1);                   /* CANINT_RIE, ENABLE */
	}
	else
	{
		CAN_IRQCmd(LPC_CAN2, 0, 0);
	}
}

/* 0x0001B070: the same without resetting the ops table (re-init after a battery type change). */
void BmsCan_Reinit(void)
{
	if (g_bms.batteryType == BATTYPE_ALPHA)
	{
		CAN_Init(LPC_CAN2, 250000);
	}
	else
	{
		CAN_Init(LPC_CAN2, 500000);
	}
	NVIC_SetPriorityEnable(25, 24);
	CAN_SetAFMode(LPC_CANAF, 2);
	if (g_canStarted)
	{
		CAN_IRQCmd(LPC_CAN2, 0, 1);
	}
	else
	{
		CAN_IRQCmd(LPC_CAN2, 0, 0);
	}
}

extern BmsOps_t g_bmsOps;            /* 0x2007F588 */
extern CanMsg_t g_canRxMsg;          /* 0x2007F474 */
extern uint32_t g_canIrqCount;       /* 0x2007C1D0 */
extern uint32_t g_canErrCount;       /* 0x2007C1D4 */

/* 0x0001B14C */
void CAN_IRQHandler(void)
{
	uint32_t status;

	OSIntEnter();
	g_canIrqCount++;
	status = CAN_IntGetStatus(LPC_CAN2);
	if (status & 1)                                   /* ICR.RI: frame received */
	{
		CAN_ReceiveMsg(LPC_CAN2, &g_canRxMsg);
		g_bmsOps.onRx(g_canRxMsg);
	}
	status = CAN_GetCTRLStatus(LPC_CAN2, 3);          /* CANCTRL_STS: CAN2SR */
	if ((status >> 6) & 1)                            /* SR.ES: error status -> reset controller */
	{
		g_canErrCount++;
		Can_EnterReset(LPC_CAN2);
		Can_ClearErrCounters(LPC_CAN2);
		Can_LeaveReset(LPC_CAN2);
	}
	OSIntExit();
}

extern void BmsCan_Poll(void);
extern void BmsCan_Poll2(void);
extern void BmsCan_OnRx(CanMsg_t msg);
extern void BmsCan_RxType0(CanMsg_t msg);
extern void BmsCan_RxPylon(CanMsg_t msg);
extern void BmsCan_RxType3(CanMsg_t msg);
extern void BmsCan_RxType4(CanMsg_t msg);
extern void BmsCan_RxType5(CanMsg_t msg);
extern void BmsCan_RxType6(CanMsg_t msg);

/* 0x0001B2C8 */
void BmsCan_InitOps(void)
{
	g_bmsOps.testMode = 0;
	g_bmsOps.txMsg.len = 8;
	g_bmsOps.txMsg.type = 0;                          /* DATA_FRAME */
	g_bmsOps.poll = BmsCan_Poll;
	g_bmsOps.poll2 = BmsCan_Poll2;
	g_bmsOps.onRx = BmsCan_OnRx;
	g_bmsOps.rx[0] = BmsCan_RxType0;
	g_bmsOps.rx[2] = g_bmsOps.rx[1] = BmsCan_RxPylon;
	g_bmsOps.rx[3] = BmsCan_RxType3;
	g_bmsOps.rx[4] = BmsCan_RxType4;
	g_bmsOps.rx[5] = BmsCan_RxType5;
	g_bmsOps.rx[6] = BmsCan_RxType6;
}
