/* 0x34AE4 - read one holding register of the extended map (0x1200.., 0x1400.., 0x1600) into *val;
 * 2 = illegal data address. Counterpart of Modbus_WriteHoldingReg. */
#include <stdint.h>
#include "me3k/ce.h"
#include "me3k/energy.h"
#include "me3k/modbus.h"
#include "me3k/ui.h"
#include "me3k/battery.h"
#include "me3k/events.h"
#include "me3k/lcd.h"

#define u8  uint8_t
#define u16 uint16_t

extern struct { u16 a; u16 pad; u16 b; } g_forceChargeTimeEe;   /* 0x2007C26E */

u8 Modbus_ReadHoldingReg(u16 *val, u16 reg)
{
	u8 r = 0;

	switch (reg) {
	case 0x1200:
		*val = g_storageMode;
		break;
	case 0x1201:
		*val = maybe_TimingCfg_GetValue(0);
		break;
	case 0x1202:
		*val = maybe_TimingCfg_GetValue(1);
		break;
	case 0x1203:
		*val = maybe_TimingCfg_GetValue(3);
		break;
	case 0x1204:
		*val = maybe_TimingCfg_GetValue(4);
		break;
	case 0x1205:
		*val = maybe_TimingCfg_GetValue(2);
		break;
	case 0x1206:
		*val = maybe_TimingCfg_GetValue(5);
		break;
	case 0x1207:
		*val = TouEdit_FieldToReg(0);
		break;
	case 0x1208:
		*val = TouEdit_FieldToReg(2);
		break;
	case 0x1209:
		*val = TouEdit_FieldToReg(3);
		break;
	case 0x120A:
		*val = TouEdit_FieldToReg(4);
		break;
	case 0x120B:
		*val = TouEdit_FieldToReg(5);
		break;
	case 0x120C:
		*val = TouEdit_FieldToReg(6);
		break;
	case 0x120D:
		*val = TouEdit_FieldToReg(7);
		break;
	case 0x120E:
		*val = TouEdit_FieldToReg(8);
		break;
	case 0x120F:
		*val = TouEdit_FieldToReg(1);
		break;
	case 0x1219:
		*val = g_passive.sp106 >> 16;
		break;
	case 0x121A:
		*val = g_passive.sp106;
		break;
	case 0x121B:
		*val = g_passive.sp108 >> 16;
		break;
	case 0x121C:
		*val = g_passive.sp108;
		break;
	case 0x121D:
		*val = g_passive.sp10A >> 16;
		break;
	case 0x121E:
		*val = g_passive.sp10A;
		break;
	case 0x121F:
		*val = g_passive.sp10C >> 16;
		break;
	case 0x1220:
		*val = g_passive.sp10C;
		break;
	case 0x1221:
		*val = g_passive.sp10E >> 16;
		break;
	case 0x1222:
		*val = g_passive.sp10E;
		break;
	case 0x1223:
		*val = g_passive.sp110 >> 16;
		break;
	case 0x1224:
		*val = g_passive.sp110;
		break;
	case 0x1225:
		*val = g_passive.sp112 >> 16;
		break;
	case 0x1226:
		*val = g_passive.sp112;
		break;
	case 0x1227:
		*val = g_passive.sp114 >> 16;
		break;
	case 0x1228:
		*val = g_passive.sp114;
		break;
	case 0x1229:
		*val = g_passive.sp116 >> 16;
		break;
	case 0x122A:
		*val = g_passive.sp116;
		break;
	case 0x122B:
		*val = (uint32_t)g_passive.sp118 >> 16;
		break;
	case 0x122C:
		*val = (uint32_t)g_passive.sp118;
		break;
	case 0x122D:
		*val = (uint32_t)g_passive.sp11A >> 16;
		break;
	case 0x122E:
		*val = (uint32_t)g_passive.sp11A;
		break;
	case 0x122F:
		*val = g_passive.ctrlState;
		break;
	case 0x1240:
		*val = g_epsMode;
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
		*val = g_logicIf;
		break;
	case 0x1247:
		*val = g_ctDirection;
		break;
	case 0x1248:
		*val = g_ctCalib;
		break;
	case 0x1250:
	case 0x1251:
	case 0x1252:
	case 0x1253:
	case 0x1254:
	case 0x1255:
	case 0x1256:
	case 0x1257:
		*val = g_energyCalib[(reg - 0x1200) - 0x50];
		break;
	case 0x1261:
		*val = g_forceChargeEn;
		break;
	case 0x1262:
		*val = g_forceChargeTimeEe.a;
		break;
	case 0x1263:
		*val = g_forceChargeTimeEe.b;
		break;
	case 0x1264:
		*val = g_lcdPanelType;
		break;
	case 0x1400:
	case 0x1401:
		*val = g_mbInfoRegs[0x56];
		break;
	case 0x1402:
		*val = g_bmsDischgLimitActive;
		break;
	case 0x1403:
		*val = g_bmsChgLimitActive;
		break;
	case 0x1600:
		break;
	default:
		r = CE_ReadHoldingReg(val, reg);   /* Community Edition registers (uptime), else 2 */
		break;
	}
	return r;
}
