/* 0x3AE14 - BMS CAN receive for the Sofar cluster protocol: with g_batCanReqId == 0x605 the
 * frames 0x670..0x6D1 fill record g_batModules[sel] (sel = g_batCanModule; byte 0 of every
 * frame must repeat sel), with 0x705 the frames 0x770..0x7C0 fill g_sofarFn63Recs[sel][k]
 * (k = g_batCanSubIdx). Each frame sets its bit in g_batCanRx605Mask / g_batCanRx705Mask. */
#include <stdint.h>
#include "me3k/battery.h"
#include "me3k/modbus.h"
#include "me3k/hw.h"

#define Q  g_batModules[g_batCanModule]
#define Q2 g_sofarFn63Recs[g_batCanModule][g_batCanSubIdx]
#define W(a, b) m.a | m.b << 8

void SofarCan_RxCluster(BmsCanMsg_t m)
{
	uint8_t x = 0;

	if (g_batCanReqId == SOFARCAN_REQ_MODULE) {
		switch (m.id) {
		case 0x670:
		x = m.d0[0];
		if (x > g_sofarCanClusterCnt)
				g_sofarCanClusterCnt = x + 1;
		Q.id = m.d0[0];
		if (Q.id != g_batCanModule)
				break;
		Q.v04 = m.d0[1] | m.d0[2] << 8 | m.d0[3] << 16 | m.d4[0] << 24;
		Q.w08 = (int16_t)(m.d4[1] | m.d4[2] << 8);
		g_batCanRx605Mask |= 0x1;
		break;
		case 0x671:
		Q.id = m.d0[0];
		if (Q.id != g_batCanModule)
				break;
		Q.name[0] = m.d0[1];
		Q.name[1] = m.d0[2];
		Q.name[2] = m.d0[3];
		Q.name[3] = m.d4[0];
		Q.name[4] = m.d4[1];
		Q.name[5] = m.d4[2];
		Q.name[6] = m.d4[3];
		g_batCanRx605Mask |= 0x2;
		break;
		case 0x672:
		Q.id = m.d0[0];
		if (Q.id != g_batCanModule)
				break;
		Q.name[7] = m.d0[1];
		Q.name[8] = m.d0[2];
		Q.name[9] = m.d0[3];
		Q.name[10] = m.d4[0];
		Q.name[11] = m.d4[1];
		Q.name[12] = m.d4[2];
		Q.name[13] = m.d4[3];
		g_batCanRx605Mask |= 0x4;
		break;
		case 0x673:
		Q.id = m.d0[0];
		if (Q.id != g_batCanModule)
				break;
		Q.name[14] = m.d0[1];
		Q.name[15] = m.d0[2];
		Q.name[16] = m.d0[3];
		Q.name[17] = m.d4[0];
		Q.name[18] = m.d4[1];
		Q.name[19] = m.d4[2];
		g_batCanRx605Mask |= 0x8;
		break;
		case 0x680:
		Q.id = m.d0[0];
		if (Q.id != g_batCanModule)
				break;
		Q.likely_cellV[0] = m.d0[1] | m.d0[2] << 8;
		Q.likely_cellV[1] = m.d0[3] | m.d4[0] << 8;
		Q.likely_cellV[2] = m.d4[1] | m.d4[2] << 8;
		g_batCanRx605Mask |= 0x10;
		break;
		case 0x681:
		Q.id = m.d0[0];
		if (Q.id != g_batCanModule)
				break;
		Q.likely_cellV[3] = m.d0[1] | m.d0[2] << 8;
		Q.likely_cellV[4] = m.d0[3] | m.d4[0] << 8;
		Q.likely_cellV[5] = m.d4[1] | m.d4[2] << 8;
		g_batCanRx605Mask |= 0x20;
		break;
		case 0x682:
		Q.id = m.d0[0];
		if (Q.id != g_batCanModule)
				break;
		Q.likely_cellV[6] = m.d0[1] | m.d0[2] << 8;
		Q.likely_cellV[7] = m.d0[3] | m.d4[0] << 8;
		Q.likely_cellV[8] = m.d4[1] | m.d4[2] << 8;
		g_batCanRx605Mask |= 0x40;
		break;
		case 0x683:
		Q.id = m.d0[0];
		if (Q.id != g_batCanModule)
				break;
		Q.likely_cellV[9] = m.d0[1] | m.d0[2] << 8;
		Q.likely_cellV[10] = m.d0[3] | m.d4[0] << 8;
		Q.likely_cellV[11] = m.d4[1] | m.d4[2] << 8;
		g_batCanRx605Mask |= 0x80;
		break;
		case 0x684:
		Q.id = m.d0[0];
		if (Q.id != g_batCanModule)
				break;
		Q.likely_cellV[12] = m.d0[1] | m.d0[2] << 8;
		Q.likely_cellV[13] = m.d0[3] | m.d4[0] << 8;
		Q.likely_cellV[14] = m.d4[1] | m.d4[2] << 8;
		g_batCanRx605Mask |= 0x100;
		break;
		case 0x685:
		Q.id = m.d0[0];
		if (Q.id != g_batCanModule)
				break;
		Q.likely_cellV[15] = m.d0[1] | m.d0[2] << 8;
		Q.w3e = m.d0[3] | m.d4[0] << 8;
		Q.w40 = m.d4[1] | m.d4[2] << 8;
		g_batCanRx605Mask |= 0x200;
		break;
		case 0x690:
		Q.id = m.d0[0];
		if (Q.id != g_batCanModule)
				break;
		Q.likely_temp[0] = (int16_t)(m.d0[1] | m.d0[2] << 8);
		Q.likely_temp[1] = (int16_t)(m.d0[3] | m.d4[0] << 8);
		g_batCanRx605Mask |= 0x400;
		break;
		case 0x691:
		Q.id = m.d0[0];
		if (Q.id != g_batCanModule)
				break;
		Q.likely_temp[2] = (int16_t)(m.d0[1] | m.d0[2] << 8);
		Q.likely_temp[3] = (int16_t)(m.d0[3] | m.d4[0] << 8);
		g_batCanRx605Mask |= 0x800;
		break;
		case 0x6A0:
		Q.id = m.d0[0];
		if (Q.id != g_batCanModule)
				break;
		Q.w4a = (int16_t)(m.d0[1] | m.d0[2] << 8);
		Q.w4c = (int16_t)(m.d0[3] | m.d4[0] << 8);
		g_batCanRx605Mask |= 0x1000;
		break;
		case 0x6B0:
		Q.id = m.d0[0];
		if (Q.id != g_batCanModule)
				break;
		Q.w4e = m.d0[1] | m.d0[2] << 8;
		Q.w50 = m.d0[3] | m.d4[0] << 8;
		Q.w52 = m.d4[1] | m.d4[2] << 8;
		g_batCanRx605Mask |= 0x2000;
		break;
		case 0x6C0:
		Q.id = m.d0[0];
		if (Q.id != g_batCanModule)
				break;
		Q.b55 = m.d0[1];
		Q.b54 = m.d0[2];
		Q.b56 = m.d0[3];
		Q.b57 = m.d4[0];
		Q.b58 = m.d4[1];
		Q.b59 = m.d4[2];
		Q.b5a = m.d4[3];
		g_batCanRx605Mask |= 0x4000;
		break;
		case 0x6D1:
		Q.ver[0] = m.d0[1];
		Q.ver[1] = m.d0[2];
		Q.ver[2] = m.d0[3];
		Q.ver[3] = m.d4[0];
		g_batCanRx605Mask |= 0x8000;
		break;
	default:
		return;
		}
	} else if (g_batCanReqId == SOFARCAN_REQ_SUBREC) {
		switch (m.id) {
		case 0x770:
		Q2.id = m.d0[0];
		if (Q2.id != g_batCanModule)
				break;
		Q2.v04 = m.d0[1] | m.d0[2] << 8 | m.d0[3] << 16 | m.d4[0] << 24;
		Q2.w08 = (int16_t)(m.d4[1] | m.d4[2] << 8);
		g_batCanRx705Mask |= 0x1;
		break;
		case 0x771:
		Q2.id = m.d0[0];
		if (Q2.id != g_batCanModule)
				break;
		Q2.name[0] = m.d0[1];
		Q2.name[1] = m.d0[2];
		Q2.name[2] = m.d0[3];
		Q2.name[3] = m.d4[0];
		Q2.name[4] = m.d4[1];
		Q2.name[5] = m.d4[2];
		Q2.name[6] = m.d4[3];
		g_batCanRx705Mask |= 0x2;
		break;
		case 0x772:
		Q2.id = m.d0[0];
		if (Q2.id != g_batCanModule)
				break;
		Q2.name[7] = m.d0[1];
		Q2.name[8] = m.d0[2];
		Q2.name[9] = m.d0[3];
		Q2.name[10] = m.d4[0];
		Q2.name[11] = m.d4[1];
		Q2.name[12] = m.d4[2];
		Q2.name[13] = m.d4[3];
		g_batCanRx705Mask |= 0x4;
		break;
		case 0x773:
		Q2.id = m.d0[0];
		if (Q2.id != g_batCanModule)
				break;
		Q2.name[14] = m.d0[1];
		Q2.name[15] = m.d0[2];
		Q2.name[16] = m.d0[3];
		Q2.name[17] = m.d4[0];
		Q2.name[18] = m.d4[1];
		Q2.name[19] = m.d4[2];
		g_batCanRx705Mask |= 0x8;
		break;
		case 0x780:
		Q2.id = m.d0[0];
		if (Q2.id != g_batCanModule)
				break;
		Q2.likely_cellV[0] = m.d0[1] | m.d0[2] << 8;
		Q2.likely_cellV[1] = m.d0[3] | m.d4[0] << 8;
		Q2.likely_cellV[2] = m.d4[1] | m.d4[2] << 8;
		g_batCanRx705Mask |= 0x10;
		break;
		case 0x781:
		Q2.id = m.d0[0];
		if (Q2.id != g_batCanModule)
				break;
		Q2.likely_cellV[3] = m.d0[1] | m.d0[2] << 8;
		Q2.likely_cellV[4] = m.d0[3] | m.d4[0] << 8;
		Q2.likely_cellV[5] = m.d4[1] | m.d4[2] << 8;
		g_batCanRx705Mask |= 0x20;
		break;
		case 0x782:
		Q2.id = m.d0[0];
		if (Q2.id != g_batCanModule)
				break;
		Q2.likely_cellV[6] = m.d0[1] | m.d0[2] << 8;
		Q2.likely_cellV[7] = m.d0[3] | m.d4[0] << 8;
		Q2.likely_cellV[8] = m.d4[1] | m.d4[2] << 8;
		g_batCanRx705Mask |= 0x40;
		break;
		case 0x783:
		Q2.id = m.d0[0];
		if (Q2.id != g_batCanModule)
				break;
		Q2.likely_cellV[9] = m.d0[1] | m.d0[2] << 8;
		Q2.likely_cellV[10] = m.d0[3] | m.d4[0] << 8;
		Q2.likely_cellV[11] = m.d4[1] | m.d4[2] << 8;
		g_batCanRx705Mask |= 0x80;
		break;
		case 0x784:
		Q2.id = m.d0[0];
		if (Q2.id != g_batCanModule)
				break;
		Q2.likely_cellV[12] = m.d0[1] | m.d0[2] << 8;
		Q2.likely_cellV[13] = m.d0[3] | m.d4[0] << 8;
		Q2.likely_cellV[14] = m.d4[1] | m.d4[2] << 8;
		g_batCanRx705Mask |= 0x100;
		break;
		case 0x785:
		Q2.id = m.d0[0];
		if (Q2.id != g_batCanModule)
				break;
		Q2.likely_cellV[15] = m.d0[1] | m.d0[2] << 8;
		Q2.w3e = m.d0[3] | m.d4[0] << 8;
		Q2.w40 = m.d4[1] | m.d4[2] << 8;
		g_batCanRx705Mask |= 0x200;
		break;
		case 0x790:
		Q2.id = m.d0[0];
		if (Q2.id != g_batCanModule)
				break;
		Q2.likely_temp[0] = (int16_t)(m.d0[1] | m.d0[2] << 8);
		Q2.likely_temp[1] = (int16_t)(m.d0[3] | m.d4[0] << 8);
		g_batCanRx705Mask |= 0x400;
		break;
		case 0x791:
		Q2.id = m.d0[0];
		if (Q2.id != g_batCanModule)
				break;
		Q2.likely_temp[2] = (int16_t)(m.d0[1] | m.d0[2] << 8);
		Q2.likely_temp[3] = (int16_t)(m.d0[3] | m.d4[0] << 8);
		g_batCanRx705Mask |= 0x800;
		break;
		case 0x7A0:
		Q2.id = m.d0[0];
		if (Q2.id != g_batCanModule)
				break;
		Q2.w4a = (int16_t)(m.d0[1] | m.d0[2] << 8);
		Q2.w4c = (int16_t)(m.d0[3] | m.d4[0] << 8);
		g_batCanRx705Mask |= 0x1000;
		break;
		case 0x7B0:
		Q2.id = m.d0[0];
		if (Q2.id != g_batCanModule)
				break;
		Q2.w4e = m.d0[1] | m.d0[2] << 8;
		Q2.w50 = m.d0[3] | m.d4[0] << 8;
		Q2.w52 = m.d4[1] | m.d4[2] << 8;
		g_batCanRx705Mask |= 0x2000;
		break;
		case 0x7C0:
		Q2.id = m.d0[0];
		if (Q2.id != g_batCanModule)
				break;
		Q2.b54 = m.d0[3];
		Q2.b55 = m.d4[0];
		Q2.b56 = m.d4[1];
		Q2.b57 = m.d4[2];
		Q2.b58 = m.d4[3];
		g_batCanRx705Mask |= 0x4000;
		break;
	default:
		return;
		}
	}
}
