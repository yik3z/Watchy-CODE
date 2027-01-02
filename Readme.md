# WATCHY (with PlatformIO)

![Watchy](https://watchy.sqfmi.com/img/watchy_render.png)

# To Do
- fix google calendar API
- solve mysterious 2.9mA power draw in deep sleep
    - 2.13mA when touchscreen is in hibernate mode instead of monitor mode
    - unplug touchscreen ribbon cable and measure, repeat with display ribbon cable
    - go through PCB and look for poor connections
    - download touchscreen PCB schematic from JLCPCB and check wiring again (schematic isn't on laptop)
- replace fixed `delay(4000)` in `syncNtpTime()` with a callback using `sntp_set_time_sync_notification_cb()`
- add documentation on pinouts (enameled wires especially)
- add documentation on usage (touchscreen swipes, etc)
- sync github readme with notion documentation
- add a touch button for menu
- Change set time flashing -> just an  underline, as flashing doesn't work well on the display
- (longer term) update display from low power co-processor instead

# Features (Working, at least -ish)

### UI

![watchface](https://github.com/yik3z/Watchy-CODE/blob/main/others/pictures/watchface.jpg?raw=true)
- watchface
    - `DIN Black` Font
    - calendar events
    - battery bar
	- looks clean
	- very wow
- [scrolling menu](https://gitlab.com/astory024/watchy/-/blob/master/src/Watchy.cpp) by Alex Story
- `dark mode` toggle. Changes watchface, menus, apps (everything)
- borders around the screen are syncronised to background colour. Based on findings from [peanutman and gewoon_maarten on discord](https://discord.com/channels/804832182006579270/808787590060048465/887013190616117288).

### Performance / Responsiveness
_This Watchy works slightly different from the original. With each interaction (buttonpress), watchy wakes, does its thing, and goes back to sleep ASAP. No waiting around with the CPU awake. (There's also an ISR to catch button presses while Watchy is "doing its thing") The only exceptions to this are some legacy functions like `setTime()` which stays awake while waiting for more inputs, and also waiting for the display to refresh._
- Removed `display.init()` before each function. Is now called upon wake from sleep and `display.hibernate()` just before going to sleep.
- Added interrupts to check for buttonpresses. `handleButtonPress()` loops until all button presses are cleared
- Modified bootloader for faster wake from sleep (See [this guide](https://hackaday.io/project/174898-esp-now-weather-station/log/183782-bootloader-wake-time-improvements)).
  settings changed:

  *general*
   - flash speed=80MHz  
   - timers used for `gettimeofday` function set to `none`
   
   *bootloader config*
   - compiler optimization to `-O2` for speed
   - `Skip Image Validation` when waking from Deep Sleep
   - turned off all logging
   
   Flash mode `QIO` doesn't work :(

   **Not extensively tested, but seems to work for now. Sleep+wake together take ~50ms (based on my janky testing).**
   
- Modified the display library (GxEPD) to reduce unnecessary wait times. ~~A full loop (sleep>wake>sleep) is 300ms shorter now~~ Update: SPI transfers were sped up too, so now a full loop is 400 - 600ms faster than the orginal. 🙂

|  | **Before (ms)** | **After (ms)**  | **With SPI improvements (ms)** |
| --- | --- | --- | --- |
| **Partial Refresh** | 894 | 592 | 497 |
| **Full refresh** | 2637 | 2312 | 2040 |

Here is the refresh broken down (for a partial update):

|  | **Before (ms)** | **After (ms)** | **Reason** |
| --- | --- | --- | --- |
| `display.init()` | 240++ | ~~40~~ 20 | Unnecessary 200ms delay was removed. 20ms faster after SPI transaction sped up (??) |
| graphics processing | 7-8 | 7-8 | `display.print()` and all that. Small enough not to bother optimising |
| ?? (probs j the SPI transfer) | ~50 | 27 | SPI transfer sped up |
| `_Update_Part()` | 400 | 400 | can’t change anything here |
| ?? (probs j the SPI transfer) | 60 | 17 | SPI transfer sped up |
| hibernate() | 110 | 0 | removed `_Poweroff()` and removed `_wait_while_busy()` since the ESP is also going to sleep anyway |


### Batt/Power Saving
-  ~~downclock CPU to 10MHz~~ ESP goes into light sleep while waiting for screen to update. (theoretically 0.8mA)
- disable initialisation of BMA423 because I don't use it - seems to save a lot of battery!
- low/critical battery warning
- watch "ticks" only once an hour to save battery under certain circumstances:
    - Late night (1am to 7am). I plan to make a user override-able setting to disable it for that hour/for that night in case I'm out late.
    - critical battery (<5%).
    - user-set power saver (not tested whether it works as intended)
In these cases, the watchface only shows (e.g.) `03:xx` instead of `03:14`. (Actual time will show if you press the back button.)
- more accurate battery voltage. ADC callibration code derived from [peanutman on discord](https://discord.com/channels/804832182006579270/808787590060048465/877194857402232852) (requires sign in to access).
- more accurate battery percentage, using a Look Up Table (LUT).
- `fastmenu` **is not used anymore since the UI is much more responsive anyway.** No more waiting for timeouts - Watchy goes to sleep immediately :)~~`fast menu` used to force the code to wait for the timeout before entering sleep even when in an app. Changed it to only wait for the timeout when in the menu. Otherwise (i.e. in an app) enter sleep immediately~~ 
- ~~CPU set to 80Mhz (in the hope of power saving)~~ 240MHz is actually faster (noticeable in the UI) so I'm keeping it to that. The CPU spends very little time awake anyway.

#### Estimated and Measured Power Use

The following are whole-watch battery-current readings, not isolated measurements of individual components. All reported 2.x mA values are the average current during the deep-sleep interval between wakeups; the visibly higher wake/update current was excluded.

| Test condition | Reported current | Notes |
| --- | ---: | --- |
| Full Watchy firmware; touchscreen in monitor mode | ~2.9 mA | Average between minute wakeups; wake/update peaks excluded |
| Full Watchy firmware; touchscreen hibernate requested | ~2.13 mA | Average between minute wakeups; wake/update peaks excluded |
| [Standalone test sketch](others/DeepSleepCurrentTest/DeepSleepCurrentTest.ino), stage 3; touchscreen and e-paper hibernate commands sent | ~2.13 mA | No wake sources enabled; RTC remains powered |
| Whole-watch active mode | Not measured | The FT6336U module's specified operating current is 4.32 mA; this is not a whole-watch measurement |

Switching from monitor to hibernate coincided with a reduction of about **0.77 mA**. This is a whole-board difference and does not isolate touchscreen current. The standalone stage-3 test reproducing 2.13 mA indicates the high reading is not explained by the full watchface/update loop, though the test does not independently verify that the touch and e-paper controllers accepted their sleep commands.

The firmware logs reached the deep-sleep entry path: an example reported wake reason 2, display drawing ending at 644 ms, FT6336U power-mode readback `0x1` while set to monitor mode, GPIO34 low, and then “Entering deep sleep.” This confirms the monitor-mode register readback and that the code reached the sleep call; it does not confirm the later hibernate-mode state or identify the source of the residual current.

The current measured at sleep is much higher than this component-only theoretical budget:

| Component | Nominal estimate |
| --- | ---: |
| ESP32 deep sleep (chip only) | ~10 µA |
| FT6336U monitor mode | 220 µA at 25 Hz (datasheet) |
| ME6211 3.3 V regulator, if fitted | ~40 µA |
| RTC | ~2–10 µA |
| Hibernated e-paper module | ~1 µA equivalent |
| Other board leakage allowance | ~10–50 µA |
| **Estimated total from these components** | **~0.28–0.33 mA** |

This is not a measured Watchy current and does not explain the reported **2.13–2.9 mA**. The cause of the excess current remains unknown.

For a watch updating every minute with hourly/night power saving disabled, the earlier timing-based estimate for update activity is **~1.0–2.2 µAh per update**, or **~1.5–3.1 mAh/day** for 1,440 updates. Since wake/update peaks are excluded from the measured sleep baseline, adding that estimate gives approximately:

| Sleep baseline | Baseline per day | Estimated total including minute updates |
| --- | ---: | ---: |
| 2.13 mA (touchscreen hibernate requested) | ~51.1 mAh/day | ~52.6–54.2 mAh/day |
| 2.9 mA (touchscreen in monitor mode) | ~69.6 mAh/day | ~71.1–72.7 mAh/day |

These are extrapolations, not full-day battery measurements; update energy remains an estimate and the totals exclude Wi-Fi, motor vibration, and time in menus/apps.

The partial-refresh loop is about 497 ms in the timing table above. The display driver light-sleeps while waiting for BUSY; the update estimate assumes about 40–100 ms of ESP32 normal-mode time and 400–460 ms of light sleep. The ESP32 estimates use the [ESP32-PICO-D4 datasheet](https://www.espressif.com/sites/default/files/documentation/esp32-pico-d4_datasheet_en.pdf) and the timing measurements above; the display timing and wait behavior are in [`GxEPD2_154_D67.h`](lib/GxEPD2/src/epd/GxEPD2_154_D67.h) and [`GxEPD2_EPD.cpp`](lib/GxEPD2/src/GxEPD2_EPD.cpp). Good Display lists 4.5 mW refresh power and 0.003 mW display standby power for the [GDEY0154D67-T03](https://www.good-display.com/product/258.html). The [FT6336U datasheet](https://cdn-shop.adafruit.com/product-files/5826/FT6336U-DataSheet-V1.1.pdf) specifies 220 µA monitor current at 25 Hz; Good Display lists 55 µA touchscreen standby current and 4.32 mA operating current for the module.

Other troubleshooting findings: the Watchy firmware's `checkChargingStatus()` call is commented out and `chargingFlag` is set to `normalBatt`, so charging detection does not currently select a different sleep mode. The added SN74LVC1G04 touchscreen-interrupt inverter and its input level while the FT6336U is hibernated have not been ruled out as a source of extra current.

### Misc Features
- NTP time sync (set to sync every 3 days).
    - seems like it works, am lazy to test but the time gets synced periodically so ain't complaining.
- sync to google calendar (internet). Followed [this tutorial.](https://www.instructables.com/E-Ink-Family-Calendar-Using-ESP32/). The code for Google Apps Script is in `\others\share_calendar.gs`. (set to sync every 3 days). Next event also shows on watchface.
![Calendar](https://github.com/yik3z/Watchy-CODE/blob/main/others/pictures/calendar_app.jpg?raw=true)

- `DEBUG` modes which print stuff to serial.
- WiFi OTA to save your CP2104 USB chip.
- stopwatch. Because of the screen refresh rate, it updates once a second, but internally it is counting the actual time (milliseconds). Not sure how much latency the start has though...
![Stopwatch](https://github.com/yik3z/Watchy-CODE/blob/main/others/pictures/stopwatch_app.jpg?raw=true)

- stats screen showing things like uptime, battery.
![Stats_Screen](https://github.com/yik3z/Watchy-CODE/blob/main/others/pictures/stats_screen.jpg?raw=true)

- ~~temperature app~~ I disabled it because I have a hardware issue.


## What's Not Working / In Progress
- ~~trying to configure the BMA423 properly, for low power~~ I think I'll just leave it uninitialised as I don't have any use for it now
- (not working)RTC temperature sensor is messed up; shows 45 - 49dec C (I have a hardware issue with it so I've stopped working on temperature.). This is probably why my RTC drifts...~~Substituted with BMA423 temperature sensor (yes, the IMU has a temp sensor) but temp is still a bit off (34 ish dec C) ~~ (Update: Disabled the BMA423 sensor.) Maybe I should get the temperatre from the screen lol...
- weather is disabled. I don't use it so I didn't spend a lot of time developing it. It may or may not work.

## Scrapped Features
- ~~shorten display update ("display.display(partialRefresh..."))~~ Can't be done; hardware limitation (it takes ~450ms to update the display). Watchy can't be put in deep sleep as the BUSY pin it waits for isn't interrupt supported on deep sleep (not an RTC pin). Maybe in future version put BUSY on an RTC interrupt pin. (Or maybe no need if updating display entirely from co-processor)
- pixel shift the display every few mins to redice burn in - burn in not a concern as long as full refreshes done periodically.


## Other Changes


### Libraries Removed
- removed `FWUpdate` cos it's useless
- removed `WiFiManager` library; now uses only default `WiFi` library


## Wishlist
- ~~BLE updates from phone (this is months or years away)~~ Not happening. ESP32 can't sleep with BLE connected. Needs a 32kHz external crystal for lightsleep w BLE, which Watchy doesn't have.
- on that note, I would like to eventually make a nrf52840 version of Watchy (but this is a long time away)
- put Watchy into lightsleep while waiting for screen to update. Use interrupt from display's `BUSY` pin to resume.
- touchscreen hehe
- maybe improve RTC accuracy by changing PPM (?) (or I might just buy a new RTC chip and resolder)

## Hardware Notes

### Hand-soldered wires

Fine enameled wires were hand-soldered for the touchscreen interrupt, power, ground, and I2C connections (SDA and SCL). These connections are fragile.

The charging-sense wire from ESP32 GPIO35 has come off and has been removed. Its connection on the charging-IC side is unknown, so GPIO35 is currently unconnected and may float. Do not rely on charging-status detection unless the signal path is traced and repaired.

In the current firmware, the `checkChargingStatus()` call is commented out and `chargingFlag` is set to `normalBatt`, so the floating pin is not currently read during normal operation. If charging detection is re-enabled without reconnecting a defined signal, its ADC reading may be arbitrary and can falsely indicate charging, AC power, or normal battery operation.

# Bugs
- Anything that depends on the BMA423 will crash (I have since de-initialised it.)
- ~~WiFi seems to take a long time to initialise~~ It is what it is :(
- Battery drain is a bit uneven, I think (battery suddenly drops from 40% to 30%)

# Dependencies
- GxEPD2 by Jean-Marc Zingg (_highly modified_, it's in `\lib` now)
- Adafruit GFX Library by Adafruit
- Adafruit BusIO by Adafruit (I think)
- DS3232RTC by Jack Christensen
- Arduino_JSON by Arduino
- ~~WiFiManager by tzapu~~
    - ~~clone this directly from Github as PlatformIO library registry downloads the release version (v. old), which isn't compatible with ESP32~~
	removed; using the default WiFi library now
	
# Getting Started
**Note that this is untested!** So there may be some missed steps along the way. Only attempt this if you're moderately familiar with using PlatformIO (or have a PlatformIO guide on hand).
- clone the repo
- rename `sensitive_config-template.h` in `\lib\Watchy\` to `sensitive_config.h` and input your WiFi etc
- change relevant settings in `config.h`. For example:
    - `TIME_ZONE` for local time and daylight-saving rules
    - `INTERNET_SYNC_INTERVAL`
    - `NIGHT_HOURLY_TIME_UPDATE` (display updates once an hour)
    - `LOW_BATT_THRESHOLD` and `CRIT_BATT_THRESHOLD`
- (optional) To enable faster wake from deep sleep, copy `others\bootloader_dio_80m.bin` to `\packages_dir\framework-arduinoespressif32\tools\sdk\bin` (and maybe make a backup of the original `bootloader_dio_80m.bin`). (Or use [this guide](https://hackaday.io/project/174898-esp-now-weather-station/log/183782-bootloader-wake-time-improvements) to generate your own.)
- Change `upload_port` in `platformio.ini` to match the COM port, and comment out `upload_port`.
- Once PlatformIO downloads all the necessary dependencies, you _should_ be able to compile and upload the firmware to your Watchy. The first upload has to be through USB, but subsequently you can flash it via WiFi OTP:
    - click WiFi OTP on Watchy. It'll connect to your WiFi SSID and show you its IP address (ensure you set up the WiFi correctly in `config.h`).
    - uncomment `#upload_port` in `platformio` and change the IP to the IP shown on Watchy's screen.
    - build n upload the project in PlatformIO. 

# Quick Notes
## Fonts
DPI is 141
[Font converter](https://rop.nl/truetype2gfx/) for ttf fonts