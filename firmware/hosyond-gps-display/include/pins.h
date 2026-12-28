#pragma once

// Hosyond 4.0" 320x480 ESP32-32E (LCDWIKI E32R40T class).
// Display pins are also set in platformio.ini for TFT_eSPI.

static constexpr int PIN_LCD_BL = 27;

// GPS UART on the I2C header so USB serial stays free.
// I2C silk: 3.3V, IO32(SDA), IO25(SCL), GND
static constexpr int PIN_GPS_RX = 32;  // ESP32 RX  <- GPS TX
static constexpr int PIN_GPS_TX = 25;  // ESP32 TX  -> GPS RX (optional)
static constexpr uint32_t GPS_BAUD = 9600;

// UART header shares UART0 with the CH340 USB-serial bridge.
// Do not put the GPS on RXD/TXD while USB is connected.
static constexpr int PIN_UART0_RX = 3;
static constexpr int PIN_UART0_TX = 1;

// RGB LED, common anode, active low.
static constexpr int PIN_LED_R = 22;
static constexpr int PIN_LED_G = 16;
static constexpr int PIN_LED_B = 17;
