/* Sofar application code: Task09's periodic worker (BMS polling and supervision, deferred Modbus
 * handling, assorted counters). See docs/pylontech.md and docs/architecture.md.
 * Many globals are not identified yet and keep their address as name. */
#include "LPC17xx.h"
#include <stdint.h>
#include "me3k_enums.h"

/* ---- views of shared structures (only the fields used here) ---- */
typedef struct
{
	uint8_t b0;
	uint8_t unk1_0 : 6;
	uint8_t bmsCommOk : 1;      /* +1 bit 6 */
	uint8_t unk1_7 : 1;
	uint8_t unk2_0 : 3;
	uint8_t wakeTask06 : 1;     /* +2 bit 3 */
	uint8_t unk2_4 : 1;
	uint8_t cmdBlocked : 1;     /* +2 bit 5 */
	uint8_t dischargeBlocked : 1; /* +2 bit 6 */
	uint8_t unk2_7 : 1;
} SysFlags_t;                   /* 0x2007C148 */

typedef struct
{
	uint8_t  unk00[0x46];
	uint8_t  f46_0 : 4;
	uint8_t  f46_4 : 1;         /* +0x46 bit 4 */
	uint8_t  f46_5 : 1;
	uint8_t  bmsCommFault : 1;  /* +0x46 bit 6 */
	uint8_t  f46_7 : 1;         /* +0x46 bit 7 */
	uint8_t  unk47[0x0F];
	uint16_t battVoltage56;     /* +0x56  0x1000152C */
	uint16_t battSocMin;        /* +0x58  0x1000152E */
} StatusView_t;                 /* 0x100014D6 */

typedef struct
{
	uint16_t batteryType;       /* +0x00 */
	uint16_t capacitySum;       /* +0x02 */
	uint16_t unk04;
	uint16_t limit06;           /* +0x06 */
	uint16_t maxChgCurrent;     /* +0x08 */
	uint16_t unk0A;             /* +0x0A  sent with capacitySum */
	uint16_t limit0C;           /* +0x0C */
	uint16_t maxDischgCurrent;  /* +0x0E */
} BmsView_t;                    /* 0x2007F49C */

typedef struct
{
	uint8_t  unk00[0x06];
	uint8_t  f6_0 : 6;
	uint8_t  autotest : 1;      /* +0x06 bit 6: auto test drives the DSPs */
	uint8_t  f6_7 : 1;
	uint8_t  f7_0 : 1;
	uint8_t  f7_1 : 1;          /* +0x07 bit 1 */
	uint8_t  f7_2 : 6;
	uint8_t  unk08[0x0B];
	uint8_t  cnt13;             /* +0x13 */
	uint8_t  cnt14;             /* +0x14 */
	uint8_t  unk15[0x03];
	uint8_t  cnt18;             /* +0x18 */
} Flags14b0_t;                  /* 0x100014B0 */

typedef struct
{
	uint8_t  unk00[0x18];
	void   (*poll)(void);       /* +0x18 */
	int    (*poll2)(void);      /* +0x1C */
} BmsOps_t;                     /* 0x2007F588 */

typedef struct
{
	uint8_t  unk00[0x28];
	void   (*fn28)(void);       /* +0x28 */
	uint8_t  unk2C[0x04];
	void   (*fn30)(void);       /* +0x30 */
	uint8_t  unk34[0x70];
	void   (*fnA4)(void);       /* +0xA4 */
} Ops8c8_t;                     /* 0x100008C8 */

typedef struct
{
	uint8_t  unk00;
	uint8_t  mode;              /* +0x01 */
	uint8_t  unk02[0x04];
	uint8_t  remoteAlive;       /* +0x06 */
	uint8_t  unk07;
	uint16_t cmd104Value;       /* +0x08  remote-control timeout, 0xFFFF = off */
} PassiveView_t;                /* 0x2007C278 */

typedef struct
{
	uint8_t  unk00[0x10];
	uint8_t  failCount;         /* +0x10 */
	uint8_t  unk11;
} PylonBattFail_t;

typedef struct
{
	uint16_t unk0;
	uint16_t unk2;
	uint16_t chgCurLimit;       /* +0x04 */
	uint16_t dischgCurLimit;    /* +0x06 */
	uint16_t unk8;
	uint16_t soc;               /* +0x0A */
	uint16_t capacityAh;        /* +0x0C */
	uint16_t unkE;
	uint8_t  failCount;         /* +0x10 */
} PylonBatt_t;

typedef struct os_event OS_EVENT;
extern uint8_t OSSemPost(OS_EVENT *pevent);

extern SysFlags_t    g_sysFlags;
extern StatusView_t  g_invStatus;   /* 0x100014D6 */
extern BmsView_t     g_bms;
extern Flags14b0_t   g_stateFlags;   /* 0x100014B0 */
extern BmsOps_t      g_bmsOps;           /* 0x2007F588 */
extern Ops8c8_t      g_menu;
extern PassiveView_t g_passive;
extern PylonBatt_t   g_pylonBatt[8];
extern OS_EVENT     *g_semTask06;

extern uint8_t  maybe_g_energyPending[];   /* 0x100052CC */
extern uint32_t g_energyStatsDate;   /* 0x2007C14C */
extern uint8_t  g_clockBcd;   /* 0x2007C0A6 */
extern uint8_t  g_dspParam39;   /* 0x2007C18C */
extern uint8_t  g_modbusNoReply;
extern uint8_t  g_canStarted;            /* 0x2007C163 */
extern uint8_t  g_rs485TxBuf[];
extern uint8_t  g_rs485RxBuf[];
extern uint8_t  g_rs485ReplyLen;   /* 0x10000003 */
extern uint8_t  g_batTypeChangeReq;          /* 0x10000407 battery-type change request */
extern uint16_t g_batTypeRequested;          /* 0x10000408 requested battery type */
extern uint16_t g_batteryTypeSetting;
extern uint8_t  g_uart2Ready;
extern uint8_t  g_pylonPollStep;
extern uint8_t  g_bmsCommLost;
extern uint8_t  g_bmsFailCnt;            /* 0x100003FF */
extern uint8_t  g_bmsCanFrameCnt;   /* 0x2007C162 */
extern uint8_t  g_bmsUseCan;             /* 0x2007C1BE */
extern uint8_t  g_bmsToggled;            /* 0x2007C1BF */
extern uint8_t  g_pylonBattIdx;          /* 0x2007C1BB */
extern uint8_t  g_bmsCapChangePending;          /* 0x10000406 capacity change pending on the internal link */
extern uint8_t  g_sofarFc46Value;   /* 0x2007C0EC */
extern uint16_t g_bmsChgLimitActive;
extern uint16_t g_bmsDischgLimitActive;
extern uint8_t  g_uart0ActivityTimer;   /* 0x2007C188 */
extern uint8_t  g_rs485ActivityTimer;   /* 0x2007C189 */
extern uint16_t g_autoTestTimer;   /* 0x2007C06E */
extern uint8_t  g_autoTestStep;   /* 0x2007C06C */
extern uint8_t  g_key;
extern volatile uint8_t  g_menuSel;
extern uint16_t g_dspChargePowerW;   /* 0x2007C1E2 */
extern uint8_t  g_storageMode;
extern uint8_t  g_remoteTimeoutCnt;      /* 0x2007C1BD */
extern uint8_t  g_productSN[];
extern uint8_t  g_pccCfg[];
extern uint8_t  g_uart0Timeout[];
extern uint8_t  g_task09Seconds;   /* 0x2007C1BC */
extern uint8_t  g_sofarCanClusterCnt;   /* 0x10000421 */
extern uint8_t  g_sofarCanClusterCntLast;   /* 0x10000422 */

extern void     ILink_Hello(void);
extern int      SumWords(uint8_t *p, uint32_t n);
extern void     EnergyStats_RollOver(uint32_t x);   /* 0x52EC4 */
extern uint8_t  Eeprom_CheckMarker(void);
extern void     RtcChip_Read(void);
extern int      ILink_Exchange(void);   /* 0x3EDFC */
extern void     CAN_IRQCmd(void *can, uint32_t arg, uint32_t newState);
extern void     __aeabi_memclr(uint8_t *p, uint32_t n);
extern uint8_t  Modbus_SlaveDispatch2(uint8_t *req, uint8_t *resp);
extern void     Uart3_Send(LPC_UART_TypeDef *uart, uint8_t *buf, uint8_t len);
extern void     BatType_CopyName(void);
extern void     BatSet_SendToDsp(void);
extern void     Bms_SetCurrentLimits(uint16_t chg, uint16_t dischg);
extern void     Pylon_GetAnalog(int idx);
extern void     Pylon_GetChargeMgmt(int idx);
extern int      likely_Pylon_LinkTest(void);
extern void     BmsCan_Reinit(void);
extern uint8_t  InternalLink_SendLocked(uint8_t id, uint8_t *data, uint8_t len);
extern void     likely_EventLog_CheckChange(void);
extern void     SD_Init(void);
extern void     Sd_ReadCsd(void);   /* 0x49230 */
extern void     Uart0_AtPoll(void);   /* 0x4FCB4 */
extern void     WorkMode_Set(uint8_t x);
extern void     Pcc_Process(void);
extern void     EnergyMode_PassiveApply(void);
extern void     Timeout_Tick(uint8_t *p);
#ifndef __CC_ARM
extern void     CE_DailyRestart_Task(void);   /* gcc/port/ce_menu.c */
#endif

/* 0x00039C04 */
void Task09_PeriodicJobs(void)
{
#ifndef __CC_ARM
	/* Community Edition: Sofar's daily restart (DailyRestart_Check, decided in the TIMER3
	 * interrupt) is carried out here, so that the energy counters and Sofar's records are saved
	 * with the EEPROM mutex before the interrupt jumps to the boot loader. Returns at once
	 * without a request; does not return when it has saved (the jump follows). */
	CE_DailyRestart_Task();
#endif
	uint32_t x;         /* stack: rec@sp, x@sp+4 */
	uint8_t  rec[4];
	uint8_t  i;         /* registers r4..r11 in this order */
	uint16_t capSum;
	uint16_t chgSum;
	uint16_t dischgSum;
	uint16_t socMin;
	uint8_t  cnt;
	uint8_t  fails;
	uint8_t  thr;

	fails = 0;
	thr = 60;
	ILink_Hello();
	if (SumWords(maybe_g_energyPending, 8))
	{
		x = g_energyStatsDate;
		EnergyStats_RollOver(x);
	}
	if (g_invStatus.f46_4)
	{
		g_invStatus.f46_4 = Eeprom_CheckMarker();
	}
	if (g_clockBcd == '0')
	{
		RtcChip_Read();
	}
	if (g_sysFlags.wakeTask06 && (g_dspParam39 & 0x80))
	{
		g_sysFlags.wakeTask06 = 0;
		OSSemPost(g_semTask06);
	}

	if (g_modbusNoReply == 0)
	{
		if ((ILink_Exchange() == 0) && (g_canStarted == 0))
		{
			g_canStarted = 1;
			CAN_IRQCmd(LPC_CAN2, 0, 1);       /* CANINT_RIE, ENABLE */
		}
	}
	else
	{
		__aeabi_memclr(g_rs485TxBuf, 150);
		g_rs485ReplyLen = Modbus_SlaveDispatch2(g_rs485RxBuf, g_rs485TxBuf);
		if ((g_rs485ReplyLen != 0xFF) && (g_rs485ReplyLen != 0))
		{
			Uart3_Send((LPC_UART_TypeDef *)LPC_UART3, g_rs485TxBuf, g_rs485ReplyLen);
		}
		g_modbusNoReply = 0;
	}

	if (g_batTypeChangeReq)
	{
		if (g_bms.batteryType != g_batTypeRequested)
		{
			g_batteryTypeSetting = g_batTypeRequested;
			BatType_CopyName();
			BatSet_SendToDsp();
		}
		g_batTypeChangeReq = 0;
	}
	if (g_uart2Ready && g_canStarted)
	{
		g_uart2Ready = 0;
		g_pylonPollStep = 0;
		g_bmsCommLost = 1;
	}

	if (g_canStarted == 0)
	{
		g_bmsFailCnt = 0;
	}
	else if ((g_bms.batteryType == BATTYPE_LG) || (g_bms.batteryType == BATTYPE_ALPHA) || (g_bms.batteryType == BATTYPE_GENERAL) ||
	         (g_bms.batteryType == BATTYPE_AMASS) || (g_bms.batteryType == BATTYPE_DOWELL))
	{
		g_bmsOps.poll();
		if (g_bms.batteryType == BATTYPE_LG)
		{
			thr = 10;
		}
		if (g_bmsCanFrameCnt > 10)
		{
			g_bmsCanFrameCnt = 0;
			CAN_IRQCmd(LPC_CAN2, 0, 1);       /* CANINT_RIE, ENABLE */
		}
		if (g_bmsFailCnt > 10)
		{
			g_sysFlags.bmsCommOk = 0;
			if ((g_invStatus.battVoltage56 + 20 > g_bms.limit06) ||
			    (g_invStatus.battVoltage56 < g_bms.limit0C + 10))
			{
				Bms_SetCurrentLimits(500, 500);
			}
		}
	}
	else if (g_bms.batteryType == BATTYPE_PYLON)
	{
		/* Pylontech: use CAN if something already cleared g_bmsCommLost since the last pass,
		 * otherwise poll the modules over RS485 (UART2). */
		if (g_bmsCommLost == 0)
		{
			g_bmsUseCan = 1;
			g_bmsToggled = 0;
		}
		if (g_bmsUseCan)
		{
			g_bmsOps.poll();
		}
		else
		{
			g_pylonBattIdx = g_pylonPollStep / 2;
			if ((g_pylonPollStep & 1) == 0)
			{
				Pylon_GetAnalog(g_pylonBattIdx);
			}
			else
			{
				Pylon_GetChargeMgmt(g_pylonBattIdx);
			}
			if ((g_pylonPollStep & 1) != 0)
			{
				cnt = 0;
				chgSum = 0;
				dischgSum = 0;
				socMin = 100;
				capSum = 0;
				for (i = 0; i < 4; i++)
				{
					if (g_pylonBatt[i].failCount <= 5)
					{
						cnt++;
						chgSum += g_pylonBatt[i].chgCurLimit;
						dischgSum += g_pylonBatt[i].dischgCurLimit;
						if (g_pylonBatt[i].soc < socMin)
						{
							socMin = g_pylonBatt[i].soc;
						}
						capSum += g_pylonBatt[i].capacityAh;
					}
					else
					{
						g_pylonBatt[i].failCount = 6;
					}
				}
				if (cnt != 0)
				{
					Bms_SetCurrentLimits(chgSum * 10, dischgSum * 10);
					g_invStatus.battSocMin = socMin;
					if ((g_bmsCapChangePending == 0) && (g_bms.capacitySum != capSum))
					{
						g_bms.capacitySum = capSum;
						g_bmsCapChangePending = 1;
					}
				}
			}
			if ((++g_pylonPollStep >= 8) || (g_pylonBatt[0].failCount != 0))
			{
				g_pylonPollStep = 0;
			}
		}
	}
	else if ((g_bms.batteryType == BATTYPE_DEFAULT) && (g_dspParam39 & 0x80) && ((g_sofarFc46Value & 1) == 0))
	{
		if (likely_Pylon_LinkTest() == 0)
		{
			fails++;
		}
		if (g_bmsOps.poll2() == 0)
		{
			fails++;
		}
		g_bmsChgLimitActive = g_bms.maxChgCurrent;
		g_bmsDischgLimitActive = g_bms.maxDischgCurrent;
		if (fails)
		{
			g_bmsCommLost = 1;
		}
		else
		{
			g_bmsCommLost = 0;
		}
		thr = 10;
	}
	else
	{
		g_bmsCommLost = 0;
		g_bmsFailCnt = 0;
		g_invStatus.bmsCommFault = 0;
		g_bmsChgLimitActive = g_bms.maxChgCurrent;
		g_bmsDischgLimitActive = g_bms.maxDischgCurrent;
	}

	if (g_canStarted)
	{
		if (g_bmsCommLost)
		{
			g_bmsFailCnt++;
		}
		else
		{
			g_sysFlags.bmsCommOk = 1;
			g_bmsFailCnt = 0;
		}
		g_bmsCommLost = 1;
		if ((g_bmsFailCnt >= (thr >> 1)) && (g_bmsToggled == 0))
		{
			g_bmsUseCan = (g_bmsUseCan == 0) ? 1 : 0;
			g_bmsToggled = 1;
		}
		else
		{
			g_bmsToggled = 0;
		}
		if (g_bmsFailCnt >= thr)
		{
			g_bmsFailCnt = thr;
			g_sysFlags.bmsCommOk = 0;
			g_invStatus.bmsCommFault = 1;
			BmsCan_Reinit();
		}
		else
		{
			if (((g_bmsFailCnt % 5) == 0) && (g_bmsFailCnt > 0))
			{
				BmsCan_Reinit();
			}
			g_invStatus.bmsCommFault = 0;
		}
		if (g_bmsCapChangePending)
		{
			rec[0] = g_bms.capacitySum >> 8;
			rec[1] = g_bms.capacitySum;
			rec[2] = g_bms.unk0A >> 8;
			rec[3] = g_bms.unk0A;
			if (InternalLink_SendLocked(6, rec, 4) == 0)
			{
				g_bmsCapChangePending = 0;
			}
			__nop();
		}
	}

	likely_EventLog_CheckChange();
	if (++g_stateFlags.cnt13 >= 10)
	{
		g_stateFlags.cnt13 = 0;
		if (g_invStatus.f46_7)
		{
			SD_Init();
		}
		Sd_ReadCsd();
	}
	if (++g_stateFlags.cnt14 >= 4)
	{
		g_stateFlags.cnt14 = 0;
		Uart0_AtPoll();
	}
	if (g_stateFlags.cnt18 != 0)
	{
		g_stateFlags.cnt18--;
		if (g_stateFlags.cnt18 == 0)
		{
			LPC_GPIO2->FIOCLR |= 0x200;
		}
	}
	if (g_uart0ActivityTimer > 0)
	{
		g_uart0ActivityTimer--;
	}
	if (g_rs485ActivityTimer > 0)
	{
		g_rs485ActivityTimer--;
	}
	if (g_autoTestTimer != 0)
	{
		g_autoTestTimer--;
		if (g_autoTestTimer == 0)
		{
			if (g_autoTestStep == 0x14)
			{
				if (g_stateFlags.f7_1 == 0)
				{
					g_key = KEY_DOWN;
					g_menuSel = 1;
					g_menu.fn30();
				}
				else
				{
					g_menu.fnA4();
					g_key = KEY_BACK;
					OSSemPost(g_semTask06);
				}
			}
			else
			{
				g_menu.fn28();
			}
		}
	}
	if (g_stateFlags.autotest)
	{
		g_sysFlags.cmdBlocked = 1;
		g_sysFlags.dischargeBlocked = 1;
		g_dspChargePowerW = 0x50;
	}

	/* Passive mode remote-control timeout (passive command 0x104). */
	if (g_storageMode == WORKMODE_PASSIVE)
	{
		if ((g_passive.remoteAlive == 1) || (g_passive.cmd104Value == 0xFFFF))
		{
			g_passive.remoteAlive = 0;
			g_remoteTimeoutCnt = 0;
		}
		else
		{
			g_remoteTimeoutCnt++;
			if (g_passive.cmd104Value <= g_remoteTimeoutCnt)
			{
				if (g_productSN[3] == 'F')
				{
					WorkMode_Set(g_passive.unk00);
				}
				else
				{
					g_passive.mode = PASSIVE_MODE_STANDBY;
				}
				g_remoteTimeoutCnt = g_passive.cmd104Value;
			}
		}
	}

	if ((g_pccCfg[0] & 1) || (g_pccCfg[0x0D] == 1))
	{
		Pcc_Process();
	}
	EnergyMode_PassiveApply();
	Timeout_Tick(g_uart0Timeout);
	if (g_task09Seconds < 30)
	{
		g_task09Seconds++;
	}
	else
	{
		g_sofarCanClusterCntLast = g_sofarCanClusterCnt;
		g_sofarCanClusterCnt = 0;
		g_task09Seconds = 0;
	}
}
