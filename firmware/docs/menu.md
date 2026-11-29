# Front-panel menu system

Found 2026-11-27 (session 4) from Task06, `tools\menumap.py` and the decompressed RAM init data.

## How it works
- **Keys** (Task05) wake Task06, which calls `g_menu[g_menuSel].<key>()`:
  key 2 -> `.ok`, 1 -> `.back`, 4 -> `.up`, 8 -> `.down` (`g_menuSel` clamped to 0..63).
- `g_menu` (`0x100008C8`): 64 records of 20 bytes, one per **line of the current list**:
  `{ ok, back, up, down, text }`. `text` is the line's text for the current language
  (`table[g_language]`). Up/Down of a list is usually `Menu_ListUpDown` (0x340D8: moves
  `g_menuSel`, pages of 9 lines, redraws from `g_menu[].text`); unused keys are `Menu_Nop` (`bx lr`).
- A **screen function** ("installer") sets `g_menuSel = 0`, `g_menuLast = lines - 1`, fills
  `g_menu[0..last]`, clears and draws the screen (`LCD_Clear`, `Menu_DrawLine`, `LCD_DrawText`).
- **Navigation stack**: an OK handler pushes `g_menuSel` on `g_navSelStack` and `g_curScreen` on
  `g_navScrStack` (each max 9, depths `g_navSelDepth` / `g_navScrDepth`), then opens the next
  screen. Back pops them. Task06 resets both depths at start-up and on the menu timeout.
- **Password gate**: the handler stores the target screen in `g_pwdOkScreen` (and a fallback in
  `g_pwdCancelScreen`), then calls `Menu_Password` (0x28518; digits in `g_pwdDigits`, drawn with
  `LCD_PutGlyph`).
- Semaphore timeout in Task06 (OS_TIMEOUT 10) with the "in menu" flag set -> back to `Screen_Home`.
- **Texts**: every UI string is a 10-pointer table in initialised RAM (`[0]` Chinese GB2312,
  `[1]` English, `[2]` Italian, `[3]` German, ...; the language comes from `g_language`). Lists
  use arrays of these tables (stride 40 bytes). `table.py <addr> "x:T" -n N` prints them, and
  dis/menumap show `txt"English"` next to such addresses.

## Community Edition: wrap-around (GCC build only)
- Up on the first line of a selection list goes to the last line, Down on the last line to the
  first. The list key handlers do it themselves (`CE_WRAP_TO_LAST` / `CE_WRAP_TO_FIRST` in
  `include/menu.h`, empty for the vendor's compiler).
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
    3 Software Update    -> Menu_Password -> FUN_0002c9d0
    4 Energy Statistic   -> Menu_EnergyStat (0x2F740)
    5 Community Extras   -> CE_Extras (Community Edition only, gcc/port/ce_menu.c)
        0 Pause Battery Current -> CE_PauseMenu (Pause / Resume)
        1 Easy Password Entry -> CE_PwdMenu
            0 Remember Password -> Menu_Password -> CE_Pwd_Store
            1 Forget Password
        2 Pylontech Details -> CE_Pyl_Show (3 pages, live)
        3 Pylontech Protections -> password -> CE_ProtMenu (Enable / Disable, Max / Min cell voltage)
          (the Over(V)Protection screen of a PYLON battery shows a hint: on / off, where to set)
        4 SD Card Event Log -> CE_EvLogMenu (Enable / Disable)
        5 Build Information -> CE_BuildInfo
        6 Reboot Device  -> confirm -> CE_Reboot_Do

Menu_Settings (OK handler -> screen; [pw] = behind the password)
   Battery Parameter        FUN_00030cb0 [pw] -> Menu_BatteryParam (0x29FCC, brand list)
   Clear Energy Data        Settings_OkClearEnergy [pw] -> (action)
   Clear Events             Menu_ClearEvents
   Set Country              FUN_00033718
   Set Communication        Settings_OkCommunication -> FUN_00033a3c "Communication Addr."
   Function To Set Country  Settings_OkSetCountry -> Menu_CountryUnlock
   Set Language             FUN_000338e8
   Set Time                 FUN_00033074
   Set EPS Mode             Settings_OkEpsMode -> FUN_000300d8 "EPS Mode Control"
   Logic interface          Settings_OkLogicIf -> FUN_0002f484
   Auto Test                Menu_Settings_OkAutoTest -> Menu_AutoTest   (only for g_countryCode 1, 15, 23, 32)
   Work Mode Set            Settings_OkWorkMode -> FUN_0003169c "Auto Mode"
   CTpv Scale Factor        Settings_OkCtpvScale -> FUN_00032d84
   CT Direction             FUN_00031008 -> FUN_00030edc
   Safety Param. Settings   Settings_OkSafetyParams [pw] -> (action)
   CT Calibration           Settings_OkCtCalib -> FUN_00030db8
   Anti Reflux (literal)    FUN_00030908 -> FUN_00029cf0   (g_countryCode 2 or 27, instead of Meter Control)
   Meter Control            Settings_OkMeterCtrl -> Menu_MeterCtrl (all other countries)
   PCC Limit Scheme Config  Settings_OkPcc -> FUN_00031bc0
```
(Menu_Settings, matched in src\app\menu_screens.c, shows the exact conditions. Down on the
"Anti Reflux" line is Menu_Nop in the firmware.)

## Next
- Each leaf screen edits a setting: find the global it shows and what its OK handler writes
  (`Eeprom_Write`, Modbus registers, `g_batteryTypeSetting` ...). That names most configuration
  globals. Start with Menu_BatteryParam, Set Communication, Work Mode Set, Set EPS Mode.
- `FUN_00027bcc` (Menu_DrawLine) and `LCD_DrawText` (0x2B410, fonts 0x5DFEC / 0x5E06C) are the
  next drawing code to match.
