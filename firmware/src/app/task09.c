/* Sofar application code: Task09's periodic worker (BMS polling and supervision, deferred Modbus
 * handling, assorted counters). See docs/pylontech.md and docs/architecture.md.
 * Many globals are not identified yet and keep their address as name.
 * CE_MODIFIED (whole file): the original's __nop() fillers are left out (one cycle each, no timing role). */
#include "LPC17xx.h"
#include <stdint.h>
#include "me3k_enums.h"
#include "me3k/battery.h"
#include "me3k/ce.h"
#include "me3k/clock.h"
#include "me3k/dsplink.h"
#include "me3k/eeprom.h"
#include "me3k/energy.h"
#include "me3k/events.h"
#include "me3k/modbus.h"
#include "me3k/system.h"
#include "me3k/util.h"
#include "me3k/autotest.h"
#include "me3k/ui.h"
#include "me3k/state_flags.h"
#include "me3k/sys_flags.h"
#include "me3k/inv_status.h"
#include "me3k/bms.h"
#include "me3k/settings.h"
#include "me3k/os.h"
#include "me3k/hw.h"
#include "menu.h"

/* 0x00039C04 */
void Task09_PeriodicJobs(void)
{
	/* CE_MODIFIED: Sofar's daily restart (DailyRestart_Check, decided in the TIMER3
	 * interrupt) is carried out here, so that the energy counters and Sofar's records are saved
	 * with the EEPROM mutex before the interrupt jumps to the boot loader. Returns at once
	 * without a request; does not return when the interrupt jumps. */
	CE_DailyRestart_Task();
	CE_UpdMark_Step();   /* CE_MODIFIED: ends an update once the firmware has run for 45 s (gcc/port/ce_menu.c) */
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
	uint8_t  noReply;                      /* CE_MODIFIED: see the DSP exchange below */
	static uint8_t s_exchangeSkipped;      /* CE_MODIFIED: the last pass had no DSP exchange */

	fails = 0;
	thr = 60;
	ILink_Hello();
	if (SumWords(g_dspEnergyAtHello, 8))
	{
		x = g_energyStatsDate;
		EnergyStats_RollOver(x);
	}
	if (g_invStatus.armFaults.eepromFault)
	{
		g_invStatus.armFaults.eepromFault = Eeprom_CheckMarker();
	}
	if (g_clockBcd.sec == 0x30)
	{
		RtcChip_Read();
	}
	if (g_sysFlags.b2.inWizard && (g_dspParam39.b[0] & DSPPARAM39_TEST_MODE))
	{
		SYSF_B2_SET(SYSF_B2_IN_WIZARD, 0);   /* CE_MODIFIED: locked */
		OSSemPost(g_semTask06);
	}

	CE_RunOnce_Step();   /* CE_MODIFIED: Run Once, the end of a run (gcc/port/ce_menu.c) */
	CE_Task09_Step();   /* CE_MODIFIED: Soft charge (the top of a Pylontech charge by the highest cell), the CE log lines (gcc/port/ce_menu.c) */
	/* CE_MODIFIED: never two passes in a row without the exchange. The original does one or the other: a client
	 * that sends the next deferred request right after each reply stopped the exchange, and with it the battery's
	 * limits and the protections, for as long as it went on. */
	noReply = g_modbusNoReply;
	if (noReply == 0 || s_exchangeSkipped)
	{
		if ((ILink_Exchange() == 0) && (g_canStarted == 0))
		{
			g_canStarted = 1;
			CAN_IRQCmd(LPC_CAN2, CANDRV_INT_RX, 1);
		}
		s_exchangeSkipped = 0;
	}
	else
	{
		s_exchangeSkipped = 1;
	}
	if (noReply)
	{
		/* CE_MODIFIED: on a copy of the request (gcc/port/ce_rs485.c); original: the dispatch, the reply
		 * and its length in Task07's own buffers, which the next request could change meanwhile */
		CE_Rs485_Deferred();
	}

	if (g_batTypeChangeReq)
	{
		if (g_bms.type != g_batTypeRequested)
		{
			g_batteryTypeSetting.type = g_batTypeRequested;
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
	else if ((g_bms.type == BATTYPE_LG) || (g_bms.type == BATTYPE_ALPHA) || (g_bms.type == BATTYPE_GENERAL) ||
	         (g_bms.type == BATTYPE_AMASS) || (g_bms.type == BATTYPE_DOWELL))
	{
		g_bmsOps.poll();
		if (g_bms.type == BATTYPE_LG)
		{
			thr = 10;
		}
		if (g_bmsCanFrameCnt > BMS_CAN_MAX_FRAMES)
		{
			g_bmsCanFrameCnt = 0;
			CAN_IRQCmd(LPC_CAN2, CANDRV_INT_RX, 1);
		}
		if (g_bmsFailCnt > 10)
		{
			SYSF_B1_SET(SYSF_B1_BMS_COMM_OK, 0);   /* CE_MODIFIED: locked */
			if ((g_invStatus.battV + 20 > g_bms.maxChargeV) ||
			    (g_invStatus.battV < g_bms.minDischargeV + 10))
			{
				Bms_SetCurrentLimits(500, 500);
			}
		}
	}
	else if (g_bms.type == BATTYPE_PYLON)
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
					g_invStatus.soc = socMin;
					if ((g_bmsCapChangePending == 0) && (g_bms.capacity != capSum))
					{
						g_bms.capacity = capSum;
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
	else if ((g_bms.type == BATTYPE_DEFAULT) && (g_dspParam39.b[0] & DSPPARAM39_TEST_MODE) && ((g_sofarFc46Value & 1) == 0))
	{
		if (Pylon_LinkTest() == 0)
		{
			fails++;
		}
		if (g_bmsOps.poll2() == 0)
		{
			fails++;
		}
		g_bmsChgLimitActive = g_bms.maxChargeA;
		g_bmsDischgLimitActive = g_bms.maxDischargeA;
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
		g_invStatus.armFaults.bmsCommFault = 0;
		g_bmsChgLimitActive = g_bms.maxChargeA;
		g_bmsDischgLimitActive = g_bms.maxDischargeA;
	}

	if (g_canStarted)
	{
		if (g_bmsCommLost)
		{
			g_bmsFailCnt++;
		}
		else
		{
			SYSF_B1_SET(SYSF_B1_BMS_COMM_OK, 1);   /* CE_MODIFIED: locked */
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
			SYSF_B1_SET(SYSF_B1_BMS_COMM_OK, 0);   /* CE_MODIFIED: locked */
			g_invStatus.armFaults.bmsCommFault = 1;
			BmsCan_Reinit();
		}
		else
		{
			if (((g_bmsFailCnt % 5) == 0) && (g_bmsFailCnt > 0))
			{
				BmsCan_Reinit();
			}
			g_invStatus.armFaults.bmsCommFault = 0;
		}
		if (g_bmsCapChangePending)
		{
			rec[0] = g_bms.capacity >> 8;
			rec[1] = g_bms.capacity;
			rec[2] = g_bms.overVProt >> 8;
			rec[3] = g_bms.overVProt;
			if (InternalLink_SendLocked(DSPVARS_BATTERY, rec, 4) == 0)
			{
				g_bmsCapChangePending = 0;
			}
		}
	}

	EventLog_CheckChange();
	if (++g_stateFlags.cnt13 >= 10 && !CE_Card_Taken())   /* CE_MODIFIED: not while an update has the card (original: no such test) */
	{
		g_stateFlags.cnt13 = 0;
		if (g_invStatus.armFaults.sdFault)
		{
			SD_Init();
		}
		Sd_ReadCsd();
	}
	if (++g_stateFlags.atPollDiv >= 4)
	{
		g_stateFlags.atPollDiv = 0;
		Uart0_AtPoll();
	}
	if (g_stateFlags.cnt18 != 0)
	{
		g_stateFlags.cnt18--;
		if (g_stateFlags.cnt18 == 0)
		{
			LPC_GPIO2->FIOCLR = 0x200;   /* CE_MODIFIED: plain store, was |= (see Uart3_Send) */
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
			if (g_autoTestStep == AUTOTEST_81UNDER_S2B_DONE)
			{
				if (g_stateFlags.b7.f1 == 0)
				{
					g_key = KEY_DOWN;
					g_menuSel = 1;
					g_menu[2].up();
				}
				else
				{
					g_menu[8].back();
					g_key = KEY_BACK;
					OSSemPost(g_semTask06);
				}
			}
			else
			{
				g_menu[2].ok();
			}
		}
	}
	if (g_stateFlags.b6.autotest)
	{
		SysFlags_B2Write(SYSF_B2_ENERGY_BITS, SYSF_B2_ENERGY_BITS);   /* CE_MODIFIED: locked */
		g_dspChargePowerW = 0x50;
	}

	/* Passive mode remote-control timeout (passive command 0x104). */
	if (g_storageMode == WORKMODE_PASSIVE)
	{
		if ((g_passive.remoteAlive == 1) || (g_passive.cmd104Value == PASSIVE_TIMEOUT_NEVER))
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

	if ((g_pccCfg.flags.byte & PCCFL_LIMIT_ON) || (g_pccCfg.changed == 1))
	{
		Pcc_Process();
	}
	EnergyMode_PassiveApply();
	Timeout_Tick(&g_uart0Timeout);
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
