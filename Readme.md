# WATCHY (with PlatformIO)

![Watchy](https://watchy.sqfmi.com/img/watchy_render.png)

# To Do
- fix google calendar API
- solve mysterious 2.9mA power draw in deep sleep
    - 2.13mA when touchscreen is in hibernate mode instead of monitor mode
    - unplug touchscreen ribbon cable and measure, repeat with display ribbon cable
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

#### Estimated Power Use

These are rough estimates, not measurements of this board. Actual sleep current depends especially on the touchscreen and board leakage; measure current at the battery to get a reliable figure.

**Deep sleep (display idle, waiting for the RTC):** `_deepSleep()` puts the ESP32 into deep sleep, sets the touchscreen to monitor mode, and hibernates the e-paper controller ([`Watchy.cpp`](lib/Watchy/Watchy.cpp), [`FT6336.h`](lib/Touchscreen/FT6336.h)). A rough component budget is:

| Component | Assumed current |
| --- | ---: |
| ESP32 deep sleep (chip only) | ~10 µA |
| FT6336U touchscreen in monitor mode | ~220 µA at 25 Hz (datasheet) |
| ME6211 3.3 V regulator, if fitted | ~40 µA |
| RTC | ~2–10 µA |
| Hibernated e-paper module | ~1 µA equivalent |
| Other board leakage | ~10–50 µA allowance |
| **Estimated whole-board deep-sleep current** | **~0.28–0.33 mA** |

That corresponds to about **6.8–7.9 mAh per day** in deep sleep; a midpoint assumption of 0.31 mA is about **7.4 mAh/day**. The 55 µA touchscreen standby figure listed for the module is a lower-power state; this firmware selects monitor mode, so the FT6336U datasheet's 220 µA figure at 25 Hz is used here.

**Each partial minute update:** the partial-refresh loop is about 497 ms in the timing table above. The display driver light-sleeps while waiting for BUSY; the estimates below use about 40–100 ms of ESP32 normal-mode time and 400–460 ms of light sleep.

| Consumer / phase | Estimate per update |
| --- | ---: |
| ESP32 normal mode (~68 mA) | ~0.76–1.89 µAh |
| ESP32 light sleep (~0.8 mA) | ~0.09–0.10 µAh |
| E-paper refresh (~4.5 mW for ~0.46 s) | ~0.16 µAh battery-equivalent |
| **Update-related total** | **~1.0–2.2 µAh** (~4–8 µWh at 3.7 V) |

With **1,440 updates/day** and hourly/night power saving disabled, the updates themselves add roughly **1.5–3.1 mAh/day**. Adding the estimated whole-board sleep baseline gives a broad total of **~8.3–11.0 mAh/day**; using the midpoint sleep assumption gives about **9–10.5 mAh/day**. These totals exclude Wi-Fi syncs, motor vibration, and time spent in menus/apps.

The ESP32 and update timings are estimates based on the [ESP32-PICO-D4 datasheet](https://www.espressif.com/sites/default/files/documentation/esp32-pico-d4_datasheet_en.pdf), the timing measurements above, and the display driver's [partial-refresh timing](lib/GxEPD2/src/epd/GxEPD2_154_D67.h) and [light-sleep wait](lib/GxEPD2/src/GxEPD2_EPD.cpp). Good Display lists 4.5 mW refresh power and 0.003 mW display standby power for the [GDEY0154D67-T03](https://www.good-display.com/product/258.html), whose touch controller is FT6336U. The [FT6336U datasheet](https://cdn-shop.adafruit.com/product-files/5826/FT6336U-DataSheet-V1.1.pdf) specifies 220 µA monitor current at 25 Hz and 55 µA standby current. The regulator, RTC, and board-leakage estimates are not measured here, so treat the daily range as a planning estimate rather than a battery-life guarantee.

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