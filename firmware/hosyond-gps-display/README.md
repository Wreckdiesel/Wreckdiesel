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

GPS: ATGM336H. Default UART is 9600 baud, 8N1, NMEA. UART wires cross: GPS TX to the board pin that receives, GPS RX to the board pin that transmits. Receive-only is enough: GPS TX, VCC, and GND.

## Wiring

Use the **UART** 1.25 mm 4-pin header. Silk on the LCDWIKI E32R40T board photo, and the schematic nets:

| UART silk | Schematic | ESP32 | Connect to ATGM336H |
| --- | --- | --- | --- |
| RXD | P2 pin 4, RXD0 | GPIO3, UART0 RX | TX |
| TXD | P2 pin 3, TXD0 | GPIO1, UART0 TX | RX (optional) |
| GND | P2 pin 2 | GND | GND |
| 5V | P2 pin 1 | 5 V | VCC |

Wire by the silk labels:

- GPS **TX** to board **RXD**
- GPS **RX** to board **TXD**
- GPS **GND** to board **GND**
- GPS **VCC** to board **5V**

Do not wire GPS TX to the pin labeled TXD. Some notes reverse the usual cross because they treat the header as a USB-serial adapter. On this board the silk is the ESP32 UART: RXD receives, TXD transmits.

Leave GPS RX and PPS unconnected if you only need speed and status.

The UART signals are 3.3 V logic. A typical ATGM336H breakout accepts 5 V on VCC and still uses 3.3 V UART levels.

## USB conflict

The UART header is UART0, the same serial port used by the onboard CH340 USB-serial chip. CH340 TXD and GPS TX both drive GPIO3 (RXD). CH340 RXD and GPS RX share GPIO1 (TXD).

- Unplug the GPS, or at least GPS TX, before flashing or using the USB serial monitor.
- After flashing, the board can stay on USB for power. GPS receive can still be upset while the CH340 is driving RXD. If the screen stays on **NO GPS DATA**, disconnect the USB serial monitor and power the board from USB with no serial session open, or power it another way.
- This firmware does not print debug text on UART0. Those bytes would go to the GPS RX pin and the USB chip.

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

Install [PlatformIO](https://platformio.org/). Unplug the GPS first. From this folder:

```bash
pio run
pio run -t upload
```

A merged image can also be written at `0x0`:

```bash
esptool.py --chip esp32 --port PORT --baud 921600 write_flash -z --flash_mode dio --flash_freq 40m --flash_size 4MB 0x0 hosyond-gps-display.bin
```

Arduino IDE also works if you install ESP32 board support, TFT_eSPI, and TinyGPSPlus, then use the same pins. PlatformIO is the documented path.

If the upload fails, unplug the GPS, hold BOOT, tap RESET, release BOOT, and upload again. Use a data USB-C cable.

## Display pins used

| Signal | GPIO |
| --- | --- |
| LCD MISO / MOSI / SCLK | 12 / 13 / 14 |
| LCD CS / DC | 15 / 2 |
| LCD reset | EN, shared with the ESP32 |
| Backlight | 27, active high |
| GPS RX / TX | 3 / 1, UART header RXD / TXD |
