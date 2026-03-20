WELCOME TO THE RALLY RAMPAGE NAVIGATION CONTROLLER

This project is for developing a bluetooth handlebar controller to use for navigation whilst riding motorbike. 
The project was started by Eugene Beetge from Rally Rampage. The original designs and coding are all from Eugene.
For more information please visit: 
https://www.rallyrampage.com or email at info@rallyrampage.com

REVISIONS & RELEASES

Version 1.7.4 Release date 2023/06/27
-Updated code with comments and AT command commented
-moved led flashing indicator into seperate function to simplify code
-next big release planned at v1.8 comming 2024

Version 1.7.3 Release date 2022/03/31
-added default mode option to startup in an app
-added battery testing and display on mobile using keyboard text when in Mode select and pushing button 5 which is unassigned with an app. Used now for battery voltage testing and display push
-cleaned up code in other areas
-better notes inside code

Version 1.7.2  (Release date 2021/12/17)
- updated code for all 4 new apps
	Locus Maps
	Rally Navigator
	OsMand Maps
	Piste Roadbook

Version 1.7  (Release date 2021/12/14)
- complete new functionality using rocker switches.
- rocker one mode is to select one of 5 apps, with LED flicker to confirm app selected.
- rocker two mode is using the app selected.
- accomodating for normaly-open and normaly-closed controller buttons in code. Easy to select
- code half size, double the speed

Version 1.5  (Release date 2021/09/27)
- included 3d print files
- 2 versions of 3d print files with different designs to make manufacturing easier
- permanent power option in the design

Version 1.2 (Release date 2021/06/27)
- original open source files

ESP32 PORT (MINIMAL)

A minimal ESP32 firmware port is included at:
`Adruino IDE Code for controller/rampage_navigator_esp32_v1.0/rampage_navigator_esp32_v1.0.ino`

What changed in this port:
- Removed external Adafruit Bluefruit SPI dependency
- Replaced Bluefruit AT commands with native ESP32 BLE HID keyboard/media keys
- Replaced 32u4-centric ADC handling with ESP32 ADC scaling
- Added a default ESP32 GPIO map (update these constants to match your PCB)

Arduino IDE setup:
- Board package: `esp32` by Espressif
- Board target: any BLE-capable ESP32 board
- Libraries:
  - `HijelHID_BLEKeyboard` (`HijelHID_BLEKeyboard.h`)
  - `NimBLE-Arduino`

Default ESP32-C3 SuperMini pin map in the new sketch:
- `button1=3`, `button2=4`, `button3=5`, `button4=6`, `button5=7`
- `button6=8`, `button7=10`, `modeSelect=1`
- `ledGREEN=20`, `ledRED=21`
- `VBATPIN=0` (ADC)
