/* 0x3D7AC - load the storage-mode settings: Timing mode table (6 x u16 at EEPROM 0x2010, times
 * as BCD hh:mm, every third entry a power <= 3000), the ForceCharge window (0x2020), the storage
 * mode (0x3E, <= 4) and the 4 time-of-use slots (0x1200 + 36 i); bad values are reset and
 * written back to both copies */
#include <stdint.h>
#include "me3k_enums.h"

#define u8  uint8_t
#define u16 uint16_t

typedef struct { union { u16 val; u8 lo; } u; u8 kind; u8 row; u8 col; u8 _5; } TimingCfg_t;
extern TimingCfg_t g_timingCfg[6];
extern struct { union { u16 val; u8 lo; } u; u16 pad; } g_forceChargeTimeEe[2];   /* 0x2007C26E ForceCharge start / end */
extern u8 g_storageMode;
extern union { u8 b[36]; u16 h[18]; } g_touSchedule[4];
extern u8 Eeprom_Read(void *dst, u16 addr, u16 len);
extern int Eeprom_Write(const void *src, u16 addr, u16 len);
extern void StorageMode_SaveIfChanged(void);   /* 0x49B0C */

#define TCFG_SAVE(i) \
	Eeprom_Write(&g_timingCfg[i], 0x2010 + i * 2, 2); \
	Eeprom_Write(&g_timingCfg[i], 0x2010 + i * 2 + 0x4000, 2)
#define TCFG_CHECK(i) \
	if (i % 3 == 2) { \
		if (g_timingCfg[i].u.val > 3000) { \
			g_timingCfg[i].u.val = 3000; \
			TCFG_SAVE(i); \
		} \
	} else { \
		hi = g_timingCfg[i].u.val >> 8; \
		lo = g_timingCfg[i].u.lo; \
		if (hi > 0x23 || lo > 0x59 || (hi > 0x19 && hi < 0x20)) { \
			g_timingCfg[i].u.val = 0x1030; \
			TCFG_SAVE(i); \
		} \
	}
#define FC_RESET() \
	g_forceChargeTimeEe[0].u.val = 0; \
	g_forceChargeTimeEe[1].u.val = 0x800; \
	Eeprom_Write(&g_forceChargeTimeEe[0], 0x2020, 2); \
	Eeprom_Write(&g_forceChargeTimeEe[0], 0x6020, 2); \
	Eeprom_Write(&g_forceChargeTimeEe[1], 0x2022, 2); \
	Eeprom_Write(&g_forceChargeTimeEe[1], 0x6022, 2)

/* NO BIN MATCH, SAME EFFECT (likely_StorageCfg_Load): temp register of the 0x2010 constant in the timing-table addresses (original r3, here r2); 8 bytes shorter */
void likely_StorageCfg_Load(void)
{
	u8 mode;
	u16 slot[18];
	u8 i;
	u8 hi;
	u8 lo;
	u8 j;

	for (i = 0; i < 6; i++) {
		if (Eeprom_Read(&g_timingCfg[i], 0x2010 + i * 2, 2)) {
			if (Eeprom_Read(&g_timingCfg[i], 0x2010 + i * 2 + 0x4000, 2)) {
				TCFG_CHECK(i)
			} else {
				TCFG_CHECK(i)
			}
		} else {
			TCFG_CHECK(i)
		}
	}
	for (i = 0; i < 2; i++) {
		if (Eeprom_Read(&g_forceChargeTimeEe[i], 0x2020 + i * 2, 2)) {
			if (Eeprom_Read(&g_forceChargeTimeEe[i], 0x2020 + i * 2 + 0x4000, 2)) {
				hi = g_forceChargeTimeEe[i].u.val >> 8;
				lo = g_forceChargeTimeEe[i].u.lo;
				if (hi > 0x23 || lo > 0x59) {
					FC_RESET();
					break;
				}
			}
		} else {
			hi = g_forceChargeTimeEe[i].u.val >> 8;
			lo = g_forceChargeTimeEe[i].u.lo;
			if (hi > 0x23 || lo > 0x59) {
				FC_RESET();
				break;
			}
		}
	}
	if (Eeprom_Read(&mode, 0x3E, 1)) {
		if (Eeprom_Read(&mode, 0x403E, 1)) {
			g_storageMode = WORKMODE_AUTO;
			StorageMode_SaveIfChanged();
		}
	} else {
		g_storageMode = mode;
		if (g_storageMode > WORKMODE_PEAK_SHAVING) {
			g_storageMode = WORKMODE_AUTO;
			StorageMode_SaveIfChanged();
		}
	}
	for (i = 0; i < 4; i++) {
		if (Eeprom_Read(slot, 0x1200 + i * 36, 36)) {
			if (Eeprom_Read(slot, 0x1200 + i * 36 + 0x4000, 36)) {
				Eeprom_Write(&g_touSchedule[i], 0x1200 + i * 36, 36);
				Eeprom_Write(&g_touSchedule[i], 0x1200 + i * 36 + 0x4000, 36);
			}
		} else if (slot[0] > 1) {
			Eeprom_Write(&g_touSchedule[i], 0x1200 + i * 36, 36);
			Eeprom_Write(&g_touSchedule[i], 0x1200 + i * 36 + 0x4000, 36);
		} else {
			for (j = 0; j < 18; j++)
				g_touSchedule[i].h[j] = slot[j];
		}
	}
}

