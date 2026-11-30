| EEPROM | len | RAM buffer | mirror | read by | written by | UI texts near the writer |
|---|---|---|---|---|---|---|
| 0x0000 | 8 | &k_fwSignature |  |  | Eeprom_WriteFwStamp | P01651951.1301.1325 |
| 0x0008 | 0xE | &g_productSN | m | ProductSN_Load | ProductSN_Save |  |
| 0x0016 | 4 | &g_versionEe16 | m | Ee_Load16 | Ee16_Save |  |
| 0x001A | 1 | &g_language | m | Language_Load | Language_Save | English |
| 0x0023 | 4 | &g_userPassword | m | UserPassword_Load | UserPassword_Save |  |
| 0x0027 | 1 | &g_sofarFc36Value | m | Ee27_Load | Ee_Save27 |  |
| 0x0028 | 1 | &g_countryCode | m | CountryCode_Load | CountryCode_Save | Invalid Country Code! |
| 0x0029 | 1 | &g_modbusAddr | m | ModbusAddr_Load | ModbusAddr_Save | Communication Addr. |
| 0x002A | 1 | &g_sofarFc44Value | m | Ee_Load2A | Ee_Save2A |  |
| 0x002B | 1 | &g_sofarFc46Value | m | Ee_Load2B | Ee_Save2B |  |
| 0x002C | 2 | sp | m |  | Ee_Save2C | Testing 59.S1... / Testing 59.S2... / Testing 27.S1... / Testing 27.S2... / Testing 81>S1... |
| 0x002E | 2 | sp sp->g_sofarFc47Value | m | Ee_Load2E | Ee_Save2E |  |
| 0x0030 | 1 | &g_bms+0x26 @2007F4C2 | m | Bms26_Load |  |  |
| 0x0031 | 2 | sp sp->g_bms | m | BatType_Load,BatType_Save | BatType_Save | AMASS / AZZURRO ZSX / Wait... / Battery Paras set complete! / Battery Type |
| 0x0033 | 1 | &g_wizardDone | m | Ee_Load33 | Ee_Save33 | Wait... / Battery Paras set complete! / Battery Type / Low(V)Protection / PYLON-AH |
| 0x0035 | 1 | &g_epsMode | m | EpsMode_Load | EpsMode_Save | Set Disable! |
| 0x0037 | 1 | &g_countryValid | m | CountryValid_Load | CountryValid_Save,CountryValid_Save2 | Wait... / AMASS / AZZURRO ZSX / Set Time / Invalid Country Code! |
| 0x0038 | 2 | sp sp->g_epsChangeoverTime | m | EpsChangeoverTime_Load | EpsChangeoverTime_Save | Set EPS Changeover Time |
| 0x003A | 1 | &g_logicIf | m | LogicIf_Load | LogicIf_Save | Invalid Country Code! |
| 0x003B | 2 | sp sp->g_pfTime | m | PfTime_Load | PfTime_Save |  |
| 0x003D | 1 | &g_qvTime | m | QvTime_Load | QvTime_Save |  |
| 0x003E | 1 | 40 + sp->g_forceChargeTimeEe/g_forceChargeTimeEe+0x4 sp | m | StorageMode_SaveIfChanged,likely_StorageCfg_Load | StorageMode_SaveIfChanged |  |
| 0x0049 | 2 | sp sp->g_pylonModuleAh | m | Bms34_Load,Bms34_Save | Bms34_Save | Battery Paras set complete! / Battery Type / Low(V)Protection / PYLON-AH |
| 0x0050 | 7 | &g_clockBcd | m | Clock_LoadAtStart | Clock_SaveEeprom | Set Time |
| 0x0057 | 7 | &likely_g_lastDateStamp | m | Ee57Stamp_Load | Ee57_Save | Set Time / ClearProd / ClearEvents |
| 0x0065 | 4 | sp sp->g_runClock+0x3/g_runClock+0x2 | m | RunClock_Load | RunClock_Save | ClearProd / ClearEvents / Set Time / Testing 59.S1... / Testing 59.S2... |
| 0x0069 | 4 | sp sp->g_runTime69+0x4/g_runTime69+0x1 | m | RunTime69_Load | RunTime69_Save |  |
| 0x006D | 4 | sp sp->g_runTime6D+0x4/g_runTime6D+0x1 | m | Ee6D_Load | RunTime_Save | ClearProd / ClearEvents |
| 0x0071 | 2 | sp sp->g_countryUnlockMin/g_stateFlags+0x4 | m | CountryUnlock_Load | CountryUnlock_Save |  |
| 0x00A0 | 0x30 | sp->g_invStatus+0x32/likely_g_pvEnergyHoursSum | m |  | Energy_ClearToday |  |
| 0x00D0 | 0x3E | sp->likely_g_pvEnergyMonthBase | m |  | Energy_ClearMonth |  |
| 0x010E | 0x30 | sp->likely_g_pvEnergyMonthBase/likely_g_pvEnergyYearBase | m |  | Energy_ClearYear |  |
| 0x013E | 0x51/1 | &g_yearRecIdx 4 + sp->g_yearRecIdx | m | likely_Energy_LoadYearly | EeRing_StepBack,Energy_ClearYears | Set Time / Testing 59.S1... / Testing 59.S2... / Testing 27.S1... / Testing 27.S2... |
| 0x018F | 4 | sp sp->likely_g_pvEnergyTotal | m | likely_PvEnergyTotal_Load | likely_PvEnergyTotal_Save |  |
| 0x0193 | 4 | sp sp->likely_g_pvEnergyTotalBase | m | likely_PvEnergyTotalBase_Load | likely_PvEnergyTotalBase_Save |  |
| 0x0197 | 4 | sp sp->maybe_g_pvEnergyTodaySaved | m | maybe_PvEnergyTodaySaved_Load | maybe_PvEnergyTodaySaved_Save |  |
| 0x019B | 4 | sp sp->g_energyTotalB | m | Ee19B_Load | Ee19B_Save | ClearProd / ClearEvents / Set Time / Testing 59.S1... / Testing 59.S2... |
| 0x019F | 4 | sp sp->g_energyTotalBBase | m | EnergyTotalBBase_Load | EnergyTotalBBase_Save |  |
| 0x01A3 | 4 | sp sp->g_energyTotalC | m | EnergyTotalC_Load | EnergyTotalC_Save |  |
| 0x01A7 | 4 | sp sp->g_energyTotalCBase | m | EnergyTotalCBase_Load | EnergyTotalCBase_Save |  |
| 0x0650 | 1 | &g_eventRingHead | m | EventRec_Load | EventLog_Add,EventRec_Clear | GridOVP / GridUVP / GridOFP / GridUFP / BatOVP |
| 0x0B00 | 1 | &g_fc38Len | m | Fc38Block_Load | EeB00_Save,Fc38Block_Default |  |
| 0x0B01 | 0x64/[g_fc38Len] | &g_fc38Data | m | Fc38Block_Load | EeB00_Save,Fc38Block_Default |  |
| 0x1000 | 1/5 | &g_eventLogState |  | EventLog_LoadHeader | EeRec1684_Save | Set Time / ClearProd / ClearEvents |
| 0x1001 | 4 | &g_eventLogState+0x1 @10001685 |  |  | EventLog_NewRecord | Set Time |
| 0x107D | 1/5 | &g_eeRec107D |  | EeRec107D_Load | EeRec1695_Save | ClearProd / ClearEvents |
| 0x107E | 4 | &g_eeRec107D+0x1 @10001696 |  |  | EventCount_Add | ClearProd / ClearEvents |
| 0x10BE | 1/5 | &g_eeRec10BE |  | EeRec10BE_Load | EeRec10BE_Save |  |
| 0x10BF | 4 | &g_eeRec10BE+0x1 @100016A1 |  |  | EeRec10BE_Count |  |
| 0x1301 | 2 | 4 + sp 4 + sp->g_antiRefluxEn/g_hardRefluxEn | m | AntiReflux_Load | AntiReflux_SaveAll |  |
| 0x1303 | 1 | &g_antiRefluxEn | m | AntiReflux_Load | AntiReflux_SaveAll |  |
| 0x1304 | 2 | sp sp->g_antiRefluxEn/g_hardRefluxEn | m | AntiReflux_Load | AntiReflux_SaveAll |  |
| 0x1306 | 1 | &g_hardRefluxEn | m | AntiReflux_Load | AntiReflux_SaveAll |  |
| 0x1307 | 1 | &g_meterCtrl | m | AntiReflux_Load | AntiReflux_SaveAll |  |
| 0x130A | 1 | &maybe_g_nightlyJumpDone | m | Ee_Load130A | Ee_Save130A |  |
| 0x130B | 2 | sp sp->g_ctpvScale | m | CtpvScale_Load | CtpvScale_Save |  |
| 0x130D | 4 | &g_peakShave | m | PeakShave_Load | PeakShave_Save | Auto Mode / ClearProd / ClearEvents |
| 0x1311 | 1 | &g_ctDirection | m | CtDirection_Load | CtDirection_Save |  |
| 0x1380 | 0xC | &g_rs485Cfg | m | Rs485Cfg_Load | Rs485Cfg_Save | Baudrate / Stopbits / Parity / Databits |
| 0x1398 | 2 | &g_cmd104Value | m | Cmd104Value_Load | PassiveCmd104_Save |  |
| 0x13A0 | 6 | &maybe_g_forceChargeState | m | Ee_Load13A0 | Ee_Save13A0 |  |
| 0x13B1 | 2 | sp sp->g_ctCalib | m | CtCalib_Load | CtCalib_Save |  |
| 0x13B3 | 8 | &g_energyCalib | m | EnergyCalib_Load | EnergyCalib_Save |  |
| 0x13BB | 1 | &g_forceChargeEn | m | ForceChargeEn_Load | ForceChargeEn_Save |  |
| 0x13BC | 1 | &g_forceChargeDue | m | Ee_Load13BC | Ee_Save13BC |  |
| 0x13BD | 1 | &g_pccCfg | m | Pcc_LoadAll | Pcc_SaveFlags |  |
| 0x13BF | 1 | &g_pccCfg+0x7 @100016C3 | m | Pcc_LoadAll | Pcc_SaveDeviceType |  |
| 0x13C0 | 1 | &g_pccCfg+0x3 @100016BF | m | Pcc_LoadAll | Pcc_SaveExportLimit |  |
| 0x13C2 | 1 | &g_pccCfg+0x4 @100016C0 | m | Pcc_LoadAll | Pcc_SaveImportLimit |  |
| 0x13C4 | 1 | &g_pccCfg+0x5 @100016C1 | m | Pcc_LoadAll | Pcc_SaveLimitTime |  |
| 0x13C6 | 1 | &g_pccCfg+0x6 @100016C2 | m | Pcc_LoadAll | Pcc_SaveProtectTime |  |
| 0x13C8 | 1 | &g_pccCfg+0x49 @10001705 | m | Pcc_LoadAll | Pcc_Save49 |  |
| 0x13C9 | 1 | &g_pccCfg+0xA @100016C6 | m | Pcc_LoadAll | Pcc_SaveState |  |
| 0x13CA | 1 | &g_pccCfg+0x2C @100016E8 | m | Pcc_LoadAll | Pcc_Save2C |  |
| 0x13CB | 1 | &g_pccCfg+0xF @100016CB | m | Pcc_LoadAll | Pcc_Save0F |  |
| 0x13CC | 1 | &g_pccCfg+0x1 @100016BD | m | Pcc_LoadAll | Pcc_Save01 |  |
| 0x13CD | 1 | &g_pccCfg+0x2 @100016BE | m | Pcc_LoadAll | Pcc_Save02 |  |
| 0x13CE | 1 | &g_pccCfg+0x16 @100016D2 | m | Pcc_LoadAll | Pcc_SaveTime0 |  |
| 0x13CF | 1 | &g_pccCfg+0x15 @100016D1 | m | Pcc_LoadAll | Pcc_SaveTime0 |  |
| 0x13D0 | 1 | &g_pccCfg+0x14 @100016D0 | m | Pcc_LoadAll | Pcc_SaveTime0 |  |
| 0x13D1 | 1 | &g_pccCfg+0x12 @100016CE | m | Pcc_LoadAll | Pcc_SaveTime0 |  |
| 0x13D2 | 1 | &g_pccCfg+0x11 @100016CD | m | Pcc_LoadAll | Pcc_SaveTime0 |  |
| 0x13D3 | 1 | &g_pccCfg+0x10 @100016CC | m | Pcc_LoadAll | Pcc_SaveTime0 |  |
| 0x13D4 | 1 | &g_pccCfg+0x1D @100016D9 | m | Pcc_LoadAll | Pcc_SaveTime1 |  |
| 0x13D5 | 1 | &g_pccCfg+0x1C @100016D8 | m | Pcc_LoadAll | Pcc_SaveTime1 |  |
| 0x13D6 | 1 | &g_pccCfg+0x1B @100016D7 | m | Pcc_LoadAll | Pcc_SaveTime1 |  |
| 0x13D7 | 1 | &g_pccCfg+0x19 @100016D5 | m | Pcc_LoadAll | Pcc_SaveTime1 |  |
| 0x13D8 | 1 | &g_pccCfg+0x18 @100016D4 | m | Pcc_LoadAll | Pcc_SaveTime1 |  |
| 0x13D9 | 1 | &g_pccCfg+0x17 @100016D3 | m | Pcc_LoadAll | Pcc_SaveTime1 |  |
| 0x13DA | 1 | &g_pccCfg+0x24 @100016E0 | m | Pcc_LoadAll | Pcc_SaveTime2 |  |
| 0x13DB | 1 | &g_pccCfg+0x23 @100016DF | m | Pcc_LoadAll | Pcc_SaveTime2 |  |
| 0x13DC | 1 | &g_pccCfg+0x22 @100016DE | m | Pcc_LoadAll | Pcc_SaveTime2 |  |
| 0x13DD | 1 | &g_pccCfg+0x20 @100016DC | m | Pcc_LoadAll | Pcc_SaveTime2 |  |
| 0x13DE | 1 | &g_pccCfg+0x1F @100016DB | m | Pcc_LoadAll | Pcc_SaveTime2 |  |
| 0x13DF | 1 | &g_pccCfg+0x1E @100016DA | m | Pcc_LoadAll | Pcc_SaveTime2 |  |
| 0x13E0 | 1 | &g_pccCfg+0x2B @100016E7 | m | Pcc_LoadAll | Pcc_SaveTime3 |  |
| 0x13E1 | 1 | &g_pccCfg+0x2A @100016E6 &g_pccCfg+0x34 @100016F0 | m | Pcc_LoadAll | Pcc_SaveTime3,Pcc_SaveTime5 |  |
| 0x13E2 | 1 | &g_pccCfg+0x29 @100016E5 | m | Pcc_LoadAll | Pcc_SaveTime3 |  |
| 0x13E3 | 1 | &g_pccCfg+0x27 @100016E3 | m | Pcc_LoadAll | Pcc_SaveTime3 |  |
| 0x13E4 | 1 | &g_pccCfg+0x26 @100016E2 | m | Pcc_LoadAll | Pcc_SaveTime3 |  |
| 0x13E5 | 1 | &g_pccCfg+0x25 @100016E1 | m | Pcc_LoadAll | Pcc_SaveTime3 |  |
| 0x13E6 | 1 | &g_pccCfg+0x33 @100016EF | m | Pcc_LoadAll | Pcc_SaveTime4 |  |
| 0x13E7 | 1 | &g_pccCfg+0x32 @100016EE | m | Pcc_LoadAll | Pcc_SaveTime4 |  |
| 0x13E8 | 1 | &g_pccCfg+0x31 @100016ED | m | Pcc_LoadAll | Pcc_SaveTime4 |  |
| 0x13E9 | 1 | &g_pccCfg+0x2F @100016EB | m | Pcc_LoadAll | Pcc_SaveTime4 |  |
| 0x13EA | 1 | &g_pccCfg+0x2E @100016EA | m | Pcc_LoadAll | Pcc_SaveTime4 |  |
| 0x13EB | 1 | &g_pccCfg+0x2D @100016E9 | m | Pcc_LoadAll | Pcc_SaveTime4 |  |
| 0x13EC | 1 | &g_pccCfg+0x3A @100016F6 | m | Pcc_LoadAll | Pcc_SaveTime5 |  |
| 0x13ED | 1 | &g_pccCfg+0x39 @100016F5 | m | Pcc_LoadAll | Pcc_SaveTime5 |  |
| 0x13EE | 1 | &g_pccCfg+0x38 @100016F4 | m | Pcc_LoadAll | Pcc_SaveTime5 |  |
| 0x13EF | 1 | &g_pccCfg+0x36 @100016F2 | m | Pcc_LoadAll | Pcc_SaveTime5 |  |
| 0x13F0 | 1 | &g_pccCfg+0x35 @100016F1 | m | Pcc_LoadAll | Pcc_SaveTime5 |  |
| 0x13F2 | 1 | &g_pccCfg+0x41 @100016FD | m | Pcc_LoadAll | Pcc_SaveTime6 |  |
| 0x13F3 | 1 | &g_pccCfg+0x40 @100016FC | m | Pcc_LoadAll | Pcc_SaveTime6 |  |
| 0x13F4 | 1 | &g_pccCfg+0x3F @100016FB | m | Pcc_LoadAll | Pcc_SaveTime6 |  |
| 0x13F5 | 1 | &g_pccCfg+0x3D @100016F9 | m | Pcc_LoadAll | Pcc_SaveTime6 |  |
| 0x13F6 | 1 | &g_pccCfg+0x3C @100016F8 | m | Pcc_LoadAll | Pcc_SaveTime6 |  |
| 0x13F7 | 1 | &g_pccCfg+0x3B @100016F7 | m | Pcc_LoadAll | Pcc_SaveTime6 |  |
| 0x13F8 | 1 | &g_pccCfg+0x48 @10001704 | m | Pcc_LoadAll | Pcc_SaveTime7 |  |
| 0x13F9 | 1 | &g_pccCfg+0x47 @10001703 | m | Pcc_LoadAll | Pcc_SaveTime7 |  |
| 0x13FA | 1 | &g_pccCfg+0x46 @10001702 | m | Pcc_LoadAll | Pcc_SaveTime7 |  |
| 0x13FB | 1 | &g_pccCfg+0x44 @10001700 | m | Pcc_LoadAll | Pcc_SaveTime7 |  |
| 0x13FC | 1 | &g_pccCfg+0x43 @100016FF | m | Pcc_LoadAll | Pcc_SaveTime7 |  |
| 0x13FD | 1 | &g_pccCfg+0x42 @100016FE | m | Pcc_LoadAll | Pcc_SaveTime7 |  |
| 0x13FE | 1 | &g_pccCfg+0x50 @1000170C | m | Pcc_LoadAll | Pcc_Save13FE |  |
| 0x2000 | 1 | &g_armUpdateFlag | m | Settings_LoadAll,likely_NightlyBootJump | ArmUpdate_Start,FwUpdate_Xmodem,Settings_LoadAll,likely_NightlyBootJump | SD Card Fault! / Start Update / /ES3000firmware/ARM.hex / /ES3000firmware/ARM.bin / Updating ARM... |
| 0x2020 | 2 | &g_forceChargeTimeEe | m |  | ForceChargeTime_Save,likely_StorageCfg_Load |  |
| 0x2022 | 2 | &g_forceChargeTimeEe+0x4 @2007C272 | m |  | ForceChargeTime_Save,likely_StorageCfg_Load |  |
| 0x2228 | 0x28 | &g_energyStats+0x28 @1000522C | m |  | EnergyStats_ResetBlk1,EnergyStats_RollOver,Energy_Update |  |
| 0x2250 | 0x28 | &g_energyBlk2Buf &g_energyStats+0x50 @10005254 | m | Energy_Load | EnergyStats_ResetBlk2,EnergyStats_RollOver,Energy_Update,maybe_EnergyStats_NewYear |  |
| 0x2278 | 0x28 | &g_energyStats+0x78 @1000527C | m |  | EnergyStats_RollOver,Energy_Update,maybe_EnergyStats_NewYear |  |
| 0x22A0 | 0x28 | &g_energyStats+0xA0 @100052A4 | m |  | EnergyStats_RollOver,Energy_Update |  |
| 0x3FF0 |  |  | m |  |  |  |
| 0x3FF8 | 8 | &k_fwSignature |  |  | Eeprom_WriteFwStamp | P01651951.1301.1325 |
| 0x3FFC |  |  | m |  |  |  |
| 0x7FFE | 2 | sp |  | Eeprom_CheckMarker | Eeprom_CheckMarker |  |
| (160 + 2*?r0) | 2 | sp->likely_g_pvEnergyTotal/g_energyTotalB |  |  | likely_Energy_SaveAll | ClearProd / ClearEvents |
| (160 + 2*r4) | 2 | sp sp->likely_g_pvEnergyHoursSum |  | likely_Energy_LoadHourly | likely_Energy_SaveHourly |  |
| (160 + 2*r7) | 2 | 8 + sp->g_energySnapValid/g_energyStatsAtStart |  |  | likely_EnergyLog_Tick | ClearProd / ClearEvents |
| (16544 + 2*?r0) | 2 | sp->likely_g_pvEnergyTotal/g_energyTotalB |  |  | likely_Energy_SaveAll | ClearProd / ClearEvents |
| (16544 + 2*r4) | 2 | sp sp->likely_g_pvEnergyHoursSum |  | likely_Energy_LoadHourly | likely_Energy_SaveHourly |  |
| (16544 + 2*r7) | 2 | 8 + sp->g_energySnapValid/g_energyStatsAtStart |  |  | likely_EnergyLog_Tick | ClearProd / ClearEvents |
| (16590 + 2*?r0) | 2 | 8 + sp->g_energySnapValid/g_energyStatsAtStart sp->likely_g_pvEnergyTotal/g_energyTotalB |  |  | likely_EnergyLog_Tick,likely_Energy_SaveAll | ClearProd / ClearEvents |
| (16592 + 2*r4) | 2 | sp sp->likely_g_pvEnergyMonthBase/likely_g_pvEnergyYearBase |  | likely_Energy_LoadDaily | likely_Energy_SetDaily |  |
| (16650 + 4*?r0) | 4 | 8 + sp->g_energySnapValid/g_energyStatsAtStart sp->likely_g_pvEnergyTotal/g_energyTotalB |  |  | likely_EnergyLog_Tick,likely_Energy_SaveAll | ClearProd / ClearEvents |
| (16654 + 4*r4) | 4 | sp sp->likely_g_pvEnergyYearBase |  | likely_Energy_LoadMonthly | likely_Energy_SetMonthly |  |
| (206 + 2*?r0) | 2 | 8 + sp->g_energySnapValid/g_energyStatsAtStart sp->likely_g_pvEnergyTotal/g_energyTotalB |  |  | likely_EnergyLog_Tick,likely_Energy_SaveAll | ClearProd / ClearEvents |
| (208 + 2*r4) | 2 | sp sp->likely_g_pvEnergyMonthBase/likely_g_pvEnergyYearBase |  | likely_Energy_LoadDaily | likely_Energy_SetDaily |  |
| (20992 + 36*r4) | 0x24 | 268459664 + 36*r4->g_forceChargeTimeEe/g_forceChargeTimeEe+0x4 268459664 + 36*r4->g_timingCfg/g_timingCfg+0x6 4 + sp->g_forceChargeTimeEe/g_forceChargeTimeEe+0x4 |  | likely_StorageCfg_Load | WorkMode_Set,likely_StorageCfg_Load |  |
| (24592 + 2*r4) | 2 | 537379402 + 6*r4->g_forceChargeTimeEe/g_forceChargeTimeEe+0x4 537379402 + 6*r4->g_timingCfg/g_timingCfg+0x6 |  | likely_StorageCfg_Load | WorkMode_Set,likely_StorageCfg_Load |  |
| (24608 + 2*r4) | 2 | 537379438 + 4*r4->g_forceChargeTimeEe/g_forceChargeTimeEe+0x4 |  | likely_StorageCfg_Load |  |  |
| (25088 + 40*r4) | 0x28 | 268456452 + 40*r4 268456452 + 40*r4->g_energyStatsDate 268456692 + 40*r4->g_energySaveBusy |  | Energy_Load | EnergyStats_ClearAll,EnergyStats_StampAll,Energy_Load | ClearProd / ClearEvents / SD Card Fault! / Start Update / /ES3000firmware/ARM.hex |
| (266 + 4*?r0) | 4 | 8 + sp->g_energySnapValid/g_energyStatsAtStart sp->likely_g_pvEnergyTotal/g_energyTotalB |  |  | likely_EnergyLog_Tick,likely_Energy_SaveAll | ClearProd / ClearEvents |
| (270 + 4*r4) | 4 | sp sp->likely_g_pvEnergyYearBase |  | likely_Energy_LoadMonthly | likely_Energy_SetMonthly |  |
| (4608 + 36*r4) | 0x24 | 268459664 + 36*r4->g_forceChargeTimeEe/g_forceChargeTimeEe+0x4 268459664 + 36*r4->g_timingCfg/g_timingCfg+0x6 4 + sp->g_forceChargeTimeEe/g_forceChargeTimeEe+0x4 |  | likely_StorageCfg_Load | WorkMode_Set,likely_StorageCfg_Load |  |
| (8208 + 2*r4) | 2 | 537379402 + 6*r4->g_forceChargeTimeEe/g_forceChargeTimeEe+0x4 537379402 + 6*r4->g_timingCfg/g_timingCfg+0x6 |  | likely_StorageCfg_Load | WorkMode_Set,likely_StorageCfg_Load |  |
| (8224 + 2*r4) | 2 | 537379438 + 4*r4->g_forceChargeTimeEe/g_forceChargeTimeEe+0x4 |  | likely_StorageCfg_Load |  |  |
| (8704 + 40*r4) | 0x28 | 268456452 + 40*r4 268456452 + 40*r4->g_energyStatsDate 268456692 + 40*r4->g_energySaveBusy |  | Energy_Load | EnergyStats_ClearAll,EnergyStats_StampAll,Energy_Load | ClearProd / ClearEvents / SD Card Fault! / Start Update / /ES3000firmware/ARM.hex |
| (?r0) | 0xC/6/8 | &g_eeRec107D+0x5 @1000169A &g_eeRec10BE+0x5 @100016A5 &g_eventLogState+0x5 @10001689 &g_rtcReadBuf ?r1 |  | EeRec107D_Load,EeRec10BE_Load,EeRec10C3_Read,EeSig_Bad,EventLogRec_Read,EventLog_LoadHeader,EventRec_Read | EeRec10BE_Count,EventCount_Add,EventLog_NewRecord,EventLog_StampWrite | ClearProd / ClearEvents / Set Time |
| (r5) | 0xA/4 | ?r0 ?r0->g_eventRingHead sp sp->g_dspTripFlags/g_dspTripFlags+0x2 |  | EventRec_Load,likely_Energy_LoadYearly | EeRec13F_Save,EventLog_Add | ClearProd / ClearEvents / GridOVP / GridUVP / GridOFP |
| (r6) | 4 | ?r1 |  |  | likely_Energy_SaveYear |  |
