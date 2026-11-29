/* 0x56F10 - main: reset cause, watchdog, key pins, peripherals, then the uC/OS-II tasks
 * (stack top = last word of each g_stkTaskNN array) and the five mutexes. */
#include <stdint.h>

#define u8  uint8_t
#define u32 uint32_t

typedef u32 OS_STK;
typedef struct OS_EVENT OS_EVENT;
typedef struct { u8 r[0x180]; volatile u32 RSID; } SC_T;
typedef struct { volatile u32 FIODIR; u32 r0[3]; volatile u32 FIOMASK; volatile u32 FIOPIN; } GPIO_T;
#define LPC_SC     ((SC_T *)0x400FC000)
#define RSID_REG   (*(volatile u32 *)0x400FC180)
#define LPC_GPIO0  ((GPIO_T *)0x2009C000)

extern OS_STK g_stkTask05[256], g_stkTask06[1024], g_stkTask07[256], g_stkTask08[512], g_stkTask09[512];
extern OS_STK g_stkTask10[256], g_stkTask11[128], g_stkTask12[256], g_stkTask13[256];
extern OS_EVENT *g_mtx0, *g_mtx1, *g_mtxInternalLink, *g_mtx3, *g_mtx4;
extern u8 g_keyPinsAlt, g_rtcType;   /* 0x2007C187 */
extern struct { u8 b0, b1; struct { u8 f0 : 3; u8 inWizard : 1; u8 f4 : 4; } b2; } g_sysFlags;
extern void SoftDelay(uint16_t n);
extern void SystemInit(void), Gpio_Init(void), Uart0Timeout_Init(void), maybe_Rtc_Init(void);   /* 0x579AE */
extern void maybe_TestValues_Load(void), Timer3_Setup(void), Eint2_Setup(void);
extern void WDT_Init(u8 clk, u8 mode);
extern void WDT_Start(u32 timeout);
extern void OSInit(void), OSStart(void);
extern u8 OSTaskCreate(void (*task)(void *p_arg), void *p_arg, OS_STK *ptos, u8 prio);
extern OS_EVENT *OSMutexCreate(u8 prio, u8 *err);
extern void Task05_Keys(void *), Task06_InternalLink(void *), Task07_Rs485(void *), Task08_Supervisor(void *);
extern void Task09_Calendar(void *), Task10_Uart0(void *), Task11_Indicators(void *), Task12_Poll(void *);
extern void Task_Prio13(void *);

int main(void)
{
	u8 err;
	u8 rsid;
	rsid = RSID_REG;
	rsid = rsid;
	RSID_REG = LPC_SC->RSID & 0xF;
	SoftDelay(50);
	SystemInit();
	WDT_Init(1, 1);
	WDT_Start(1000000);
	g_keyPinsAlt = 0;
	g_keyPinsAlt = (LPC_GPIO0->FIOPIN & (1 << 19)) || (LPC_GPIO0->FIOPIN & (1 << 20)) ? 1 : 0;
	Gpio_Init();
	Uart0Timeout_Init();
	if (LPC_GPIO0->FIOPIN & (1 << 21)) {
		g_rtcType = 1;
		maybe_Rtc_Init();
	} else {
		g_rtcType = 0;
	}
	maybe_TestValues_Load();
	g_sysFlags.b2.inWizard = 1;
	Timer3_Setup();
	Eint2_Setup();
	SoftDelay(150);
	OSInit();
	OSTaskCreate(Task05_Keys, 0, &g_stkTask05[255], 5);
	OSTaskCreate(Task06_InternalLink, 0, &g_stkTask06[1023], 6);
	OSTaskCreate(Task08_Supervisor, 0, &g_stkTask08[511], 8);
	OSTaskCreate(Task09_Calendar, 0, &g_stkTask09[511], 9);
	OSTaskCreate(Task07_Rs485, 0, &g_stkTask07[255], 7);
	OSTaskCreate(Task10_Uart0, 0, &g_stkTask10[255], 10);
	OSTaskCreate(Task11_Indicators, 0, &g_stkTask11[127], 11);
	OSTaskCreate(Task12_Poll, 0, &g_stkTask12[255], 12);
	OSTaskCreate(Task_Prio13, 0, &g_stkTask13[255], 13);
	g_mtx0 = OSMutexCreate(0, &err);
	g_mtx1 = OSMutexCreate(1, &err);
	g_mtxInternalLink = OSMutexCreate(2, &err);
	g_mtx3 = OSMutexCreate(3, &err);
	g_mtx4 = OSMutexCreate(4, &err);
	OSStart();
	return 0;
}
