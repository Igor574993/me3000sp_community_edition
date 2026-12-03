/* Task12 and Task13 (priorities 12 and 13), 0x380B8 / 0x380E4. */
#include <stdint.h>
#include "me3k_enums.h"
#include "me3k/battery.h"
#include "me3k/modbus.h"
#include "me3k/system.h"

#define u8 uint8_t

extern void OSTimeDly(uint16_t ticks);
extern struct { uint16_t type; } g_bms;
extern u8 g_meterCtrl;
extern u8 g_meterProto[];   /* 0x20080748 */
extern void Meter_PollStep(u8 *p);   /* 0x55268 */

/* every 5 ticks; likely_BatCan_PollStep every 21st pass while the battery type is 0 */
void Task12_Poll(void *pdata)
{
	u8 n = 0;
	pdata = pdata;
	while (1) {
		if (g_bms.type == BATTYPE_AMASS) {
			if (n++ > 20) {
				n = 0;
				likely_BatCan_PollStep();
			}
		} else {
			n = 0;
		}
		OSTimeDly(5);
	}
}

/* every 100 ticks: Meter_PollStep(g_meterProto), and the meter when enabled (0x55) */
void Task_Prio13(void *pdata)
{
	pdata = pdata;
	while (1) {
		Meter_PollStep(g_meterProto);
		if (g_meterCtrl == SETTING_ON)
			Meter_ReplyTimeout();
		OSTimeDly(100);
	}
}
