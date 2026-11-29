| EEPROM | len | RAM buffer | mirror | read by | written by | UI texts near the writer |
|---|---|---|---|---|---|---|
| 0x0000 | 8 | "P01651951.1301.1325" |  |  | Eeprom_WriteFwStamp | P01651951.1301.1325 |
| 0x0008 | 0xE | &g_productSN | m | FUN_00040d40 | ProductSN_Save |  |
| 0x0016 | 4 | &g_versionEe16 | m | Ee_Load16 | Ee16_Save |  |
| 0x001A | 1 | &g_language | m | Language_Load | Language_Save | English |
| 0x0023 | 4 | &g_userPassword | m | FUN_0003a598 | UserPassword_Save |  |
| 0x0027 | 1 | &g_sofarFc36Value | m | FUN_00040c6c | Ee_Save27 |  |
| 0x0028 | 1 | &g_countryCode | m | CountryCode_Load | CountryCode_Save | Invalid Country Code! / CEI0-21 Internal |
| 0x0029 | 1 | &g_modbusAddr | m | ModbusAddr_Load | ModbusAddr_Save | Communication Addr. |
| 0x002A | 1 | &g_sofarFc44Value | m | Ee_Load2A | Ee_Save2A |  |
| 0x002B | 1 | &g_sofarFc46Value | m | Ee_Load2B | Ee_Save2B |  |
| 0x002C | 2 | sp | m |  | FUN_0001aa50 |  |
| 0x002E | 2 | sp sp->g_sofarFc47Value | m | FUN_0003ffcc | Ee_Save2E |  |
| 0x0030 | 1 | &g_bms+0x26 | m | Bms26_Load |  |  |
| 0x0031 | 2 | sp sp->g_bms | m | BatType_Load,BatType_Save | BatType_Save | AMASS / AZZURRO ZSX / Battery Paras set complete! / Battery Type / Low(V)Protection |
| 0x0033 | 1 | &g_wizardDone | m | Ee_Load33 | Ee_Save33 | Wait... / Battery Paras set complete! / Battery Type / Low(V)Protection / PYLON-AH |
| 0x0035 | 1 | &g_epsMode | m | EpsMode_Load | EpsMode_Save | Set Disable! |
| 0x0037 | 1 | &g_countryValid | m | FUN_00056b74 | CountryValid_Save,CountryValid_Save2 | Wait... / Invalid Country Code! / CEI0-21 Internal / Set Time / AMASS |
| 0x0038 | 2 | sp sp->g_epsChangeoverTime | m | EpsChangeoverTime_Load | EpsChangeoverTime_Save | Set EPS Changeover Time |
| 0x003A | 1 | &g_logicIf | m | LogicIf_Load | LogicIf_Save | Invalid Country Code! / CEI0-21 Internal |
| 0x003B | 2 | sp sp->g_pfTime | m | PfTime_Load | PfTime_Save |  |
| 0x003D | 1 | &g_qvTime | m | QvTime_Load | QvTime_Save |  |
| 0x003E | 1 | 40 + sp->g_timingCfg+0x24/g_timingCfg+0x28 sp | m | FUN_0003d7ac,StorageMode_SaveIfChanged | StorageMode_SaveIfChanged | Auto Mode / ClearProd / ClearEvents |
| 0x0049 | 2 | sp sp->g_pylonModuleAh | m | Bms34_Load,Bms34_Save | Bms34_Save |  |
| 0x0050 | 7 | &g_clockBcd | m | FUN_0004d9f8 | FUN_0004dd34 | Set Time |
| 0x0057 | 7 | &g_clockBcd+0xE | m | FUN_0003d33c | FUN_0001af68 | ClearProd / ClearEvents / Set Time |
| 0x0065 | 4 | sp sp->g_runClock+0x3/g_runClock+0x2 | m | FUN_000403d0 | FUN_0003add4 | Set Time / ClearProd / ClearEvents / Start AutoTest... / (OK) Test 59.S1 |
| 0x0069 | 4 | sp sp->g_runClock+0xA/g_runClock+0x7 | m | RunTime69_Load | RunTime69_Save | ClearProd / ClearEvents |
| 0x006D | 4 | sp sp->g_runClock+0x12/g_runClock+0xF | m | FUN_0004005c | FUN_0003a524 | ClearProd / ClearEvents |
| 0x0071 | 2 | sp sp->g_runClock+0x16/g_stateFlags+0x4 | m | FUN_00040ee4 | FUN_0004ddcc | ClearProd / ClearEvents |
| 0x00A0 | 0x30 | sp->g_invStatus+0x32/g_yearRecIdx+0x1C | m |  | Energy_ClearToday | ClearProd / ClearEvents / Set Time / Start AutoTest... / (OK) Test 59.S1 |
| 0x00D0 | 0x3E | sp->g_yearRecIdx+0x20 | m |  | Energy_ClearMonth | Set Time / Start AutoTest... / (OK) Test 59.S1 / ClearProd / ClearEvents |
| 0x010E | 0x30 | sp->g_yearRecIdx+0x20/g_yearRecIdx+0x24 | m |  | Energy_ClearYear | Set Time / Start AutoTest... / (OK) Test 59.S1 / ClearProd / ClearEvents |
| 0x013E | 0x51/1 | &g_yearRecIdx 4 + sp->g_yearRecIdx | m | FUN_00040490 | Energy_ClearYears,FUN_0004ac24 | ClearProd / ClearEvents / Start AutoTest... / (OK) Test 59.S1 / Set Time |
| 0x018F | 4 | sp sp->g_yearRecIdx+0x4 | m | likely_PvEnergyTotal_Load | likely_PvEnergyTotal_Save | Start AutoTest... / (OK) Test 59.S1 / ClearProd / Set Time / ClearEvents |
| 0x0193 | 4 | sp sp->g_yearRecIdx+0x28 | m | likely_PvEnergyTotalBase_Load | likely_PvEnergyTotalBase_Save | Set Time / Start AutoTest... / (OK) Test 59.S1 / ClearProd / ClearEvents |
| 0x0197 | 4 | sp sp->g_yearRecIdx+0x34 | m | maybe_PvEnergyTodaySaved_Load | maybe_PvEnergyTodaySaved_Save | ClearProd / ClearEvents |
| 0x019B | 4 | sp sp->g_yearRecIdx+0xC | m | FUN_0003d71c | FUN_0004fea4 | Start AutoTest... / (OK) Test 59.S1 / ClearProd / Set Time / ClearEvents |
| 0x019F | 4 | sp sp->g_yearRecIdx+0x2C | m | EnergyTotalBBase_Load | EnergyTotalBBase_Save | Set Time / Start AutoTest... / (OK) Test 59.S1 / ClearProd / Testfail |
| 0x01A3 | 4 | sp sp->g_yearRecIdx+0x14 | m | EnergyTotalC_Load | EnergyTotalC_Save | Start AutoTest... / (OK) Test 59.S1 / ClearProd / Set Time / ClearEvents |
| 0x01A7 | 4 | sp sp->g_yearRecIdx+0x30 | m | EnergyTotalCBase_Load | EnergyTotalCBase_Save | Set Time / Start AutoTest... / (OK) Test 59.S1 / ClearProd / ClearEvents |
| 0x0650 | 1 | &g_txtParity+0x7C | m | FUN_000231e0 | FUN_0002315c,FUN_00049cec | ClearProd / ClearEvents / GridOVP / GridUVP / GridOFP |
| 0x0B00 | 1 | &g_sofarFc36Value+0x1 | m | FUN_00040c10 | FUN_000427f8,FUN_0004ac7c |  |
| 0x0B01 | 0x64/[g_sofarFc36Value+0x1] | &g_menu+0x580 | m | FUN_00040c10 | FUN_000427f8,FUN_0004ac7c |  |
| 0x1000 | 1/5 | &g_taskAlive+0x1C |  | FUN_0004d944 | FUN_0003a4c8 | Set Time / ClearProd / ClearEvents |
| 0x1001 | 4 | &g_taskAlive+0x1D |  |  | FUN_0004d98c | Set Time |
| 0x107D | 1/5 | &g_taskAlive+0x2D |  | FUN_0001c4dc | FUN_0003a480 | ClearProd / ClearEvents |
| 0x107E | 4 | &g_taskAlive+0x2E |  |  | FUN_00049a1c | ClearProd / ClearEvents |
| 0x10BE | 1/5 | &g_taskAlive+0x38 |  | FUN_0002310c | EeRec10BE_Save | ClearProd / ClearEvents |
| 0x10BF | 4 | &g_taskAlive+0x39 |  |  | EeRec10BE_Count | ClearProd / ClearEvents |
| 0x1301 | 2 | 4 + sp 4 + sp->g_antiRefluxEn/g_hardRefluxEn | m | FUN_0003d49c | AntiReflux_SaveAll |  |
| 0x1303 | 1 | &g_antiRefluxEn | m | FUN_0003d49c | AntiReflux_SaveAll |  |
| 0x1304 | 2 | sp sp->g_antiRefluxEn/g_hardRefluxEn | m | FUN_0003d49c | AntiReflux_SaveAll |  |
| 0x1306 | 1 | &g_hardRefluxEn | m | FUN_0003d49c | AntiReflux_SaveAll |  |
| 0x1307 | 1 | &g_meterCtrl | m | FUN_0003d49c | AntiReflux_SaveAll |  |
| 0x130A | 1 | &maybe_g_nightlyJumpDone | m | Ee_Load130A | Ee_Save130A |  |
| 0x130B | 2 | sp sp->g_ctpvScale | m | FUN_000400ec | CtpvScale_Save |  |
| 0x130D | 4 | &g_peakShave | m | FUN_00040dc4 | PeakShave_Save | Auto Mode / ClearProd / ClearEvents |
| 0x1311 | 1 | &g_ctDirection | m | CtDirection_Load | CtDirection_Save |  |
| 0x1380 | 0xC | &g_rs485Cfg | m | FUN_00040ca8 | Rs485Cfg_Save | Baudrate / Parity / Databits / Stopbits |
| 0x1398 | 2 | &g_cmd104Value | m | Cmd104Value_Load | PassiveCmd104_Save |  |
| 0x13A0 | 6 | &maybe_g_forceChargeState | m | FUN_0003d370 | Ee_Save13A0 |  |
| 0x13B1 | 2 | sp sp->g_ctCalib | m | FUN_0003d3d0 | CtCalib_Save |  |
| 0x13B3 | 8 | &g_energyCalib | m | FUN_0003df90 | EnergyCalib_Save |  |
| 0x13BB | 1 | &g_forceChargeEn | m | ForceChargeEn_Load | ForceChargeEn_Save |  |
| 0x13BC | 1 | &g_forceChargeDue | m | Ee_Load13BC | Ee_Save13BC |  |
| 0x13BD | 1 | &g_pccCfg | m | Pcc_LoadAll | Pcc_SaveFlags |  |
| 0x13BF | 1 | &g_pccCfg+0x7 | m | Pcc_LoadAll | Pcc_SaveDeviceType |  |
| 0x13C0 | 1 | &g_pccCfg+0x3 | m | Pcc_LoadAll | Pcc_SaveExportLimit |  |
| 0x13C2 | 1 | &g_pccCfg+0x4 | m | Pcc_LoadAll | Pcc_SaveImportLimit |  |
| 0x13C4 | 1 | &g_pccCfg+0x5 | m | Pcc_LoadAll | Pcc_SaveLimitTime |  |
| 0x13C6 | 1 | &g_pccCfg+0x6 | m | Pcc_LoadAll | Pcc_SaveProtectTime |  |
| 0x13C8 | 1 | &g_pccCfg+0x49 | m | Pcc_LoadAll | Pcc_Save49 |  |
| 0x13C9 | 1 | &g_pccCfg+0xA | m | Pcc_LoadAll | Pcc_SaveState |  |
| 0x13CA | 1 | &g_pccCfg+0x2C | m | Pcc_LoadAll | Pcc_Save2C |  |
| 0x13CB | 1 | &g_pccCfg+0xF | m | Pcc_LoadAll | Pcc_Save0F |  |
| 0x13CC | 1 | &g_pccCfg+0x1 | m | Pcc_LoadAll | Pcc_Save01 |  |
| 0x13CD | 1 | &g_pccCfg+0x2 | m | Pcc_LoadAll | Pcc_Save02 |  |
| 0x13CE | 1 | &g_pccCfg+0x16 | m | Pcc_LoadAll | Pcc_SaveTime0 |  |
| 0x13CF | 1 | &g_pccCfg+0x15 | m | Pcc_LoadAll | Pcc_SaveTime0 |  |
| 0x13D0 | 1 | &g_pccCfg+0x14 | m | Pcc_LoadAll | Pcc_SaveTime0 |  |
| 0x13D1 | 1 | &g_pccCfg+0x12 | m | Pcc_LoadAll | Pcc_SaveTime0 |  |
| 0x13D2 | 1 | &g_pccCfg+0x11 | m | Pcc_LoadAll | Pcc_SaveTime0 |  |
| 0x13D3 | 1 | &g_pccCfg+0x10 | m | Pcc_LoadAll | Pcc_SaveTime0 |  |
| 0x13D4 | 1 | &g_pccCfg+0x1D | m | Pcc_LoadAll | Pcc_SaveTime1 |  |
| 0x13D5 | 1 | &g_pccCfg+0x1C | m | Pcc_LoadAll | Pcc_SaveTime1 |  |
| 0x13D6 | 1 | &g_pccCfg+0x1B | m | Pcc_LoadAll | Pcc_SaveTime1 |  |
| 0x13D7 | 1 | &g_pccCfg+0x19 | m | Pcc_LoadAll | Pcc_SaveTime1 |  |
| 0x13D8 | 1 | &g_pccCfg+0x18 | m | Pcc_LoadAll | Pcc_SaveTime1 |  |
| 0x13D9 | 1 | &g_pccCfg+0x17 | m | Pcc_LoadAll | Pcc_SaveTime1 |  |
| 0x13DA | 1 | &g_pccCfg+0x24 | m | Pcc_LoadAll | Pcc_SaveTime2 |  |
| 0x13DB | 1 | &g_pccCfg+0x23 | m | Pcc_LoadAll | Pcc_SaveTime2 |  |
| 0x13DC | 1 | &g_pccCfg+0x22 | m | Pcc_LoadAll | Pcc_SaveTime2 |  |
| 0x13DD | 1 | &g_pccCfg+0x20 | m | Pcc_LoadAll | Pcc_SaveTime2 |  |
| 0x13DE | 1 | &g_pccCfg+0x1F | m | Pcc_LoadAll | Pcc_SaveTime2 |  |
| 0x13DF | 1 | &g_pccCfg+0x1E | m | Pcc_LoadAll | Pcc_SaveTime2 |  |
| 0x13E0 | 1 | &g_pccCfg+0x2B | m | Pcc_LoadAll | Pcc_SaveTime3 |  |
| 0x13E1 | 1 | &g_pccCfg+0x2A &g_pccCfg+0x34 | m | Pcc_LoadAll | Pcc_SaveTime3,Pcc_SaveTime5 |  |
| 0x13E2 | 1 | &g_pccCfg+0x29 | m | Pcc_LoadAll | Pcc_SaveTime3 |  |
| 0x13E3 | 1 | &g_pccCfg+0x27 | m | Pcc_LoadAll | Pcc_SaveTime3 |  |
| 0x13E4 | 1 | &g_pccCfg+0x26 | m | Pcc_LoadAll | Pcc_SaveTime3 |  |
| 0x13E5 | 1 | &g_pccCfg+0x25 | m | Pcc_LoadAll | Pcc_SaveTime3 |  |
| 0x13E6 | 1 | &g_pccCfg+0x33 | m | Pcc_LoadAll | Pcc_SaveTime4 |  |
| 0x13E7 | 1 | &g_pccCfg+0x32 | m | Pcc_LoadAll | Pcc_SaveTime4 |  |
| 0x13E8 | 1 | &g_pccCfg+0x31 | m | Pcc_LoadAll | Pcc_SaveTime4 |  |
| 0x13E9 | 1 | &g_pccCfg+0x2F | m | Pcc_LoadAll | Pcc_SaveTime4 |  |
| 0x13EA | 1 | &g_pccCfg+0x2E | m | Pcc_LoadAll | Pcc_SaveTime4 |  |
| 0x13EB | 1 | &g_pccCfg+0x2D | m | Pcc_LoadAll | Pcc_SaveTime4 |  |
| 0x13EC | 1 | &g_pccCfg+0x3A | m | Pcc_LoadAll | Pcc_SaveTime5 |  |
| 0x13ED | 1 | &g_pccCfg+0x39 | m | Pcc_LoadAll | Pcc_SaveTime5 |  |
| 0x13EE | 1 | &g_pccCfg+0x38 | m | Pcc_LoadAll | Pcc_SaveTime5 |  |
| 0x13EF | 1 | &g_pccCfg+0x36 | m | Pcc_LoadAll | Pcc_SaveTime5 |  |
| 0x13F0 | 1 | &g_pccCfg+0x35 | m | Pcc_LoadAll | Pcc_SaveTime5 |  |
| 0x13F2 | 1 | &g_pccCfg+0x41 | m | Pcc_LoadAll | Pcc_SaveTime6 |  |
| 0x13F3 | 1 | &g_pccCfg+0x40 | m | Pcc_LoadAll | Pcc_SaveTime6 |  |
| 0x13F4 | 1 | &g_pccCfg+0x3F | m | Pcc_LoadAll | Pcc_SaveTime6 |  |
| 0x13F5 | 1 | &g_pccCfg+0x3D | m | Pcc_LoadAll | Pcc_SaveTime6 |  |
| 0x13F6 | 1 | &g_pccCfg+0x3C | m | Pcc_LoadAll | Pcc_SaveTime6 |  |
| 0x13F7 | 1 | &g_pccCfg+0x3B | m | Pcc_LoadAll | Pcc_SaveTime6 |  |
| 0x13F8 | 1 | &g_pccCfg+0x48 | m | Pcc_LoadAll | Pcc_SaveTime7 |  |
| 0x13F9 | 1 | &g_pccCfg+0x47 | m | Pcc_LoadAll | Pcc_SaveTime7 |  |
| 0x13FA | 1 | &g_pccCfg+0x46 | m | Pcc_LoadAll | Pcc_SaveTime7 |  |
| 0x13FB | 1 | &g_pccCfg+0x44 | m | Pcc_LoadAll | Pcc_SaveTime7 |  |
| 0x13FC | 1 | &g_pccCfg+0x43 | m | Pcc_LoadAll | Pcc_SaveTime7 |  |
| 0x13FD | 1 | &g_pccCfg+0x42 | m | Pcc_LoadAll | Pcc_SaveTime7 |  |
| 0x13FE | 1 | &g_pccCfg+0x50 | m | Pcc_LoadAll | Pcc_Save13FE |  |
| 0x2000 | 1 | &g_key+0x1 | m | FUN_00034674,FUN_0003ac5c | FUN_000272c8,FUN_00034674,FUN_0003ac5c,FUN_00059264 | SD Card Fault! / Start Update / /ES3000firmware/ARM.hex / /ES3000firmware/ARM.bin / Updating ARM... |
| 0x2020 | 2 | &g_timingCfg+0x24 | m |  | FUN_0003d7ac,FUN_0004f8f8 |  |
| 0x2022 | 2 | &g_timingCfg+0x28 | m |  | FUN_0003d7ac,FUN_0004f8f8 |  |
| 0x2228 | 0x28 | &g_energyStats+0x28 | m |  | Energy_Update,FUN_0003a324,FUN_00052ec4 |  |
| 0x2250 | 0x28 | &g_energyStats+0x50 0x10004D10 (268455184) | m | Energy_Load | Energy_Update,FUN_00039b7c,FUN_0003a394,FUN_00052ec4 |  |
| 0x2278 | 0x28 | &g_energyStats+0x78 | m |  | Energy_Update,FUN_0003a394,FUN_00052ec4 |  |
| 0x22A0 | 0x28 | &g_energyStats+0xA0 | m |  | Energy_Update,FUN_00052ec4 |  |
| 0x3FF0 |  |  | m |  |  |  |
| 0x3FF8 | 8 | "P01651951.1301.1325" |  |  | Eeprom_WriteFwStamp | P01651951.1301.1325 |
| 0x3FFC |  |  | m |  |  |  |
| 0x7FFE | 2 | sp |  | FUN_00022414 | FUN_00022414 |  |
| (160 + 2*?r0) | 2 | sp->g_yearRecIdx+0x4/g_yearRecIdx+0xC |  |  | FUN_00023870 | ClearProd / ClearEvents |
| (160 + 2*r4) | 2 | sp sp->g_yearRecIdx+0x1C |  | FUN_00040410 | FUN_0005009c |  |
| (160 + 2*r7) | 2 | 8 + sp->g_ledMode2+0xC/g_productSN+0xFC |  |  | FUN_0004a5a8 | ClearProd / ClearEvents |
| (16544 + 2*?r0) | 2 | sp->g_yearRecIdx+0x4/g_yearRecIdx+0xC |  |  | FUN_00023870 | ClearProd / ClearEvents |
| (16544 + 2*r4) | 2 | sp sp->g_yearRecIdx+0x1C |  | FUN_00040410 | FUN_0005009c |  |
| (16544 + 2*r7) | 2 | 8 + sp->g_ledMode2+0xC/g_productSN+0xFC |  |  | FUN_0004a5a8 | ClearProd / ClearEvents |
| (16590 + 2*?r0) | 2 | 8 + sp->g_ledMode2+0xC/g_productSN+0xFC sp->g_yearRecIdx+0x4/g_yearRecIdx+0xC |  |  | FUN_00023870,FUN_0004a5a8 | ClearProd / ClearEvents |
| (16592 + 2*r4) | 2 | sp sp->g_yearRecIdx+0x20/g_yearRecIdx+0x24 |  | FUN_000401d0 | FUN_00036cf4 |  |
| (16650 + 4*?r0) | 4 | 8 + sp->g_ledMode2+0xC/g_productSN+0xFC sp->g_yearRecIdx+0x4/g_yearRecIdx+0xC |  |  | FUN_00023870,FUN_0004a5a8 | ClearProd / ClearEvents |
| (16654 + 4*r4) | 4 | sp sp->g_yearRecIdx+0x24 |  | FUN_0004030c | FUN_00036e44 |  |
| (206 + 2*?r0) | 2 | 8 + sp->g_ledMode2+0xC/g_productSN+0xFC sp->g_yearRecIdx+0x4/g_yearRecIdx+0xC |  |  | FUN_00023870,FUN_0004a5a8 | ClearProd / ClearEvents |
| (208 + 2*r4) | 2 | sp sp->g_yearRecIdx+0x20/g_yearRecIdx+0x24 |  | FUN_000401d0 | FUN_00036cf4 |  |
| (20992 + 36*r4) | 0x24 | 268459664 + 36*r4->g_timingCfg+0x24/g_timingCfg+0x28 268459664 + 36*r4->g_timingCfg/g_timingCfg+0x6 4 + sp->g_timingCfg+0x24/g_timingCfg+0x28 |  | FUN_0003d7ac | FUN_0003d7ac,WorkMode_Set | Auto Mode / ClearProd / ClearEvents |
| (24592 + 2*r4) | 2 | 537379402 + 6*r4->g_timingCfg+0x24/g_timingCfg+0x28 537379402 + 6*r4->g_timingCfg/g_timingCfg+0x6 |  | FUN_0003d7ac | FUN_0003d7ac,WorkMode_Set | Auto Mode / ClearProd / ClearEvents |
| (24608 + 2*r4) | 2 | 537379438 + 4*r4->g_timingCfg+0x24/g_timingCfg+0x28 |  | FUN_0003d7ac |  |  |
| (25088 + 40*r4) | 0x28 | 268456452 + 40*r4 268456452 + 40*r4->g_energyStatsDate 268456692 + 40*r4->g_ledMode2+0xB |  | Energy_Load | Energy_Load,FUN_0001c2c4,FUN_00049b8c | ClearProd / ClearEvents / SD Card Fault! / Start Update / /ES3000firmware/ARM.hex |
| (266 + 4*?r0) | 4 | 8 + sp->g_ledMode2+0xC/g_productSN+0xFC sp->g_yearRecIdx+0x4/g_yearRecIdx+0xC |  |  | FUN_00023870,FUN_0004a5a8 | ClearProd / ClearEvents |
| (270 + 4*r4) | 4 | sp sp->g_yearRecIdx+0x24 |  | FUN_0004030c | FUN_00036e44 |  |
| (4608 + 36*r4) | 0x24 | 268459664 + 36*r4->g_timingCfg+0x24/g_timingCfg+0x28 268459664 + 36*r4->g_timingCfg/g_timingCfg+0x6 4 + sp->g_timingCfg+0x24/g_timingCfg+0x28 |  | FUN_0003d7ac | FUN_0003d7ac,WorkMode_Set | Auto Mode / ClearProd / ClearEvents |
| (8208 + 2*r4) | 2 | 537379402 + 6*r4->g_timingCfg+0x24/g_timingCfg+0x28 537379402 + 6*r4->g_timingCfg/g_timingCfg+0x6 |  | FUN_0003d7ac | FUN_0003d7ac,WorkMode_Set | Auto Mode / ClearProd / ClearEvents |
| (8224 + 2*r4) | 2 | 537379438 + 4*r4->g_timingCfg+0x24/g_timingCfg+0x28 |  | FUN_0003d7ac |  |  |
| (8704 + 40*r4) | 0x28 | 268456452 + 40*r4 268456452 + 40*r4->g_energyStatsDate 268456692 + 40*r4->g_ledMode2+0xB |  | Energy_Load | Energy_Load,FUN_0001c2c4,FUN_00049b8c | ClearProd / ClearEvents / SD Card Fault! / Start Update / /ES3000firmware/ARM.hex |
| (?r0) | 0xC/6/8 | &g_menu+0x560 &g_taskAlive+0x21 &g_taskAlive+0x32 &g_taskAlive+0x3D ?r1 |  | FUN_0001be64,FUN_0001c4dc,FUN_0002310c,FUN_0003dc8c,FUN_0003e47c,EventLogRec_Read,FUN_0004d944 | FUN_00049a1c,EeRec10BE_Count,FUN_0004d8f4,FUN_0004d98c | ClearProd / ClearEvents / Set Time |
| (r5) | 0xA/4 | ?r0 ?r0->g_txtParity+0x7C sp sp->g_stateFlags+0x1C/g_stateFlags+0x1E |  | FUN_000231e0,FUN_00040490 | FUN_00049cec,FUN_0004abf0 | GridOVP / GridUVP / GridOFP / GridUFP / BatOVP |
| (r6) | 4 | ?r1 |  |  | FUN_0004aba0 |  |
