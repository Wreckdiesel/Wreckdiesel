# VibeGPS

VibeGPS firmware for the 3.5" ESP32 Cheap Yellow Display **E32R35T** (320x480). The board connects to a phone over Bluetooth, reads that phone's GPS, and shows the live fix on the screen. The GPS screen shows **VibeGPS** in red bold text.

This folder is separate from WinTool and from `firmware/hosyond-gps-display/`. The map and track code follow that Hosyond firmware. The pin map does not: it comes from the LCDWIKI E32R35T documents.

## Board

Confirmed from the LCDWIKI E32R35T specification, user manual, demo pin table, and wiki:

- ESP32-WROOM-32E, 4 MB flash, Bluetooth Classic and BLE
- 3.5" 320x480 ST7796U SPI display
- Resistive touch, XPT2046, shared with the LCD SPI bus
- microSD card slot
- USB-C with CH340 USB-serial

Do not use the 2.8" ESP32-2432S028 pin map. The 4.0" Hosyond / E32R40T display pins happen to match this 3.5" board, but this firmware was checked against the E32R35T documents.

| Signal | GPIO |
| --- | --- |
| LCD MISO / MOSI / SCLK | 12 / 13 / 14 |
| LCD CS / DC | 15 / 2 |
| LCD reset | EN, shared with the ESP32 |
| Backlight | 27, active high |
| Touch CS / IRQ | 33 / 36 |
| SD CS / MOSI / SCK / MISO | 5 / 23 / 18 / 19 |
| RGB LED R / G / B | 22 / 16 / 17, active low |

No GPS module is wired. The phone is the GPS.

## Phone apps

The phone must run a GPS-share app. The VibeGPS display connects to the phone. Pairing from the phone's Bluetooth settings alone does not start the GPS stream.

### Android

Use the VibeGPS Android app in `android/vibegps-nmea/`. The sideloadable APK is `android/vibegps-nmea/dist/VibeGPS.apk`.

1. Install the APK and open **VibeGPS**. Allow location, Bluetooth, Nearby devices, and notifications.
2. Tap **Start** and allow the phone to be discoverable.
3. Leave the app running. It shows GPS fix, Bluetooth connection, and whether it is sending.
4. On the CYD, tap **PHONE**, then **SCAN**.
5. Tap this phone's Bluetooth name. Accept a pairing prompt on the phone if one appears.

The phone listens as a Bluetooth Classic Serial Port Profile (SPP) server on UUID `00001101-0000-1000-8000-00805F9B34FB` and sends NMEA 0183 sentences GGA, RMC, VTG, and GSA. The display is the SPP client. The CYD scan list shows the phone's Bluetooth name.

GPS NMEA Tether can still work if it is listening as an SPP NMEA server. The VibeGPS app is the Android path for this firmware.

### iPhone

iPhone apps cannot offer Bluetooth Classic SPP. Use one of these BLE apps. Do not pair the iPhone from iOS Bluetooth Settings. Start the app, then connect from the VibeGPS **PHONE** screen.

**Share GPS: NMEA & KML** (iOS 17 or later), preferred because it sends NMEA:

https://apps.apple.com/us/app/share-gps-nmea-kml/id6818549866

1. Install Share GPS and allow location and Bluetooth.
2. On the GPS tab, tap **+**, choose **NMEA**, set Connection Type to **Bluetooth (BLE)**, save, then tap **Start**.
3. Keep Share GPS open until VibeGPS connects. Accept a pairing prompt if the iPhone shows one.
4. On VibeGPS, tap **PHONE**, then **SCAN**, then tap **ShareGPS** or the iPhone name.

Share GPS advertises the name `ShareGPS` and Nordic UART Service `6E400001-B5A3-F393-E0A9-E50E24DCCA9E`. The display subscribes to TX notifications on `6E400003-B5A3-F393-E0A9-E50E24DCCA9E` and parses the NMEA stream. That stream can include satellites and HDOP. iPhone satellite counts are approximate.

**GPS2IP** or **GPS2IP Lite** also works:

https://apps.apple.com/us/app/gps-2-ip/id408625926

1. In GPS2IP settings, set Network Selection to **Bluetooth**.
2. Turn GPS2IP on. The Bluetooth icon flashes while the iPhone advertises.
3. On VibeGPS, tap **PHONE**, then **SCAN**, then tap the iPhone name.

GPS2IP advertises the Bluetooth Location and Navigation service `0x1819`. The display reads Location and Speed notifications for latitude, longitude, speed, heading, and elevation. That BLE path does not include satellite count or accuracy, so those fields show `--`.

## What the screen shows

Landscape 480x320. The first boot asks you to touch the screen corners so touch can be calibrated. The calibration is stored on the board.

### GPS

- **VibeGPS** in red bold text at the top of the screen
- **LINK**: `NO PHONE`, `SCANNING`, `CONNECTING`, `CONNECTED`, or `STREAMING`, plus `ANDROID SPP`, `IPHONE NMEA`, or `IPHONE BLE`
- Phone name, when connected
- **LAT** and **LON** in decimal degrees, or `--`
- **SPEED** in mph
- **HEADING** in degrees while moving at 1 mph or more
- **ALT** in feet
- **SATS**: satellites used, when the stream provides them
- **ACC**: HDOP, when the NMEA stream provides it
- Bottom bar:
  - **NO PHONE** (red): Bluetooth is not connected
  - **NO GPS DATA** (red): connected, but no GPS samples lately
  - **NO FIX** (orange): samples are arriving, but there is no valid location
  - **FIX** (green): valid location
- **PHONE** opens the scan list. **MAP** opens the map.

The RGB LED is red with no phone or no data, yellow with no fix, and green with a fix.

### Phone

Tap a scanned device to connect. **SCAN** searches again. **BACK** returns to the GPS screen. The last successful phone is saved and retried after a reboot.

Classic scan lists nearby Bluetooth devices, so tap the phone that is running the GPS app.

### Map and track

The map follows the current position. A cyan dot is the current position. The yellow line is the recorded track. The track records in RAM while there is a fix, even with no SD card and no map tiles. Without tiles, the map uses a plain grid.

Zoom with **-** and **+**. Zoom runs from 12 to 18. Tap **GPS** to return. The BOOT button also switches between the GPS screen and the map.

The microSD card is optional. A FAT32 card can hold offline tiles at `/maps/{z}/{x}/{y}.565` and can save the track. On the map screen, tap **SAVE** to write `/track.csv` and `/track.gpx`. Convert PNG tiles with `tools/png_tiles_to_565.py`. This repository does not include a tile set.

## Flash

The merged image is `dist/cyd-e32r35t-bt-gps.bin`. Write it at `0x0`:

```bash
esptool.py --chip esp32 --port PORT --baud 921600 write_flash -z --flash_mode dio --flash_freq 40m --flash_size 4MB 0x0 dist/cyd-e32r35t-bt-gps.bin
```

To rebuild and flash with PlatformIO, from this folder:

```bash
pio run
pio run -t upload
```

`pio run` also refreshes the merged `.bin`.

If the upload fails, hold BOOT, tap RESET, release BOOT, and upload again. Use a data USB-C cable.

## Hardware test

The previous E32R35T build was flashed and confirmed working on the board. This VibeGPS title update was rebuilt into the merged `.bin`. The renamed screen was not rechecked on hardware after that rebuild.
