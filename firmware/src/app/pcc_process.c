/* 0x22880 - PCC / G100 export limitation supervisor (runs every second). Sends the limit
 * settings to the DSP (command 4) when anything changed, and keeps the trip bookkeeping:
 * f01 / f02 = trip counters (10 min / 24 h windows, time stamps t0..t3), f2c = number of
 * lock-outs in 30 days (t4..t6), f0f / t7 = 4 h recovery wait, f49 = recovered once. */
#include <stdint.h>
#include <string.h>

#define u8  uint8_t
#define u16 uint16_t
#define u32 uint32_t

typedef struct { u8 b[7]; } PccTime_t;
typedef struct {
	union {
		u8 byte;
		struct { u8 b0 : 1; u8 lockEn : 1; u8 b2 : 1; u8 b3 : 1; u8 b4 : 1; u8 b5 : 1; u8 b6 : 2; } bit;
	} flags;                 /* +0x00 */
	u8 f01, f02;             /* +0x01, +0x02 */
	u8 exportLimit, importLimit, limitTime, protectTime;   /* +0x03..+0x06 */
	u8 deviceType;           /* +0x07 */
	u8 resetReq, lockClearReq, state;   /* +0x08..+0x0A */
	u8 f0b, f0c, changed, f0e;
	u8 f0f;                  /* +0x0F */
	PccTime_t t0, t1, t2, t3;   /* +0x10 */
	u8 f2c;                  /* +0x2C */
	PccTime_t t4, t5, t6, t7;   /* +0x2D */
	u8 f49;                  /* +0x49 */
	u8 _4a, _4b;
	u32 writes;              /* +0x4C */
	u8 valid;                /* +0x50 */
} Pcc_t;
extern Pcc_t g_pccCfg;
extern PccTime_t g_clockBcd;          /* 0x2007C0A6 clock (BCD) */
typedef struct { u8 b[12]; } PccSnap_t;
extern PccSnap_t g_pccStatus, g_pccStatusSent;   /* 0x10005F88 0x10005F7C settings snapshot: now / last sent */
extern u8 g_pccTxBuf[];               /* 0x2007E4E2 DSP command payload */
extern u8 g_pccLimitTimer;                 /* 0x2007C37A seconds over the limit */
extern u8 ILink_SendFrameLocked(u8 cmd, u8 *buf, u16 n);   /* 0x24244 */
extern u32 BcdTime_ToTimeT(PccTime_t t);
extern void Pcc_Save49(void), Pcc_SaveFlags(void), Pcc_SaveState(void), Pcc_SaveTime7(void), Pcc_Save0F(void);
extern void Pcc_Save2C(void), Pcc_SaveTime4(void), Pcc_SaveTime5(void), Pcc_SaveTime6(void), Pcc_Save01(void);
extern void Pcc_Save02(void), Pcc_SaveTime0(void), Pcc_SaveTime1(void), Pcc_SaveTime2(void), Pcc_SaveTime3(void);

/* NO BIN MATCH, SAME EFFECT (Pcc_Process): 4 bytes larger: the two places that shift the time stamps (t4 = t5, t5 = t6 and t1 = t2, t2 = t3) hold the destination / source pointers in the other registers and reload the base once more; everything else is identical */
void Pcc_Process(void)
{
	u8 n = 0;
	u16 a = 0;
	u16 b = 0;

	g_pccStatus.b[0] = g_pccCfg.flags.bit.b5;
	g_pccStatus.b[1] = g_pccCfg.lockClearReq;
	g_pccStatus.b[2] = g_pccCfg.f01;
	g_pccStatus.b[3] = g_pccCfg.f02;
	g_pccStatus.b[4] = g_pccCfg.state;
	g_pccStatus.b[5] = g_pccCfg.f0b;
	g_pccStatus.b[6] = g_pccCfg.f0c;
	g_pccStatus.b[7] = g_pccCfg.flags.byte;
	g_pccStatus.b[8] = g_pccCfg.exportLimit;
	g_pccStatus.b[9] = g_pccCfg.importLimit;
	g_pccStatus.b[10] = g_pccCfg.limitTime;
	g_pccStatus.b[11] = g_pccCfg.protectTime;
	if (g_pccCfg.flags.bit.b5) {
		g_pccCfg.flags.bit.b3 = 0;
		g_pccCfg.f0c = 0;
		g_pccCfg.f01 = 0;
		g_pccCfg.f02 = 0;
	}
	if (memcmp(&g_pccStatusSent, &g_pccStatus, 12) != 0 || g_pccCfg.changed == 1) {
		g_pccCfg.changed = 0;
		memcpy(&g_pccStatusSent, &g_pccStatus, 12);
		a = g_pccCfg.limitTime * 100;
		b = g_pccCfg.protectTime * 100;
		g_pccTxBuf[n++] = 0;
		g_pccTxBuf[n++] = g_pccCfg.flags.byte;
		if (g_pccCfg.f0e) {
			g_pccCfg.f0e = 0;
			g_pccTxBuf[n - 1] |= 0x20;
		}
		g_pccTxBuf[n++] = g_pccCfg.f01;
		g_pccTxBuf[n++] = g_pccCfg.f02;
		g_pccTxBuf[n++] = 0;
		g_pccTxBuf[n++] = g_pccCfg.exportLimit;
		g_pccTxBuf[n++] = 0;
		g_pccTxBuf[n++] = g_pccCfg.importLimit;
		g_pccTxBuf[n++] = a >> 8;
		g_pccTxBuf[n++] = a;
		g_pccTxBuf[n++] = b >> 8;
		g_pccTxBuf[n++] = b;
		ILink_SendFrameLocked(4, g_pccTxBuf, n);
		if (g_pccCfg.f0c == 1 && g_pccCfg.flags.bit.lockEn)
			g_pccCfg.flags.byte |= 8;
		if (g_pccCfg.state < 2 && g_pccCfg.deviceType == 1) {
			g_pccCfg.f49 = 0;
			Pcc_Save49();
		}
		Pcc_SaveFlags();
		Pcc_SaveState();
	}
	if (g_pccCfg.state == 2 && g_pccCfg.deviceType == 1 && g_pccCfg.f0f == 0 && g_pccCfg.f49 == 0) {
		{
			if (g_pccCfg.flags.bit.lockEn) {
				g_pccCfg.f0f = 1;
				g_pccCfg.flags.byte |= 0x10;
			}
			g_pccCfg.t7.b[6] = g_clockBcd.b[6];
			g_pccCfg.t7.b[5] = g_clockBcd.b[5];
			g_pccCfg.t7.b[4] = g_clockBcd.b[4];
			g_pccCfg.t7.b[2] = g_clockBcd.b[2];
			g_pccCfg.t7.b[1] = g_clockBcd.b[1];
			g_pccCfg.t7.b[0] = g_clockBcd.b[0];
			Pcc_SaveTime7();
			Pcc_Save0F();
		}
	} else {
		if (!g_pccCfg.flags.bit.lockEn)
			g_pccCfg.f0f = 0;
	}
	if (g_pccCfg.f0f == 1) {
		u32 t = BcdTime_ToTimeT(g_clockBcd);
		if (t - BcdTime_ToTimeT(g_pccCfg.t7) >= 14400) {
			g_pccCfg.f0f = 0;
			g_pccCfg.f49 = 1;
			memset(&g_pccCfg.t7, 0, sizeof(PccTime_t));
			Pcc_Save49();
			Pcc_Save0F();
			Pcc_SaveTime7();
		}
	} else {
		g_pccCfg.f0f = 0;
	}
	if (g_pccCfg.lockClearReq != 0) {
		g_pccCfg.f0e = 1;
		g_pccCfg.lockClearReq = 0;
		g_pccCfg.f0f = 0;
		g_pccCfg.flags.bit.b3 = 0;
		g_pccCfg.flags.bit.b4 = 0;
		g_pccCfg.flags.bit.b5 = 0;
		g_pccCfg.state = 0;
		g_pccCfg.f2c = 0;
		memset(&g_pccCfg.t4, 0, sizeof(PccTime_t));
		memset(&g_pccCfg.t5, 0, sizeof(PccTime_t));
		memset(&g_pccCfg.t6, 0, sizeof(PccTime_t));
		memset(&g_pccCfg.t7, 0, sizeof(PccTime_t));
		memset(&g_pccCfg.t0, 0, sizeof(PccTime_t));
		memset(&g_pccCfg.t1, 0, sizeof(PccTime_t));
		memset(&g_pccCfg.t2, 0, sizeof(PccTime_t));
		memset(&g_pccCfg.t3, 0, sizeof(PccTime_t));
		g_pccCfg.f01 = 0;
		g_pccCfg.f02 = 0;
		Pcc_Save0F();
		Pcc_SaveState();
		Pcc_SaveFlags();
		Pcc_Save2C();
		Pcc_SaveTime4();
		Pcc_SaveTime5();
		Pcc_SaveTime6();
		Pcc_SaveTime7();
		Pcc_Save01();
		Pcc_Save02();
		Pcc_SaveTime0();
		Pcc_SaveTime1();
		Pcc_SaveTime2();
		Pcc_Save49();
	}
	if (g_pccCfg.state == 2 && (g_pccCfg.f01 >= 2 || g_pccCfg.f02 >= 4) && !g_pccCfg.flags.bit.lockEn) {
		g_pccCfg.resetReq = 1;
		g_pccCfg.flags.byte |= 0x20;
	}
	if (g_pccCfg.resetReq != 0 && g_pccCfg.f2c < 4) {
		if (g_pccCfg.flags.bit.lockEn) {
			g_pccCfg.f2c++;
			if (g_pccCfg.f2c == 1) {
			g_pccCfg.t4.b[6] = g_clockBcd.b[6];
			g_pccCfg.t4.b[5] = g_clockBcd.b[5];
			g_pccCfg.t4.b[4] = g_clockBcd.b[4];
			g_pccCfg.t4.b[2] = g_clockBcd.b[2];
			g_pccCfg.t4.b[1] = g_clockBcd.b[1];
			g_pccCfg.t4.b[0] = g_clockBcd.b[0];
				Pcc_SaveTime4();
			} else if (g_pccCfg.f2c == 2) {
			g_pccCfg.t5.b[6] = g_clockBcd.b[6];
			g_pccCfg.t5.b[5] = g_clockBcd.b[5];
			g_pccCfg.t5.b[4] = g_clockBcd.b[4];
			g_pccCfg.t5.b[2] = g_clockBcd.b[2];
			g_pccCfg.t5.b[1] = g_clockBcd.b[1];
			g_pccCfg.t5.b[0] = g_clockBcd.b[0];
				Pcc_SaveTime5();
			} else if (g_pccCfg.f2c == 3) {
			g_pccCfg.t6.b[6] = g_clockBcd.b[6];
			g_pccCfg.t6.b[5] = g_clockBcd.b[5];
			g_pccCfg.t6.b[4] = g_clockBcd.b[4];
			g_pccCfg.t6.b[2] = g_clockBcd.b[2];
			g_pccCfg.t6.b[1] = g_clockBcd.b[1];
			g_pccCfg.t6.b[0] = g_clockBcd.b[0];
				Pcc_SaveTime6();
			} else {
				return;
			}
		}
		g_pccCfg.flags.bit.b5 = 0;
		g_pccCfg.resetReq = 0;
		g_pccCfg.flags.bit.b3 = 0;
		g_pccCfg.f0c = 0;
		g_pccCfg.f01 = 0;
		g_pccCfg.f02 = 0;
		memset(&g_pccCfg.t0, 0, sizeof(PccTime_t));
		memset(&g_pccCfg.t1, 0, sizeof(PccTime_t));
		memset(&g_pccCfg.t2, 0, sizeof(PccTime_t));
		memset(&g_pccCfg.t3, 0, sizeof(PccTime_t));
		Pcc_Save2C();
		Pcc_Save01();
		Pcc_Save02();
		Pcc_SaveFlags();
	}
	if (g_pccCfg.f2c != 0 && g_pccCfg.deviceType == 0 && !g_pccCfg.flags.bit.b4) {
		u32 t = BcdTime_ToTimeT(g_clockBcd);
		if (t - BcdTime_ToTimeT(g_pccCfg.t4) >= 2592000) {
			g_pccCfg.t4 = g_pccCfg.t5;
			memset(&g_pccCfg.t5, 0, sizeof(PccTime_t));
			g_pccCfg.t5 = g_pccCfg.t6;
			memset(&g_pccCfg.t6, 0, sizeof(PccTime_t));
			g_pccCfg.f2c--;
			Pcc_Save2C();
			Pcc_SaveTime4();
			Pcc_SaveTime5();
			Pcc_SaveTime6();
		}
	}
	if (g_pccCfg.f01 != 0 && g_pccCfg.state < 2) {
		u32 t = BcdTime_ToTimeT(g_clockBcd);
		if (t - BcdTime_ToTimeT(g_pccCfg.t0) >= 600) {
			g_pccCfg.f01 = 0;
			Pcc_Save01();
		}
	}
	if (g_pccCfg.f02 != 0 && g_pccCfg.state < 2) {
		u32 t = BcdTime_ToTimeT(g_clockBcd);
		if (t - BcdTime_ToTimeT(g_pccCfg.t1) >= 86400) {
			g_pccCfg.t1 = g_pccCfg.t2;
			memset(&g_pccCfg.t2, 0, sizeof(PccTime_t));
			g_pccCfg.t2 = g_pccCfg.t3;
			memset(&g_pccCfg.t3, 0, sizeof(PccTime_t));
			g_pccCfg.f02--;
			Pcc_SaveTime1();
			Pcc_SaveTime2();
			Pcc_SaveTime3();
			Pcc_Save02();
		}
	}
	if (g_pccCfg.state == 1 && g_pccCfg.f01 < 2 && g_pccCfg.f02 < 4) {
		g_pccLimitTimer++;
		if (g_pccCfg.limitTime == g_pccLimitTimer) {
			g_pccCfg.f01++;
			g_pccCfg.f02++;
			Pcc_Save01();
			Pcc_Save02();
			if (g_pccCfg.f01 == 1) {
			g_pccCfg.t0.b[6] = g_clockBcd.b[6];
			g_pccCfg.t0.b[5] = g_clockBcd.b[5];
			g_pccCfg.t0.b[4] = g_clockBcd.b[4];
			g_pccCfg.t0.b[2] = g_clockBcd.b[2];
			g_pccCfg.t0.b[1] = g_clockBcd.b[1];
			g_pccCfg.t0.b[0] = g_clockBcd.b[0];
				Pcc_SaveTime0();
			} else {
				return;
			}
			if (g_pccCfg.f02 == 1) {
			g_pccCfg.t1.b[6] = g_clockBcd.b[6];
			g_pccCfg.t1.b[5] = g_clockBcd.b[5];
			g_pccCfg.t1.b[4] = g_clockBcd.b[4];
			g_pccCfg.t1.b[2] = g_clockBcd.b[2];
			g_pccCfg.t1.b[1] = g_clockBcd.b[1];
			g_pccCfg.t1.b[0] = g_clockBcd.b[0];
				Pcc_SaveTime1();
			} else if (g_pccCfg.f02 == 2) {
			g_pccCfg.t2.b[6] = g_clockBcd.b[6];
			g_pccCfg.t2.b[5] = g_clockBcd.b[5];
			g_pccCfg.t2.b[4] = g_clockBcd.b[4];
			g_pccCfg.t2.b[2] = g_clockBcd.b[2];
			g_pccCfg.t2.b[1] = g_clockBcd.b[1];
			g_pccCfg.t2.b[0] = g_clockBcd.b[0];
				Pcc_SaveTime2();
			} else if (g_pccCfg.f02 == 3) {
			g_pccCfg.t3.b[6] = g_clockBcd.b[6];
			g_pccCfg.t3.b[5] = g_clockBcd.b[5];
			g_pccCfg.t3.b[4] = g_clockBcd.b[4];
			g_pccCfg.t3.b[2] = g_clockBcd.b[2];
			g_pccCfg.t3.b[1] = g_clockBcd.b[1];
			g_pccCfg.t3.b[0] = g_clockBcd.b[0];
				Pcc_SaveTime3();
			} else {
				return;
			}
		} else if (g_pccLimitTimer > 60) {
			g_pccCfg.f01++;
			g_pccLimitTimer = 0;
		}
	} else {
		g_pccLimitTimer = 0;
	}
}
