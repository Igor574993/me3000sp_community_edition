/* Sofar application code from their modified copy of NXP lpc17xx_can.c (the object's assert
 * strings say "LPC17xx\\lpc17xx_can.c"; these functions sit between the driver functions at
 * 0x1B0D4..0x1B549): the CAN2 interrupt handler for the battery (BMS) port and the setup of the
 * BMS CAN driver table. */
#include <stdint.h>
#include "me3k_enums.h"
#include "me3k/battery.h"
#include "me3k/system.h"
#include "me3k/bms.h"
#include "me3k/os.h"
#include "me3k/hw.h"
#include "LPC17xx.h"




/* 0x0001B004: battery CAN (CAN2) start-up: 250 kbit/s for battery type 3, else 500 kbit/s; acceptance
 * filter bypassed (all frames received); the RX interrupt only once g_canStarted is set. */
void BmsCan_Init(void)
{
	BmsCan_InitOps();
	g_bms.bmsCapacity = 0;
	if (g_bms.type == BATTYPE_ALPHA)
	{
		CAN_Init(LPC_CAN2, 250000);
	}
	else
	{
		CAN_Init(LPC_CAN2, 500000);
	}
	NVIC_SetPriorityEnable(CAN_IRQn, 24);
	CAN_SetAFMode(LPC_CANAF, CANDRV_AF_BYPASS);
	if (g_canStarted)
	{
		CAN_IRQCmd(LPC_CAN2, CANDRV_INT_RX, 1);
	}
	else
	{
		CAN_IRQCmd(LPC_CAN2, CANDRV_INT_RX, 0);
	}
}

/* 0x0001B070: the same without resetting the ops table (re-init after a battery type change). */
void BmsCan_Reinit(void)
{
	if (g_bms.type == BATTYPE_ALPHA)
	{
		CAN_Init(LPC_CAN2, 250000);
	}
	else
	{
		CAN_Init(LPC_CAN2, 500000);
	}
	NVIC_SetPriorityEnable(CAN_IRQn, 24);
	CAN_SetAFMode(LPC_CANAF, CANDRV_AF_BYPASS);
	if (g_canStarted)
	{
		CAN_IRQCmd(LPC_CAN2, CANDRV_INT_RX, 1);
	}
	else
	{
		CAN_IRQCmd(LPC_CAN2, CANDRV_INT_RX, 0);
	}
}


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
	status = CAN_GetCTRLStatus(LPC_CAN2, CANDRV_STS_SR);
	if ((status >> 6) & 1)                            /* SR.ES: error status -> reset controller */
	{
		g_canErrCount++;
		Can_EnterReset(LPC_CAN2);
		Can_ClearErrCounters(LPC_CAN2);
		Can_LeaveReset(LPC_CAN2);
	}
	OSIntExit();
}


/* 0x0001B2C8 */
void BmsCan_InitOps(void)
{
	g_bmsOps.testMode = 0;
	g_bmsOps.txMsg.len = 8;
	g_bmsOps.txMsg.type = CANMSG_DATA;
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
