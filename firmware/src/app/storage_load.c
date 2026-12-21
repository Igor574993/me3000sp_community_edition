/* 0x3D7AC - load the storage-mode settings: Timing mode table (6 x uint16_t at EEPROM 0x2010, times
 * as BCD hh:mm, every third entry a power <= 3000), the ForceCharge window (0x2020), the storage
 * mode (0x3E, <= 4) and the 4 time-of-use slots (0x1200 + 36 i); bad values are reset and
 * written back to both copies */
#include <stdint.h>
#include "me3k_enums.h"
#include "me3k/eeprom.h"
#include "me3k/energy.h"
#include "me3k/settings.h"
/* g_forceChargeTimeEe (me3k/energy.h) as two 4-byte entries: [0] start, [1] end, each loaded and
 * checked the same way */
typedef struct { union { uint16_t val; uint8_t lo; }; uint16_t pad; } FcTimeEntry_t;
#define g_forceChargeTimeEntry ((FcTimeEntry_t *)&g_forceChargeTimeEe)   /* only val / lo are used: the pad of [1] lies behind the object */

#define TCFG_SAVE(i) \
	Eeprom_Write(&g_timingCfg[i], EE_TIMING + i * 2, 2); \
	Eeprom_Write(&g_timingCfg[i], EE_TIMING + i * 2 + EE_MIRROR, 2)
#define TCFG_CHECK(i) \
	if (i % 3 == 2) { \
		if (g_timingCfg[i].val > 3000) { \
			g_timingCfg[i].val = 3000; \
			TCFG_SAVE(i); \
		} \
	} else { \
		hi = g_timingCfg[i].val >> 8; \
		lo = g_timingCfg[i].lo; \
		if (hi > 0x23 || lo > 0x59 || (hi > 0x19 && hi < 0x20)) { \
			g_timingCfg[i].val = 0x1030; \
			TCFG_SAVE(i); \
		} \
	}
#define FC_RESET() \
	g_forceChargeTimeEntry[0].val = 0; \
	g_forceChargeTimeEntry[1].val = 0x800; \
	Eeprom_Write(&g_forceChargeTimeEntry[0], EE_FORCE_CHG_START, 2); \
	Eeprom_Write(&g_forceChargeTimeEntry[0], EE_FORCE_CHG_START + EE_MIRROR, 2); \
	Eeprom_Write(&g_forceChargeTimeEntry[1], EE_FORCE_CHG_END, 2); \
	Eeprom_Write(&g_forceChargeTimeEntry[1], EE_FORCE_CHG_END + EE_MIRROR, 2)

/* NO BIN MATCH, SAME EFFECT (StorageCfg_Load): temp register of the 0x2010 constant in the timing-table addresses (original r3, here r2); 8 bytes shorter */
void StorageCfg_Load(void)
{
	uint8_t mode;
	uint16_t slot[18];
	uint8_t i;
	uint8_t hi;
	uint8_t lo;
	uint8_t j;

	for (i = 0; i < 6; i++) {
		if (Eeprom_Read(&g_timingCfg[i], EE_TIMING + i * 2, 2)) {
			if (Eeprom_Read(&g_timingCfg[i], EE_TIMING + i * 2 + EE_MIRROR, 2)) {
				TCFG_CHECK(i)
			} else {
				TCFG_CHECK(i)
			}
		} else {
			TCFG_CHECK(i)
		}
	}
	for (i = 0; i < 2; i++) {
		if (Eeprom_Read(&g_forceChargeTimeEntry[i], EE_FORCE_CHG_START + i * 2, 2)) {
			if (Eeprom_Read(&g_forceChargeTimeEntry[i], EE_FORCE_CHG_START + i * 2 + EE_MIRROR, 2)) {
				hi = g_forceChargeTimeEntry[i].val >> 8;
				lo = g_forceChargeTimeEntry[i].lo;
				if (hi > 0x23 || lo > 0x59) {
					FC_RESET();
					break;
				}
			}
		} else {
			hi = g_forceChargeTimeEntry[i].val >> 8;
			lo = g_forceChargeTimeEntry[i].lo;
			if (hi > 0x23 || lo > 0x59) {
				FC_RESET();
				break;
			}
		}
	}
	if (Eeprom_Read(&mode, EE_WORK_MODE, 1)) {
		if (Eeprom_Read(&mode, EE_WORK_MODE + EE_MIRROR, 1)) {
			g_storageMode = WORKMODE_AUTO;
			StorageMode_SaveIfChanged();
		}
	} else {
		g_storageMode = mode;
		if (g_storageMode > WORKMODE_RUN_ONCE) {   /* CE_MODIFIED: 5 = Run Once (original: > WORKMODE_PEAK_SHAVING) */
			g_storageMode = WORKMODE_AUTO;
			StorageMode_SaveIfChanged();
		}
	}
	for (i = 0; i < 4; i++) {
		if (Eeprom_Read(slot, EE_TOU + i * 36, 36)) {
			if (Eeprom_Read(slot, EE_TOU + i * 36 + EE_MIRROR, 36)) {
				Eeprom_Write(&g_touSchedule[i], EE_TOU + i * 36, 36);
				Eeprom_Write(&g_touSchedule[i], EE_TOU + i * 36 + EE_MIRROR, 36);
			}
		} else if (slot[0] > 1) {
			Eeprom_Write(&g_touSchedule[i], EE_TOU + i * 36, 36);
			Eeprom_Write(&g_touSchedule[i], EE_TOU + i * 36 + EE_MIRROR, 36);
		} else {
			for (j = 0; j < 18; j++)
				g_touSchedule[i].h[j] = slot[j];
		}
	}
}

