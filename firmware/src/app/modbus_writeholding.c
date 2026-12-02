/* 0x35FE8 - write one holding register of the extended map (FC 0x06 / 0x10): 0 ok, 2 illegal
 * address (also: the low half of a 32-bit passive set-point without its high half just
 * before), 3 illegal value, 4 DSP refused, 7 locked (0x1200..0x1210 while g_sysFlags +3 bit 0),
 * 8 bad value. Counterpart of Modbus_ReadHoldingReg. */
#include <stdint.h>
#include "me3k_enums.h"

#define u8  uint8_t
#define u16 uint16_t
#define u32 uint32_t

typedef struct { u16 cmd; u16 val; } DspCmd_t;
extern struct { DspCmd_t e[20]; u8 count; } g_dspCmdQueue;
#define QUEUE_PUSH(q, x) \
	do { \
		(q).e[(q).count] = (x); \
		if ((q).count < 19) \
			(q).count++; \
	} while (0)

extern struct { u8 b0, b1; struct { u8 f0 : 3; u8 countryValid : 1; u8 f4 : 4; } b2; struct { u8 locked : 1; u8 f1 : 7; } b3; } g_sysFlags;
extern u16 g_mbLastWriteReg;
extern u8 g_epsMode, g_logicIf, g_ctDirection, g_forceChargeEn;
extern int16_t g_ctCalib;
extern u8 g_energyCalib[8];
extern struct { u16 a; u16 pad; u16 b; } g_forceChargeTimeEe;   /* 0x2007C26E */
extern struct { u8 mode; u8 pad[3]; u32 value; } g_fwUpdateReq;   /* 0x2007E154 */
extern u8 g_fwUpdatePending;   /* 0x2007E15C */
extern u8 WorkMode_Allowed(u8 mode);   /* 0x1BD48 */
extern u8 TouEdit_SplitValue(u8 f, u16 v);   /* declared u16 here: no sxth at the calls */
extern u8 TouEdit_WriteReg(u8 idx, u16 v);
extern uint8_t Sofar_ExecPassiveCmd(uint16_t cmd, int16_t value, uint8_t src);
extern u8 BatType_Set(u16 t);
extern u8 BatSet_SendToDsp(void);
extern u8 ILink_Req80Locked(u8 *data);   /* 0x23F50 */
extern void EpsMode_Save(void), LogicIf_Save(void), CtDirection_Save(void), CtCalib_Save(void);
extern void EnergyCalib_Save(void), ForceChargeEn_Save(void), CountryValid_Save(void);

u8 Modbus_WriteHoldingReg(u16 reg, u16 val)
{
	DspCmd_t cmd;
	u32 t;
	u8 r = 0;

	if (reg >= 0x1200 && reg <= 0x1210 && g_sysFlags.b3.locked)
		return 7;
	switch (reg) {
	case 0x1042:
		if (val == 0x55 || val == 0x66) {
			t = (u8)val;
			ILink_Req80Locked((u8 *)&t);
		} else {
			r = 3;
		}
		break;
	case 0x1200:
		if (WorkMode_Allowed((u8)val)) {
			r = 3;
		} else {
			cmd.cmd = reg;
			cmd.val = val;
			QUEUE_PUSH(g_dspCmdQueue, cmd);
		}
		break;
	case 0x1201:
		if (TouEdit_SplitValue(0, val))
			r = 3;
		break;
	case 0x1202:
		if (TouEdit_SplitValue(1, val))
			r = 3;
		break;
	case 0x1203:
		if (TouEdit_SplitValue(3, val))
			r = 3;
		break;
	case 0x1204:
		if (TouEdit_SplitValue(4, val))
			r = 3;
		break;
	case 0x1205:
		if (TouEdit_SplitValue(2, val))
			r = 3;
		break;
	case 0x1206:
		if (TouEdit_SplitValue(5, val))
			r = 3;
		break;
	case 0x1207:
		if (TouEdit_WriteReg(0, val))
			r = 3;
		break;
	case 0x1208:
		if (TouEdit_WriteReg(2, val))
			r = 3;
		break;
	case 0x1209:
		if (TouEdit_WriteReg(3, val))
			r = 3;
		break;
	case 0x120A:
		if (TouEdit_WriteReg(4, val))
			r = 3;
		break;
	case 0x120B:
		if (TouEdit_WriteReg(5, val))
			r = 3;
		break;
	case 0x120C:
		if (TouEdit_WriteReg(6, val))
			r = 3;
		break;
	case 0x120D:
		if (TouEdit_WriteReg(7, val))
			r = 3;
		break;
	case 0x120E:
		if (TouEdit_WriteReg(8, val))
			r = 3;
		break;
	case 0x120F:
		if (TouEdit_WriteReg(1, val))
			r = 3;
		break;
	case 0x1211:
		r = Sofar_ExecPassiveCmd(SOFAR_FN_HEARTBEAT, (int16_t)val, 1);
		break;
	case 0x1212:
		r = Sofar_ExecPassiveCmd(SOFAR_FN_STANDBY, (int16_t)val, 1);
		break;
	case 0x1213:
		r = Sofar_ExecPassiveCmd(SOFAR_FN_DISCHARGE, (int16_t)val, 1);
		break;
	case 0x1214:
		r = Sofar_ExecPassiveCmd(SOFAR_FN_CHARGE, (int16_t)val, 1);
		break;
	case 0x1215:
		r = Sofar_ExecPassiveCmd(SOFAR_FN_AUTO, (int16_t)val, 1);
		break;
	case 0x1216:
		r = Sofar_ExecPassiveCmd(SOFAR_FN_REMOTE_TIMEOUT, (int16_t)val, 1);
		break;
	case 0x1218:
		if (BatType_Set(val))
			r = 3;
		else if (BatSet_SendToDsp())
			r = 4;
		break;
	case 0x1219:
		r = Sofar_ExecPassiveCmd(SOFAR_FN_BAND_OFFSET_HI, (int16_t)val, 1);
		break;
	case 0x121A:
		if (reg - 1 != g_mbLastWriteReg)
			r = 2;
		else
			r = Sofar_ExecPassiveCmd(SOFAR_FN_BAND_OFFSET_LO, (int16_t)val, 1);
		break;
	case 0x121B:
		r = Sofar_ExecPassiveCmd(SOFAR_FN_BAND_MIN_HI, (int16_t)val, 1);
		break;
	case 0x121C:
		if (reg - 1 != g_mbLastWriteReg)
			r = 2;
		else
			r = Sofar_ExecPassiveCmd(SOFAR_FN_BAND_MIN_LO, (int16_t)val, 1);
		break;
	case 0x121D:
		r = Sofar_ExecPassiveCmd(SOFAR_FN_BAND_MAX_HI, (int16_t)val, 1);
		break;
	case 0x121E:
		if (reg - 1 != g_mbLastWriteReg)
			r = 2;
		else
			r = Sofar_ExecPassiveCmd(SOFAR_FN_BAND_MAX_LO, (int16_t)val, 1);
		break;
	case 0x121F:
		r = Sofar_ExecPassiveCmd(SOFAR_FN_BEFORE_OFFSET_HI, (int16_t)val, 1);
		break;
	case 0x1220:
		if (reg - 1 != g_mbLastWriteReg)
			r = 2;
		else
			r = Sofar_ExecPassiveCmd(SOFAR_FN_BEFORE_OFFSET_LO, (int16_t)val, 1);
		break;
	case 0x1221:
		r = Sofar_ExecPassiveCmd(SOFAR_FN_BEFORE_MIN_HI, (int16_t)val, 1);
		break;
	case 0x1222:
		if (reg - 1 != g_mbLastWriteReg)
			r = 2;
		else
			r = Sofar_ExecPassiveCmd(SOFAR_FN_BEFORE_MIN_LO, (int16_t)val, 1);
		break;
	case 0x1223:
		r = Sofar_ExecPassiveCmd(SOFAR_FN_BEFORE_MAX_HI, (int16_t)val, 1);
		break;
	case 0x1224:
		if (reg - 1 != g_mbLastWriteReg)
			r = 2;
		else
			r = Sofar_ExecPassiveCmd(SOFAR_FN_BEFORE_MAX_LO, (int16_t)val, 1);
		break;
	case 0x1225:
		r = Sofar_ExecPassiveCmd(SOFAR_FN_DURING_OFFSET_HI, (int16_t)val, 1);
		break;
	case 0x1226:
		if (reg - 1 != g_mbLastWriteReg)
			r = 2;
		else
			r = Sofar_ExecPassiveCmd(SOFAR_FN_DURING_OFFSET_LO, (int16_t)val, 1);
		break;
	case 0x1227:
		r = Sofar_ExecPassiveCmd(SOFAR_FN_DURING_MIN_HI, (int16_t)val, 1);
		break;
	case 0x1228:
		if (reg - 1 != g_mbLastWriteReg)
			r = 2;
		else
			r = Sofar_ExecPassiveCmd(SOFAR_FN_DURING_MIN_LO, (int16_t)val, 1);
		break;
	case 0x1229:
		r = Sofar_ExecPassiveCmd(SOFAR_FN_DURING_MAX_HI, (int16_t)val, 1);
		break;
	case 0x122A:
		if (reg - 1 != g_mbLastWriteReg)
			r = 2;
		else
			r = Sofar_ExecPassiveCmd(SOFAR_FN_DURING_MAX_LO, (int16_t)val, 1);
		break;
	case 0x122B:
		r = Sofar_ExecPassiveCmd(SOFAR_FN_WINDOW_START_HI, (int16_t)val, 1);
		break;
	case 0x122C:
		if (reg - 1 != g_mbLastWriteReg)
			r = 2;
		else
			r = Sofar_ExecPassiveCmd(SOFAR_FN_WINDOW_START_LO, (int16_t)val, 1);
		break;
	case 0x122D:
		r = Sofar_ExecPassiveCmd(SOFAR_FN_WINDOW_LENGTH_HI, (int16_t)val, 1);
		break;
	case 0x122E:
		if (reg - 1 != g_mbLastWriteReg)
			r = 2;
		else
			r = Sofar_ExecPassiveCmd(SOFAR_FN_WINDOW_LENGTH_LO, (int16_t)val, 1);
		break;
	case 0x122F:
		r = Sofar_ExecPassiveCmd(SOFAR_FN_CTRL_STATE, (int16_t)val, 1);
		break;
	case 0x1240:
		if (val == 0x55 || val == 0xAA) {
			g_epsMode = val;
			EpsMode_Save();
		} else {
			r = 3;
		}
		break;
	case 0x1241:
		break;
	case 0x1242:
		break;
	case 0x1243:
		break;
	case 0x1244:
		break;
	case 0x1245:
		break;
	case 0x1246:
		if (val == 0x55 || val == 0xAA) {
			g_logicIf = val;
			LogicIf_Save();
		} else {
			r = 3;
		}
		break;
	case 0x1247:
		if (val == 0 || val == 1) {
			g_ctDirection = val;
			CtDirection_Save();
		} else {
			r = 3;
		}
		break;
	case 0x1248:
		if ((int16_t)val <= 300 && (int16_t)val >= -300) {
			g_ctCalib = (int16_t)val;
			CtCalib_Save();
		} else {
			r = 3;
		}
		break;
	case 0x1250:
	case 0x1251:
	case 0x1252:
	case 0x1253:
	case 0x1254:
	case 0x1255:
	case 0x1256:
	case 0x1257:
		if (val >= 50 && val <= 150) {
			g_energyCalib[(reg - 0x1200) - 0x50] = val;
			EnergyCalib_Save();
		} else {
			r = 3;
		}
		break;
	case 0x1261:
		if (val == 0x55 || val == 0xAA) {
			g_forceChargeEn = val;
			ForceChargeEn_Save();
		} else {
			r = 3;
		}
		break;
	case 0x1262:
		if ((val >> 8) > 23 || (u8)val > 59)
			r = 3;
		else
			g_forceChargeTimeEe.a = val;
		break;
	case 0x1263:
		if ((val >> 8) > 23 || (u8)val > 59)
			r = 3;
		else
			g_forceChargeTimeEe.b = val;
		break;
	case 0x1600:
		cmd.cmd = reg;
		cmd.val = val;
		QUEUE_PUSH(g_dspCmdQueue, cmd);
		break;
	case 0x1601: {
		int16_t v = val;
		if (v > 1450 || v < -1450) {
			r = 3;
		} else {
			cmd.cmd = reg;
			cmd.val = val;
			QUEUE_PUSH(g_dspCmdQueue, cmd);
		}
		break;
	}
	case 0x1F00:
		if (val != 0) {
			r = 3;
		} else {
			g_sysFlags.b2.countryValid = 0;
			CountryValid_Save();
		}
		break;
	case 0x438:
		if (val != 1 && val != 2 && val != 3)
			r = 7;
		else
			g_fwUpdateReq.mode = val;
		break;
	case 0x439:
		if (reg - 1 != g_mbLastWriteReg) {
			r = 2;
		} else if (val != 0x60 && val != 0) {
			r = 8;
		} else {
			g_fwUpdateReq.value = 100 * val;
			g_fwUpdatePending = 1;
		}
		break;
	default:
		r = 2;
		break;
	}
	if (r)
		g_mbLastWriteReg = 0xFFFF;
	else
		g_mbLastWriteReg = reg;
	return r;
}
