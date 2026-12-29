# Front-panel menu system

Found 2026-11-27 (session 4) from Task06, `menumap` (a tool of the [initial decompilation](../../docs/initial_decompilation/tools.md)) and the
decompressed RAM init data.

## How it works
- **Keys** (Task05) wake Task06, which calls `g_menu[g_menuSel].<key>()`:
  key 2 -> `.ok`, 1 -> `.back`, 4 -> `.up`, 8 -> `.down` (`g_menuSel` clamped to 0..63).
- `g_menu` (`0x100008C8`): 64 records of 20 bytes, one per **line of the current list**:
  `{ ok, back, up, down, text }`. `text` is the line's text for the current language
  (`table[g_language]`). Up/Down of a list is usually `Menu_ListUpDown` (0x340D8: moves
  `g_menuSel`, pages of 9 lines, redraws from `g_menu[].text`); unused keys are `Menu_Nop` (`bx lr`).
- A **screen function** ("installer") sets `g_menuSel = 0`, `g_menuLast = lines - 1`, fills
  `g_menu[0..last]`, clears and draws the screen (`LCD_Clear`, `Menu_DrawLine`, `LCD_DrawText`).
- **Navigation stack**: an OK handler pushes `g_menuSel` on `g_navSel` and `g_curScreen` on
  `g_navScr` (each a struct of a depth byte and up to 9 entries), then opens the next
  screen. Back (`Menu_Back`) pops them. Task06 resets both depths at start-up and on the menu
  timeout.
- **Password gate**: the handler stores the target screen in `g_pwdOkScreen` (and a fallback in
  `g_pwdCancelScreen`), then calls `Menu_Password` (0x28518; digits in `g_pwdDigits`, drawn with
  `LCD_PutGlyph`).
- Semaphore timeout in Task06 (OS_TIMEOUT 10) with the "in menu" flag set -> back to `Screen_Home`.
- **Texts**: every UI string is a 10-pointer table in initialised RAM (`[0]` Chinese GB2312,
  `[1]` English, `[2]` Italian, `[3]` German, ...; the language comes from `g_language`). Lists
  use arrays of these tables (stride 40 bytes). `table.py <addr> "x:T" -n N` prints them, and
  dis/menumap show `txt"English"` next to such addresses.

## Community Edition: wrap-around
- Up on the first line of a selection list goes to the last line, Down on the last line to the
  first. The list key handlers do it themselves (`CE_WRAP_TO_LAST` / `CE_WRAP_TO_FIRST` in
  `include/menu.h`).
- Most lists give their first line `Menu_Nop` for Up and their last line `Menu_Nop` for Down.
  Task06 therefore asks `CE_MenuEdgeKey` (`gcc/port/ce_menu.c`) first: for such a key on a list
  that uses one of the wrapping handlers it runs that handler instead.
- A new list wraps when its handler has the two macros and is in `k_wrapHandlers`.

## Tree (V360, from `menumap.py --tree`)
```
Screen_Home (0x2B34C)
  back -> Menu_Main (0x2EA64) "Enter Setting" list, texts at 0x2007CAD0:
    0 Enter Setting      -> Menu_Settings (0x301BC)
    1 Event List         -> Menu_EventList (0x2707C)
    2 System Information -> Menu_SystemInfo (0x341D0)
    3 Software Update    -> Menu_Password -> Menu_PasswordCheck -> Menu_Update: Update(PCS) (ArmUpdate_Start), Update(BAT) (Menu_StartBmsUpdate)
          (Community Edition from 1.2 on: the first line reads "Update(This Inverter)")
          (Community Edition: OK on Update(PCS) is CE_Update_Start; it shows the question
           "skip / force DSP update" when the file on the card is a Community Edition image
           and the DSPs already run its DSP version, else it calls ArmUpdate_Start at once)
          (Community Edition from 1.8 on: before that, two warning pages when the file the boot loader
           installs is missing or empty, CE_UpdWarn_Show)
          (Community Edition from 4.0: and when the files, read completely by CE_Update_Content, are damaged,
           cannot be read or differ; Back during the reading returns to the menu)
          (Community Edition: rows 0, 1 and 6..8 of the update screen carry its hints,
           CE_Update_DrawHint / CE_Update_DspFailNote in gcc/port/ce_menu.c)
    4 Energy Statistic   -> Menu_EnergyStat (0x2F740)
    5 Community Extras   -> CE_Extras (Community Edition only, gcc/port/ce_menu.c)
        0 Pause Battery Current -> CE_PauseMenu (Pause / Resume)
        1 Easy Password Entry -> CE_PwdMenu
            0 Remember Password -> Menu_Password -> CE_Pwd_Store
            1 Forget Password
        2 Pylontech Batteries -> CE_PylMenu (at the right of the lines: whether Cell Volt Protection, Cell Temp
          Protection and Soft Charge are on, and the Discharge Depth in use)
            0 Stack Details -> CE_Pyl_Show (4 pages, live; OK on page 1 -> CE_Ms_Open: Module State, 0x372 counts and CE_BatMsg,
              live; OK there -> CE_Mod_Open(1), Back to Module State, Back to page 1; the same from the home screen)
            1 Per-Module Details -> CE_Mod_Show (list of the modules, OK -> 2 pages of a module, OK -> status;
              29-bit CAN requests only while open, or when a Modbus client asks: register 0x1300)
            2 Cell Volt Protection -> password -> CE_ProtMenu (Enable / Disable, Max / Min cell voltage)
              (the Over(V)Protection screen of a PYLON battery shows a hint: ON / OFF, where to set)
            3 Cell Temp Protection -> password -> CE_TempMenu (Enable / Disable, Min / Max charge temp)
            4 Soft Charge -> password -> CE_SoftMenu (Enable / Disable, Reduce current at,
              Recharge after)
            5 Low Battery Limits -> password -> CE_LowBat_AfterPassword (the editor itself: Discharge Depth on-grid and EPS, Force
              charge at SOC 5..15 %; Up / Down pick a line, OK changes its number, OK again CE_LowBat_Save; a depth above 80 % that is deeper than before asks first)
        3 SD Card Event Log -> CE_EvLogMenu (Enable / Disable)
        4 CAN 0x305 Values -> CE_Can305Menu (Enable / Disable)
        (CAN Monitor -> CE_Can_Show: only in a build with CE_CAN_MONITOR, here; the entries below move down one)
        5 Wi-Fi Module -> CE_WifiMenu
            0 Module Details -> CE_Wifi_Show (reads the module with AT commands; Down: passwords [pw])
            1 Wi-Fi Link -> password -> CE_WfLink (Cut the Link / Restore the Link)
            2 Updates by Wi-Fi -> password -> CE_WfUpd (Allow updates / Block updates)
        6 System Information -> CE_BuildInfo (4 pages, Down / Up;
              page 1 titled Build Information, with the free heap; page 2 Boot Loader: its version (1.0 / 2.0 by
              its CRC-32, else ?) and CRC-32 of 0x00000..0x17FFF, CE_BuildInfo_Boot; with an unknown one OK -> CE_BootSave:
              the boot loader to the SD card; page 3 Restarts: running for, last restart and uptime before it
              (CE_Rr_Step, from GPREG0..3 and RSID), RS485 bus guard count; pages 1..3 drawn on opening, not live;
              page 4 RS485: the statistics of gcc/port/ce_rs485.c, live (CE_Rs_Draw from Task08 every second),
              OK -> CE_Rs_Reset: all counters 0, carried out by Task07)
        7 Reboot Device  -> confirm -> CE_Reboot_Do

Menu_Settings (OK handler -> screen; [pw] = behind the password)
   Battery Parameter        Menu_Settings_OkBattery [pw] -> Menu_BatteryParam (0x29FCC, brand list)
        (Community Edition: Discharge Depth of a PYLON battery above 80 % asks: CE_Force_DepthAsk, OK -> BatDepth_Take.
         Max Charge(V), Over(V)Protection, for Dowell also Min Discharge(V): CE_Bat_DrawOverride, the battery's value, which
         replaces the setting; Max Charge(A), Max Discharge(A), every type with a BMS: CE_Bat_DrawLower, the lower one counts.
         A picked type shows CE_BatType_Message: OK leads to the parameter list, Back undoes the pick, CE_BatType_Undo; the stored type
         picked again keeps the stored Discharge Depth, CE_Force_KeepDepth)
   Work Mode Set            Settings_OkWorkMode -> Menu_WorkMode "Auto Mode"
        (Community Edition: the second line; in the original after Logic interface / Auto Test.
         "Timing Mode" -> CE_TimingMenu_Open, gcc/port/ce_menu.c: WorkMode_Set(2),
         then the overview CE_TmMenu (windows 1..3); OK on a window -> CE_TmWin: Window
         OFF / Charge / Discharge / Auto, Start, End, Power (digit editor per value), Save; Back cancels. Sofar's editor TimingEdit_Open is not used.
         6th line "Run Once Mode" (Community Edition, work mode 5) -> CE_RunOnceMenu_Open: CE_RoMenu, set up
         (Direction, Power, Time, Stop at SOC, Then: Standby / Back to <previous mode>, Start -> WorkMode_Set(5))
         or, while a run is on, the run with Stop. The names come from CE_WorkModeName: Sofar's g_txtWorkMode has 5 rows)
   Clear Energy Data        Settings_OkClearEnergy [pw] -> (action)
   Clear Events             Menu_ClearEvents
   Set Country              Menu_SetCountryLocked
   Set Communication        Settings_OkCommunication -> Menu_Communication "Communication Addr."
   Function To Set Country  Settings_OkSetCountry -> Menu_CountryUnlock
   Set Language             Menu_Language
   Set Time                 Menu_SetTime
   Set EPS Mode             Settings_OkEpsMode -> Menu_TwoLineSettings "EPS Mode Control"
   Logic interface          Settings_OkLogicIf -> Menu_LogicInterface
   Auto Test                Menu_Settings_OkAutoTest -> Menu_AutoTest   (only for g_countryCode 1, 15, 23, 32)
   CTpv Scale Factor        Settings_OkCtpvScale -> Menu_CtpvScale
   CT Direction             Menu_PasswordCtDir -> Menu_CtDirection
   Safety Param. Settings   Settings_OkSafetyParams [pw] -> (action)
   CT Calibration           Settings_OkCtCalib -> Menu_CtCalibration
   Anti Reflux (literal)    Menu_AntiRefluxFromTop -> Menu_AntiReflux   (g_countryCode 2 or 27, instead of Meter Control)
   Meter Control            Settings_OkMeterCtrl -> Menu_MeterCtrl (all other countries)
   PCC Limit Scheme Config  Settings_OkPcc -> Menu_Pcc
```
(Menu_Settings, matched in src\app\menu_screens.c, shows the exact conditions. Down on the
"Anti Reflux" line is Menu_Nop in the firmware.)

## Open
- Many leaf screens are named after their position (`Menu_TwoLineSettings`, `Menu_Communication`);
  `settings.md` and `settings_map.md` list what each editor stores.
