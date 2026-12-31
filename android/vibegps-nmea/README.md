# VibeGPS Android

Sideloadable Android app that replaces GPS NMEA Tether for the VibeGPS CYD firmware.

The display is a Bluetooth Classic SPP client. This app is the SPP server. It listens on the standard Serial Port Profile UUID `00001101-0000-1000-8000-00805F9B34FB` and streams NMEA 0183 sentences the firmware already parses: GGA, RMC, VTG, and GSA.

The CYD scan list shows this phone's Bluetooth name, not a separate app name. Android does not let a normal app rename the phone.

## Install

Copy `dist/VibeGPS.apk` to the phone and open it. Allow installs from that source if Android asks.

Or, with USB debugging:

```bash
adb install -r dist/VibeGPS.apk
```

## Connect to the CYD

1. Install the app and open **VibeGPS**.
2. Allow location, Bluetooth, Nearby devices, and notifications. Allow location all the time if you want sharing to continue after the screen turns off.
3. Turn phone Bluetooth on.
4. Tap **Start**. Allow the phone to be discoverable.
5. Leave the app running. The screen shows GPS fix, Bluetooth connection, and whether it is sending. A notification stays up while it shares.
6. On the CYD, tap **PHONE**, then **SCAN**.
7. Tap this phone's Bluetooth name. Accept a pairing prompt on the phone if one appears.

After the first successful connection, the CYD saves the phone and retries it. The app still has to be running and listening.

The firmware protocol is unchanged.
