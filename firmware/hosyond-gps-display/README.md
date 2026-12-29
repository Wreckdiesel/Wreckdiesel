# GPS speed display

Firmware for an ATGM336H GPS and either:

- Hosyond 4.0" 320x480 touch display, ESP32-32E, ST7796S
- ESP32-2432S028 2.8" 240x320 touch display, ILI9341

On boot the board shows a short full-screen splash in the current orientation, then opens the speed screen. The speed screen shows mph, fix status, satellites, heading, altitude, and latitude/longitude. Tap **WIFI** for a scan-only network list. The map screen shows the current position and the recorded track, with optional offline tiles from the microSD card. Settings stores screen orientation and color theme on the board and on the SD card.

This folder is separate from WinTool. WinTool is unchanged.

Build the 4.0" image with `pio run -e hosyond-e32r40t`. Build the 2.8" image with `pio run -e cyd-2432s028`. The two boards do not share GPS pins.

## Hardware

The Hosyond listing matches the LCDWIKI E32R40T-class board:

- ESP32-32E, 4 MB flash, no PSRAM
- 4.0" 320x480 ST7796S SPI display
- Resistive touch, XPT2046
- microSD card slot
- USB-C with CH340 USB-serial

Do not use pinouts from 4.3" RGB boards or the square ESP32-4848S040.

A world map will not fit in the 4 MB flash. Offline tiles live on the microSD card.

GPS: ATGM336H. Default UART is 9600 baud, 8N1, NMEA. Wire the UART header by matching labels: GPS TX to board TXD, GPS RX to board RXD. Receive-only is enough: GPS TX, VCC, and GND.

## Wiring

Use the **UART** 1.25 mm 4-pin header. Silk on the LCDWIKI E32R40T board photo, and the schematic nets:

| UART silk | Schematic | ESP32 | Connect to ATGM336H |
| --- | --- | --- | --- |
| TXD | P2 pin 3, TXD0 | GPIO1 | TX |
| RXD | P2 pin 4, RXD0 | GPIO3 | RX (optional) |
| GND | P2 pin 2 | GND | GND |
| 5V | P2 pin 1 | 5 V | VCC |

Wire by the silk labels:

- GPS **TX** to board **TXD**
- GPS **RX** to board **RXD**
- GPS **GND** to board **GND**
- GPS **VCC** to board **5V**

The silk names the ESP32 UART nets: RXD is GPIO3 and TXD is GPIO1. This firmware remaps UART0 so it receives on TXD/GPIO1 and, if it transmits, sends on RXD/GPIO3. That matches GPS TX to TXD and GPS RX to RXD.

Leave GPS RX and PPS unconnected if you only need speed and status.

The UART signals are 3.3 V logic. A typical ATGM336H breakout accepts 5 V on VCC and still uses 3.3 V UART levels.

## USB conflict

The UART header is UART0, the same serial port used by the onboard CH340 USB-serial chip. With this wiring, GPS TX drives GPIO1 (TXD), which is also the ESP32 transmit line and the CH340 RXD input. GPS RX shares GPIO3 (RXD) with CH340 TXD.

- Unplug the GPS, or at least GPS TX, before flashing or using the USB serial monitor.
- After flashing, the board can stay on USB for power. If the screen stays on **NO GPS DATA**, disconnect the USB serial monitor and power the board from USB with no serial session open, or power it another way.
- This firmware does not print debug text on UART0. Those bytes would go to the GPS RX pin and the USB chip.

## Settings

Tap **SET** on the speed screen or the map screen. Tap **BACK** to return. Choices are saved in Preferences on the board and, when a microSD card is present, in `/settings.cfg`. On boot the firmware loads Preferences first, then `/settings.cfg` if that file is present, so a reflash that wipes Preferences can still restore orientation and theme from the card. If no SD card is present, boot continues with Preferences. `/settings.cfg` stores:

```
rotation=1
theme=0
```

`rotation` is 0 portrait, 1 landscape, 2 portrait flip, 3 landscape flip. `theme` is 0 night, 1 day, 2 amber, 3 ocean. Saving settings does not change `/track.csv` or `/track.gpx`.

Orientation:

- **PORTRAIT**
- **LANDSCAPE**
- **PORT FLIP**
- **LAND FLIP**

Themes:

- **NIGHT**: black background, white text
- **DAY**: white background, black text
- **AMBER**: black background, amber text
- **OCEAN**: dark blue background, white text

Changing orientation runs touch calibration again for that rotation.

**RESTART** is on the SET screen. The first tap changes it to **CONFIRM**. A second tap on **CONFIRM** restarts the board. Tapping **BACK**, another setting, or waiting 4 seconds cancels the restart.

## Startup image

The boot splash is drawn in `src/splash.cpp`. To replace it with a custom RGB565 image, set `SPLASH_USE_BITMAP` to `1` in `include/splash_image.h` and replace `kSplashWidth`, `kSplashHeight`, and `kSplashPixels`. The splash uses the saved orientation and stays up for about 2 seconds.

## WiFi scan

Tap **WIFI** on the speed screen to open the WiFi screen. It scans nearby networks and lists SSID and signal strength. It does not connect. Tap **SCAN** to scan again. While a scan is running the button shows **WAIT**. Tap **BACK** or the BOOT button to return to the speed screen.

## Screens

The layout follows the current orientation. Landscape is 480x320 on the 4.0" board and 320x240 on the 2.8" board.

### Speed

- Large **mph** readout. `--` when there is no valid fix.
- On the 4.0" Hosyond build, the speed number is scaled up for driving, and the speed-screen background follows mph:
  - under 5 mph: black background, white number
  - 5 to 10 mph: green background, black number
  - 10 to 20 mph: red background, white number
  - over 20 mph: blinking red background, white number
  - no fix: the selected theme background
- Bottom bar:
  - **NO GPS DATA** (red): no NMEA sentences lately
  - **NO FIX** (orange): sentences are arriving, but there is no valid location
  - **FIX** (green): valid location
- **SATS**: satellites used, or `--`
- **HEADING**: course in degrees while moving at 1 mph or more, otherwise `--`
- **ALT**: altitude in feet, or `--`
- **LAT** and **LON**: current latitude and longitude, or `--` without a fix
- **WIFI**, **MAP**, and **SET** buttons in the top-right corner

### Map and track

Tap **MAP** to open the map. Tap **SPEED** to return. Tap **WIFI** to open the WiFi screen. The BOOT button switches between speed and map, and returns from WiFi or settings.

The map follows the current GPS position. A cyan dot is the current position. The yellow line is the recorded track. The track records in RAM while the board has a fix, even with no SD card and no map tiles. Without tiles, the map uses a plain grid and still draws the position and track.

Zoom with **-** and **+**. Zoom runs from 12 to 18.

The first boot asks you to touch the screen corners so touch can be calibrated. The calibration is stored on the board.

## Save the track to the SD card

The track stays in RAM until you save it. Saving writes the current track to the microSD card.

1. Insert a FAT32 microSD card in the slot on the back of the board.
2. Open the map screen.
3. Tap **SAVE**.

The map bar then shows one of:

- **SAVED**: `/track.csv` and `/track.gpx` were written
- **NO SD CARD**: no card is mounted
- **NO TRACK**: there are no recorded points yet
- **SAVE FAILED**: the card is present but the files could not be written

`track.csv` is `lat,lon` text. `track.gpx` opens in common map apps. After a successful save, the next boot reloads `/track.csv` if the card is still inserted.

The card is optional for the live track. It is required to keep the track after power-off, and to show map tiles.

## Offline map tiles

Use a FAT32 microSD card. Put converted tiles here:

```text
/maps/{z}/{x}/{y}.565
```

Example: `/maps/15/5241/12663.565`

Each `.565` file is a 256x256 slippy-map tile stored as little-endian RGB565, 131072 bytes. Download PNG tiles for the area you need, then convert them. Do not put a world tile set in this repository.

```bash
python3 -m pip install pillow
python3 tools/png_tiles_to_565.py /path/to/png-tiles /path/to/sd/maps
```

The converter expects `{z}/{x}/{y}.png` and writes `{z}/{x}/{y}.565`. Copy the `maps` folder to the root of the SD card.

If a tile file is missing, that square stays dark and the track still draws.

## What the screen shows

The RGB LED is red with no data, yellow with no fix, and green with a fix.

A cold start outdoors can take 30 seconds or more. The ceramic or external antenna needs a view of the sky.

## Flash

Install [PlatformIO](https://platformio.org/). Unplug the GPS first. From this folder:

```bash
pio run -e hosyond-e32r40t
pio run -e hosyond-e32r40t -t upload
```

A merged 4.0" image can also be written at `0x0`:

```bash
esptool.py --chip esp32 --port PORT --baud 921600 write_flash -z --flash_mode dio --flash_freq 40m --flash_size 4MB 0x0 hosyond-gps-display.bin
```

Arduino IDE also works if you install ESP32 board support, TFT_eSPI, and TinyGPSPlus, then use the same pins. PlatformIO is the documented path.

If the upload fails, unplug the GPS, hold BOOT, tap RESET, release BOOT, and upload again. Use a data USB-C cable.

## 4.0" pins used

| Signal | GPIO |
| --- | --- |
| LCD MISO / MOSI / SCLK | 12 / 13 / 14 |
| LCD CS / DC | 15 / 2 |
| LCD reset | EN, shared with the ESP32 |
| Backlight | 27, active high |
| Touch CS / IRQ | 33 / 36 |
| SD CS / MOSI / SCK / MISO | 5 / 23 / 18 / 19 |
| GPS RX / TX | 1 / 3, UART header TXD / RXD |

## 2.8" ESP32-2432S028

This build is for the ILI9341 ESP32-2432S028, not the later dual-USB ST7789 variant. Pins below were checked against the Sunton V0.1 schematic.

Do not use the 4.0" TX-to-TX UART wiring on this board.

### 2.8" GPS wiring

Use the **P3** connector. On the V0.1 schematic:

| P3 | ESP32 | Connect to ATGM336H |
| --- | --- | --- |
| IO35 | GPIO35, input only | TX |
| IO22 | GPIO22 | RX (optional) |
| GND | GND | GND |
| IO21 | backlight | do not use |

- GPS **TX** to **P3 IO35**
- GPS **RX** to **P3 IO22**
- GPS **GND** to **P3 GND**
- GPS **VCC** to **CN1 3.3V** if the breakout accepts 3.3 V, otherwise **P1 VIN** with a common GND

GPIO35 can receive and cannot transmit, which is enough for NMEA. GPIO22 is also on P3 and can drive GPS RX. This is UART2 remapped to those pins, so USB flashing stays available.

P1 is UART0: pin 2 is U0TXD/GPIO1 and pin 3 is U0RXD/GPIO3, shared with the CH340. This 2.8" firmware does not read GPS from P1.

CN1 on the V0.1 schematic is 3.3V, IO27, NC, GND. IO27 has a 10 k pull-up. Later boards may put IO22 on the old NC pin. P3 IO22 and IO35 are the documented GPS pins for every revision checked here.

The 2.8" GPIO pins are 3.3 V logic.

### 2.8" display, touch, and SD

| Signal | GPIO |
| --- | --- |
| LCD MISO / MOSI / SCLK | 12 / 13 / 14 |
| LCD CS / DC | 15 / 2 |
| LCD reset | EN |
| Backlight | 21, active high |
| Touch CLK / MOSI / MISO / CS / IRQ | 25 / 32 / 39 / 33 / 36 |
| SD CS / MOSI / SCK / MISO | 5 / 23 / 18 / 19 |
| RGB LED R / G / B | 4 / 16 / 17, active low |
| GPS RX / TX | 35 / 22, P3 |

Touch uses a separate SPI bus from the LCD. The microSD slot is the same VSPI pin set as the 4.0" board, and the tile and save steps are the same.

### 2.8" flash

Unplug the GPS first.

```bash
pio run -e cyd-2432s028
pio run -e cyd-2432s028 -t upload
```

```bash
esptool.py --chip esp32 --port PORT --baud 921600 write_flash -z --flash_mode dio --flash_freq 40m --flash_size 4MB 0x0 esp32-2432s028-gps-display.bin
```

The ESP32-2432S028 uses a classic ESP32. Flash the merged image at `0x0`.
