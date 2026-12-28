#pragma once

// Hosyond 4.0" 320x480 ESP32-32E (LCDWIKI E32R40T class).
// Display pins are also set in platformio.ini for TFT_eSPI.

static constexpr int PIN_LCD_BL = 27;

// GPS on the UART header. Silk: RXD, TXD, GND, 5V.
// UART0: RXD0 = GPIO3, TXD0 = GPIO1. Shared with the CH340 USB-serial chip.
static constexpr int PIN_GPS_RX = 3;  // silk RXD, ESP32 RX  <- GPS TX
static constexpr int PIN_GPS_TX = 1;  // silk TXD, ESP32 TX  -> GPS RX (optional)
static constexpr uint32_t GPS_BAUD = 9600;

// RGB LED, common anode, active low.
static constexpr int PIN_LED_R = 22;
static constexpr int PIN_LED_G = 16;
static constexpr int PIN_LED_B = 17;
