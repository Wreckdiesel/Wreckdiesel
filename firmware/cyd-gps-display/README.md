# CYD 2.8" GPS display

Firmware for the ESP32-2432S028 / ESP32-2432S028R Cheap Yellow Display (CYD) and a UART GPS such as NEO-6M, NEO-7M, or NEO-M8N.

The user named the board **ESP32-S432S028**. That marking is not a known Sunton / CYD SKU. This project treats it as the common 2.8" CYD:

- ESP32-2432S028 or ESP32-2432S028R
- 2.8" 240x320 ILI9341 SPI TFT
- XPT2046 resistive touch
- Classic ESP32, 4 MB flash, no PSRAM required

The existing `firmware/hosyond-gps-display/` project is a different board (Hosyond 4.0" ESP32-32E, ST7796S, 320x480). It is unchanged.

This binary is for the original ILI9341 CYD. Dual-USB CYD2USB boards often use ST7789 and inverted colors. ESP32-S3-2432S028 boards use a different pinout and will not run this image.

## Hardware

- ESP32-WROOM-32, 4 MB flash
- 2.8" 240x320 ILI9341
- Resistive touch, XPT2046, on its own SPI bus
- microSD slot (unused)
- RGB LED on GPIO 4 / 16 / 17, active low
- USB-serial through CH340 on UART0 (GPIO1 / GPIO3)

Confirm the print on the back of the panel. If it says ESP32-2432S028 or ESP32-2432S028R, this is the intended board.

## GPS wiring

GPS uses UART0 on the P1 header. This firmware remaps UART0 so GPIO1 is RX and GPIO3 is TX.

| P1 silk | ESP32 | Firmware role | Connect to GPS |
| --- | --- | --- | --- |
| TX | GPIO1 | UART RX | TX |
| RX | GPIO3 | UART TX | RX (optional) |
| GND | GND | GND | GND |
| VIN | 5 V | power | VCC if the module needs 5 V |

Receive-only is enough: GPS **TX**, **VCC**, and **GND**.

- GPS **TX** to board **GPIO1** (P1 TX)
- GPS **RX** to board **GPIO3** (P1 RX), if used
- GPS **GND** to board **GND**
- GPS **VCC** to **VIN** on P1, or to 3.3 V if the breakout accepts 3.3 V

Match GPS TX to GPIO1. GPIO1 receives GPS data. GPIO3 transmits only if the GPS RX pin is connected.

Do not wire GPS to GPIO21 (TFT backlight) or to the TFT, touch, SD, or RGB LED pins.

UART is 9600 baud, 8N1, NMEA. Logic is 3.3 V. Many NEO breakouts take 5 V on VCC and still use 3.3 V UART.

A cold start outdoors can take 30 seconds or more. The antenna needs a view of the sky.

## USB serial conflict

GPIO1 and GPIO3 are the USB serial pins on this CYD. The P1 header is UART0, the same port used by the onboard CH340 USB-serial chip.

With this wiring, GPS TX drives GPIO1. GPIO1 is also the ESP32 TX line and the CH340 RXD input. GPS RX, if connected, shares GPIO3 with CH340 TXD.

- Unplug the GPS, or at least GPS TX from GPIO1, before flashing or using the USB serial monitor.
- After flashing, the board can stay on USB for power. If the screen stays on **WAITING**, close the USB serial monitor, or power the board with no serial session open.
- This firmware does not print debug text on UART0. Those bytes would go to GPIO3 and the USB chip.

## Screen

Landscape 320x240. The firmware runs with no GPS module attached.

Status bar:

- **WAITING** (red): no NMEA sentences lately
- **NO FIX** (orange): sentences are arriving, but there is no valid location
- **FIX** (green): valid location

Fields: latitude, longitude, speed, heading, altitude, satellites, UTC date and time. Missing values show `--`.

Heading is shown while moving at 1 mph or more.

Tap the **mph** / **km/h** button, or press **BOOT**, to change speed units. Touch mapping uses typical CYD raw ranges and was not calibrated on a physical panel.

The RGB LED is red while waiting, yellow with no fix, and green with a fix.

## Pins used

| Signal | GPIO |
| --- | --- |
| LCD MISO / MOSI / SCLK | 12 / 13 / 14 |
| LCD CS / DC | 15 / 2 |
| LCD reset | not connected (`-1`) |
| Backlight | 21, active high |
| Touch CLK / MOSI / MISO / CS / IRQ | 25 / 32 / 39 / 33 / 36 |
| GPS RX / TX | 1 / 3, UART0 remapped on P1 |
| RGB LED R / G / B | 4 / 16 / 17 |
| BOOT | 0 |

## Build

Install [PlatformIO](https://platformio.org/). Unplug the GPS first. From this folder:

```bash
pio run
```

The Hosyond project is separate:

```bash
pio run -d ../hosyond-gps-display
```

## Flash the .bin files

Unplug the GPS first. Prebuilt images live in `dist/`.

Merged image, write at `0x0`:

```bash
esptool.py --chip esp32 --port PORT --baud 921600 write_flash -z --flash_mode dio --flash_freq 40m --flash_size 4MB 0x0 dist/cyd-gps-display.bin
```

Separate images:

```bash
esptool.py --chip esp32 --port PORT --baud 921600 write_flash -z --flash_mode dio --flash_freq 40m --flash_size 4MB 0x1000 dist/bootloader.bin 0x8000 dist/partitions.bin 0x10000 dist/firmware.bin
```

Replace `PORT` with the serial device, for example `/dev/ttyUSB0` or `COM5`.

PlatformIO upload from source:

```bash
pio run -t upload
```

If the upload fails, hold BOOT, tap RESET, release BOOT, and upload again. Use a data USB cable. USB-C-only cables can fail on dual-USB boards because some CYD USB-C ports lack CC resistors.

This firmware was built successfully. It was not flashed or tested on a physical CYD or GPS module.
