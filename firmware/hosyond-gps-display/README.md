# Hosyond GPS speed display

Firmware for the Hosyond 4.0" 320x480 touch display (ESP32-32E, ST7796S) and an ATGM336H GPS. The screen shows speed in mph, plus fix status, satellites, heading, and altitude.

This folder is separate from WinTool. WinTool is unchanged.

## Hardware

The Hosyond listing matches the LCDWIKI E32R40T-class board:

- ESP32-32E, 4 MB flash, no PSRAM
- 4.0" 320x480 ST7796S SPI display
- Resistive touch (unused by this firmware)
- USB-C with CH340 USB-serial

Do not use pinouts from 4.3" RGB boards or the square ESP32-4848S040.

GPS: ATGM336H. Default UART is 9600 baud, 8N1, NMEA. UART wires cross: GPS TX to board RX, GPS RX to board TX. Receive-only is enough: GPS TX, VCC, and GND.

## Wiring

Use the **I2C** 1.25 mm 4-pin header. Silk on the LCDWIKI board photo:

| I2C header | Connect to ATGM336H |
| --- | --- |
| 3.3V | VCC, if the GPS breakout accepts 3.3 V |
| IO32(SDA) | TX |
| IO25(SCL) | RX (optional) |
| GND | GND |

Leave GPS RX and PPS unconnected if you only need speed and status.

If the GPS breakout needs 5 V, power VCC from the UART header **5V** pin and keep a common GND. Keep the data wires on IO32 / IO25.

The I2C lines have 10 k pull-ups. That is fine for this UART.

### UART header and USB conflict

The **UART** header silk is RXD, TXD, GND, 5V:

| UART header | ESP32 |
| --- | --- |
| RXD | GPIO3, UART0 RX |
| TXD | GPIO1, UART0 TX |
| GND | GND |
| 5V | 5 V |

That port is the same UART0 used by the onboard CH340 USB-serial chip. GPS TX and USB serial both drive GPIO3. Do not put the GPS on the UART header while the board is on USB. This firmware reads GPS on IO32 / IO25, so USB flash and the serial monitor stay available.

## What the screen shows

Landscape 480x320.

- Large **mph** readout. `--` when there is no valid fix.
- Bottom bar:
  - **NO GPS DATA** (red): no NMEA sentences lately
  - **NO FIX** (orange): sentences are arriving, but there is no valid location
  - **FIX** (green): valid location
- **SATS**: satellites used, or `--`
- **HEADING**: course in degrees while moving at 1 mph or more, otherwise `--`
- **ALT**: altitude in feet, or `--`

The RGB LED is red with no data, yellow with no fix, and green with a fix.

A cold start outdoors can take 30 seconds or more. The ceramic or external antenna needs a view of the sky.

## Flash

Install [PlatformIO](https://platformio.org/). From this folder:

```bash
pio run
pio run -t upload
pio device monitor
```

The serial monitor runs at 115200 and prints state, mph, satellites, heading, and altitude.

Arduino IDE also works if you install ESP32 board support, TFT_eSPI, and TinyGPSPlus, then use the same pins. PlatformIO is the documented path.

If the upload fails, hold BOOT, tap RESET, release BOOT, and upload again. Use a data USB-C cable.

## Display pins used

| Signal | GPIO |
| --- | --- |
| LCD MISO / MOSI / SCLK | 12 / 13 / 14 |
| LCD CS / DC | 15 / 2 |
| LCD reset | EN, shared with the ESP32 |
| Backlight | 27, active high |
| GPS RX / TX | 32 / 25 |
