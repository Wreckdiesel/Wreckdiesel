# ESP32-2432S028 GPS display

2.8" 240x320 ILI9341 build of the GPS firmware. The PlatformIO project lives in `firmware/hosyond-gps-display/`.

```bash
cd firmware/hosyond-gps-display
pio run -e cyd-2432s028
```

Wiring, settings, map tiles, and SD save are documented in `firmware/hosyond-gps-display/README.md`.

GPS on this board uses P3, not the 4.0" TX-to-TX UART header:

- GPS TX to P3 IO35
- GPS RX to P3 IO22
- GPS GND to P3 GND
- GPS VCC to CN1 3.3V if the module accepts 3.3 V, otherwise P1 VIN with a common GND

Flash the merged image at `0x0`.
