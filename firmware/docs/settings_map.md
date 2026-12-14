| screen | texts | min | max | dec | unit | initial value | apply | apply stores | EEPROM |
|---|---|---|---|---|---|---|---|---|---|
| Menu_PeakShaveThresh | Peak Shaving Mode / Discharge Threshold | 0x64 | 0x9c4 | 0 | 0x29cd8 | [g_peakShave] | PeakShave_Apply | g_peakShave=[g_numEdit+0x8]; g_peakShave+0x2=[g_numEdit+0x8] |  |
| Menu_BatCapacity | Battery Capacity | 1 | 0x3e7 | 0 |  | [g_batteryTypeSetting+0x2] | Bat_ApplyCapacity | g_batteryTypeSetting+0x2=[g_numEdit+0x8] |  |
| Menu_BatDischargeDepth | Discharge Depth | 0 | 0x50 | 0 | EPS | [g_bms+0x14] | BatPctPair_Apply | g_batteryTypeSetting+0x14=[g_numEdit+0x8]; g_batteryTypeSetting+0x12=[g_numEdit+0x8] |  |
| Menu_BatMaxDischargeA | Max Discharge(A) | 0 | 0x1b58 | 2 |  | [g_batteryTypeSetting+0xE] | Bat_ApplyMaxDischargeA | g_batteryTypeSetting+0xE=[g_numEdit+0x8] |  |
| Menu_BatOverVProt | Over(V)Protection | [g_batteryTypeSetting+0x6] | 0x251 | 1 |  | [g_batteryTypeSetting+0xA] | Bat_ApplyOverVProt | g_batteryTypeSetting+0xA=[g_numEdit+0x8] |  |
| Menu_BatMaxChargeA | Max Charge(A) | 0 | 0x1964 | 2 |  | [g_batteryTypeSetting+0x8] | Bat_ApplyMaxChargeA | g_batteryTypeSetting+0x8=[g_numEdit+0x8] |  |
| Menu_BatMaxChargeV | Max Charge(V) | 1 + [g_batteryTypeSetting+0xC] | -1 + [g_batteryTypeSetting+0xA] | 1 |  | [g_batteryTypeSetting+0x6] | Bat_ApplyMaxChargeV | g_batteryTypeSetting+0x6=[g_numEdit+0x8] |  |
| Menu_BatMinDischargeV | Min Discharge(V) | 1 + [g_batteryTypeSetting+0x10] | -1 + [g_batteryTypeSetting+0x6] | 1 |  | [g_batteryTypeSetting+0xC] | Bat_ApplyMinDischargeV | g_batteryTypeSetting+0xC=[g_numEdit+0x8] |  |
| Menu_BatLowVProt | Low(V)Protection | 0x1a9 | -1 + [g_batteryTypeSetting+0xC] | 1 |  | [g_batteryTypeSetting+0x10] | Bat_ApplyLowVProt | g_batteryTypeSetting+0x10=[g_numEdit+0x8] |  |
| Menu_BatEmptyV | Empty Discharged(V) | 0x109a | -1 + [g_batteryTypeSetting+0x18] | 2 |  | [g_batteryTypeSetting+0x16] | Bat_ApplyEmptyV | g_batteryTypeSetting+0x16=[g_numEdit+0x8] |  |
| Menu_BatFullV | Full Charged(V) | 1 + [g_batteryTypeSetting+0x16] | 0x1702 | 2 |  | [g_batteryTypeSetting+0x18] | Bat_ApplyFullV | g_batteryTypeSetting+0x18=[g_numEdit+0x8] |  |
| BatPctPair_Apply |  | [g_numEdit+0x8] |  |  |  | [g_numEdit+0x8] | BatDischargeDepth_Back | g_navSel=-1 + [g_navSel] |  |
| PeakShave_Apply |  |  |  |  |  | [g_peakShave+0x2] | Menu_Back | g_navSel=-1 + [g_navSel]; g_navScr=-1 + [g_navScr]; g_curScreen=[268456360 + 4*[g_navScr]] |  |
| Menu_LogicInterface | Logic interface | 0 | 1 | 0 |  | 0 | LogicIf_Ok | g_logicIf=0x55; g_logicIf=0xaa | 0x003A/1 |
| Menu_EpsModeCtrl | EPS Mode Control | 0 | 1 | 0 |  | 0 | EpsMode_Ok | g_epsMode=0xaa | 0x0035/1 |
| Menu_MeterCtrl | Meter Control | 0 | 1 | 0 |  | 0 | MeterCtrl_Apply | g_meterCtrl=0xaa; g_stateByte_10001518+0x5=?r1; g_meterPowerW=0; g_meterScale+0xC=1; g_stateFlags+0x1A=5; g_meterType=0; g_unk_2007c17c=0 | 0x1301/2, 0x1303/1, 0x1304/2, 0x1306/1, 0x1307/1 |
| Menu_AntiRefluxCtrl | Anti Reflux Control | 0 | 1 | 0 |  | 0 | AntiReflux_ApplyEnable | g_antiRefluxEn=[g_numEdit+0x8] | 0x1301/2, 0x1303/1, 0x1304/2, 0x1306/1, 0x1307/1 |
| Menu_RefluxPower | Reflux Power | 0 | 0xc1c | 0 | 0x30b48 | [g_antiRefluxPower] | AntiReflux_ApplyPower | g_antiRefluxPower=[g_numEdit+0x8] | 0x1301/2, 0x1303/1, 0x1304/2, 0x1306/1, 0x1307/1 |
| Menu_CtCalibration |  | ?r0@34 | 0x12c | 0 | 0x30e38 | [g_ctCalib] | CtCalib_Ok | g_ctCalib=[g_numEdit+0x8] | 0x13B1/2 |
| Menu_CtDirection | CT Direction | 0 | 1 |  | CTA | [g_ctDirection] | CtDir_Apply | g_uiPeriodicFn=0; g_sysFlags_2007c14a=[g_sysFlags_2007c14a]; g_ctDirection=[g_numEdit+0x8] | 0x1311/1 |
| Menu_EpsChangeoverTime | Set EPS Changeover Time | 1 | 0x258 | 0 |  | [g_epsChangeoverTime] | EpsChangeover_Apply | g_epsChangeoverTime=[g_numEdit+0x8] | 0x0038/2 |
| Menu_ForceChargeTime | Set ForceChargeTime | [g_forceChargeTimeEdit+0x2] | [g_forceChargeTimeEdit+0x4] | 0 | [g_forceChargeTimeEdit+0x8] | [g_forceChargeTime] | ForceChargeTime_Apply |  | 0x2020/2, 0x2022/2 |
| Menu_ForceChargeEn | Set ForceCharge Enable | 0 | 1 | 0 |  | 0 | ForceCharge_ApplyEnable | g_forceChargeEn=0xaa | 0x13BB/1 |
| Menu_PccImportLimit | current import limit | 1 | 0x64 | 0 | 0x32248 | [g_pccCfg+0x4] | Pcc_ApplyImportLimit | g_pccCfg+0x4=[g_numEdit+0x8] | 0x13C2/1 |
| Menu_PccLimitTime | current limit time | 1 | 0xff | 0 | 0x32334 | [g_pccCfg+0x5] | Pcc_ApplyLimitTime | g_pccCfg+0x5=[g_numEdit+0x8] | 0x13C4/1 |
| Menu_PccExportLimit | current export limit | 1 | 0x64 | 0 | 0x32420 | [g_pccCfg+0x3] | Pcc_ApplyExportLimit | g_pccCfg+0x3=[g_numEdit+0x8] | 0x13C0/1 |
| Menu_PccProtectTime | current protect time | 1 | 0xff | 0 | 0x3250c | [g_pccCfg+0x6] | Pcc_ApplyProtectTime | g_pccCfg+0x6=[g_numEdit+0x8] | 0x13C6/1 |
| Menu_PccDeviceType | Device type | 0 | 1 | 0 |  | 0 | Pcc_ApplyDeviceType | g_pccCfg+0x7=[g_numEdit+0x8]; g_pccCfg+0x7=0 | 0x13BF/1 |
| Menu_PccLimitBit | PCC Limit bit | 0 | 1 | 0 |  | ?r0@92 | Pcc_ApplyLimitBit | g_pccCfg=?r0@18; g_pccCfg=[g_pccCfg]; g_pccCfg+0xD=1 | 0x13BD/1 |
| Menu_PccLockEnable | Lock enable bit | 0 | 1 | 0 |  | ?r0@92 | Pcc_ApplyLockEnable | g_pccCfg=?r0@26; g_pccCfg=[g_pccCfg] | 0x13BD/1 |
| Menu_PccLockFlagClear | Lock flag bit cleared | 0 | 1 | 0 |  | 0 | Pcc_ApplyLockFlagClear | g_pccCfg+0x9=1; g_pccCfg+0x9=0 |  |
| Menu_PccResetFlag | Reset flag bit | 0 | 1 | 0 |  | ?r0@9A | Pcc_ApplyResetFlag | g_pccCfg=?r0@40; g_pccCfg+0x8=1; g_pccCfg=?r0@58; g_pccCfg+0x8=0 |  |
| Menu_HardAntiRefluxCtrl | Hard Anti Reflux Control | 0 | 1 | 0 |  | 0 | AntiReflux_ApplyHardEnable | g_hardRefluxEn=[g_numEdit+0x8] | 0x1301/2, 0x1303/1, 0x1304/2, 0x1306/1, 0x1307/1 |
| Menu_HardRefluxPower | Hard Reflux Power | 0 | 0xc1c | 0 | 0x32be4 | [g_hardRefluxPower] | AntiReflux_ApplyHardPower | g_hardRefluxPower=[g_numEdit+0x8] | 0x1301/2, 0x1303/1, 0x1304/2, 0x1306/1, 0x1307/1 |
| Menu_CtpvScale | CTpv Scale Factor | 0x64 | 0x1f4 | 2 | 0x32e08 | [g_ctpvScale] | Ctpv_ApplyScale | g_ctpvScale=[g_numEdit+0x8] | 0x130B/2 |
| Menu_SetCountry | CEI0-21 Internal | 0 | 0x81 | 0 |                     ... | [g_countryCode] | Country_ApplyCode | g_countryCode=r4 | 0x0028/1 |
| Menu_CommAddr | Communication Addr. | 1 | 0x63 | 0 |  | [g_modbusAddr] | Comm_ApplyAddr | g_sysFlags+0x1=16 + [g_sysFlags+0x1]; g_modbusAddr=[g_numEdit+0x8] | 0x0029/1 |
| Menu_CommBaud | Baudrate | 0 | 4 | 0 |  | 3 | Comm_ApplyBaud | g_rs485Cfg=0x2580; g_rs485Cfg=0x4b00; g_rs485Cfg=0x9600; g_rs485Cfg=0xe100; g_rs485Cfg=0x1c200 | 0x1380/0xC |
| Menu_CommDataBits | Databits | 5 | 8 | 0 |  | 5 + [g_rs485Cfg+0x5] | Comm_ApplyDataBits | g_rs485Cfg+0x5=0; g_rs485Cfg+0x5=1; g_rs485Cfg+0x5=2; g_rs485Cfg+0x5=3 | 0x1380/0xC |
| Menu_CommParity | Parity | 0 | 2 | 0 |  | [g_rs485Cfg+0x4] | Comm_ApplyParity | g_rs485Cfg+0x4=0; g_rs485Cfg+0x4=1; g_rs485Cfg+0x4=2 | 0x1380/0xC |
| Menu_CommStopBits | Stopbits | 1 | 2 | 0 |  | 1 + [g_rs485Cfg+0x6] | Comm_ApplyStopBits | g_rs485Cfg+0x6=0; g_rs485Cfg+0x6=1 | 0x1380/0xC |
