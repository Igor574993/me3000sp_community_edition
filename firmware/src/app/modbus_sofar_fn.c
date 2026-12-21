/* Sofar application code: Sofar-specific Modbus function handlers (0x36800..0x37240 region).
 * Each handler takes the received frame and a response buffer and returns the response length
 * (0 = no reply). Requests to MODBUS_ADDR_SOFAR (0x88) get no reply; when g_oemTrina == 1 the request
 * is echoed back unchanged (8 bytes).
 * Matching notes: the CRC local is 'unsigned int' (crc >> 8 is LSR, not ASR).
 * CE_MODIFIED (whole file): the original's __nop() fillers are left out (one cycle each, no timing role). */
#include <stdint.h>
#include "me3k_enums.h"
#include "me3k/ce.h"
#include "me3k/dsplink.h"
#include "me3k/energy.h"
#include "me3k/modbus.h"
#include "me3k/util.h"
#include "me3k/ui.h"
#include "me3k/state_flags.h"
#include "me3k/sys_flags.h"
#include "me3k/inv_status.h"



/* 0x00036C50 - FC 0x42 "passive mode": frame = addr 42 CMDhi CMDlo VALhi VALlo CRC CRC.
 * Reply: addr 42 02 <reasons> <result> CRC CRC (7 bytes); the values are named in
 * include/me3k_enums.h (SOFAR_LO_BYTE_*, SOFAR_BUSY_HI_BYTE_REASON_*). Used by Sofar2mqtt for
 * standby (0x0100), discharge (0x0101), charge (0x0102), auto (0x0103). */
uint8_t Sofar_Fn42_PassiveCmd(uint8_t *req, uint8_t *resp)
{
	uint8_t status = 0;
	uint8_t len;
	uint16_t cmd;
	unsigned int crc;
	int16_t val;

	if (Modbus_CrcMismatch(req, MB_HEAD_LEN))
	{
		status = SOFAR_LO_BYTE_CRC_FAIL;
	}
	else
	{
		cmd = req[2];
		cmd <<= 8;
		cmd |= req[3];
		val = req[4];
		val <<= 8;
		val |= req[5];
		status = Sofar_ExecPassiveCmd(cmd, val, 0);
	}
	if (req[0] == MODBUS_ADDR_SOFAR)          /* carried out, not answered */
	{
		return 0;
	}
	MemCopy16(resp, req, MB_REQ_LEN);
	if (g_oemTrina == 1)
	{
		return MB_REQ_LEN;
	}
	resp[2] = 2;
	resp[3] = (g_invStatus.alerts.byte >> 4) | CE_PassiveReasonBits();   /* CE_MODIFIED: the DSPs' reasons (original) and the Community Edition's holds of the mode's direction */
	resp[4] = status;
	len = 7;
	crc = Modbus_CRC16(resp, len - 2);
	resp[5] = crc >> 8;
	resp[6] = crc;
	return len;
}

/* 0x00036998 - FC 0x49 heartbeat: frame = addr 49 22 01 22 02 CRC CRC (Sofar2mqtt sends this
 * every 9 s). Executes command 0x2201 (accepted in any state). Reply as for FC 0x42. */
uint8_t Sofar_Fn49_Heartbeat(uint8_t *req, uint8_t *resp)
{
	uint8_t status = 0;
	unsigned int crc;
	uint16_t cmd;
	uint16_t val;

	if (Modbus_CrcMismatch(req, MB_HEAD_LEN))
	{
		status = SOFAR_LO_BYTE_CRC_FAIL;
	}
	else
	{
		cmd = (req[2] << 8) | req[3];
		val = (req[4] << 8) | req[5];
		status = Sofar_ExecPassiveCmd(cmd, val, 0);
	}
	if (req[0] == MODBUS_ADDR_SOFAR)          /* carried out, not answered */
	{
		return 0;
	}
	MemCopy16(resp, req, MB_REQ_LEN);
	if (g_oemTrina == 1)
	{
		return MB_REQ_LEN;
	}
	resp[2] = 2;
	resp[3] = (g_invStatus.alerts.byte >> 4) | CE_PassiveReasonBits();   /* CE_MODIFIED: the DSPs' reasons (original) and the Community Edition's holds of the mode's direction */
	resp[4] = status;
	crc = Modbus_CRC16(resp, 5);
	resp[5] = crc >> 8;
	resp[6] = crc;
	return 7;
}


/* 0x3491C - command: set g_stateFlags.b4 bit 1, echo the request */
uint8_t Sofar_Fn34_ClearEvents(uint8_t *req, uint8_t *resp)
{
	uint8_t n;
	if (Modbus_CrcMismatch(req, MB_HEAD_LEN))
		return 0;
	SF_SET(b4, clrEvents, 1);   /* CE_MODIFIED: SF_SET */
	n = MB_REQ_LEN;
	MemCopy16(resp, req, n);
	return n;
}

/* 0x34954 - command: set g_sysFlags.b1.dspNewDay and g_stateFlags.b4.clrProd, echo the request */
uint8_t Sofar_Fn33_ClearProduction(uint8_t *req, uint8_t *resp)
{
	uint8_t n;
	if (Modbus_CrcMismatch(req, MB_HEAD_LEN))
		return 0;
	SYSF_B1_SET(SYSF_B1_DSP_NEW_DAY, 1);   /* CE_MODIFIED: locked */
	SF_SET(b4, clrProd, 1);   /* CE_MODIFIED: SF_SET */
	n = MB_REQ_LEN;
	MemCopy16(resp, req, n);
	return n;
}

/* 0x3499C - command: reset the energy counters (copies the totals into the saved bases), echo */
uint8_t Sofar_Fn31_ClearEnergy(uint8_t *req, uint8_t *resp)
{
	int r;
	uint8_t n;
	if (Modbus_CrcMismatch(req, MB_HEAD_LEN))
		return 0;
	r = ILink_ClearEnergyLocked();
	if (r)
		return 0;
	SF_SET(b0, clrToday, 1);   /* CE_MODIFIED: SF_SET */
	SYSF_B1_SET(SYSF_B1_DSP_NEW_DAY, 1);   /* CE_MODIFIED: locked */
	ILink_Exchange();
	g_pvEnergyTotalBase = g_pvEnergyTotal;
	PvEnergyTotalBase_Save();
	g_energyTotalBBase = g_energyTotalB;
	EnergyTotalBBase_Save();
	g_energyTotalCBase = g_energyTotalC;
	EnergyTotalCBase_Save();
	n = MB_REQ_LEN;
	MemCopy16(resp, req, n);
	return n;
}
/* 0x35E80 - command: set g_sysFlags.b1.dspNewDay and g_stateFlags.b0.clrAll, echo */
uint8_t Sofar_Fn30_ClearAll(uint8_t *req, uint8_t *resp)
{
	uint8_t n;
	if (Modbus_CrcMismatch(req, MB_HEAD_LEN))
		return 0;
	SYSF_B1_SET(SYSF_B1_DSP_NEW_DAY, 1);   /* CE_MODIFIED: locked */
	SF_SET(b0, clrAll, 1);   /* CE_MODIFIED: SF_SET */
	n = MB_REQ_LEN;
	MemCopy16(resp, req, n);
	return n;
}


/* 0x35EC8 - command ILink_CountryDefaultsLocked, echo on success */
uint8_t Sofar_Fn32_CountryDefaults(uint8_t *req, uint8_t *resp)
{
	int r;
	uint8_t n;
	if (Modbus_CrcMismatch(req, MB_HEAD_LEN))
		return 0;
	r = ILink_CountryDefaultsLocked();
	if (r)
		return 0;
	n = MB_REQ_LEN;
	MemCopy16(resp, req, n);
	return n;
}