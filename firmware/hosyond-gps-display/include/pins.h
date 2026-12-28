#pragma once

// Hosyond 4.0" 320x480 ESP32-32E (LCDWIKI E32R40T class).
// Display pins are also set in platformio.ini for TFT_eSPI.

static constexpr int PIN_LCD_BL = 27;

// GPS on the UART header. Silk: RXD, TXD, GND, 5V.
// Schematic: RXD = RXD0 = GPIO3, TXD = TXD0 = GPIO1.
// This firmware receives on TXD and transmits on RXD so the wires match
// GPS TX -> TXD and GPS RX -> RXD. UART0 is shared with the CH340.
static constexpr int PIN_GPS_RX = 1;  // silk TXD, GPIO1  <- GPS TX
static constexpr int PIN_GPS_TX = 3;  // silk RXD, GPIO3  -> GPS RX (optional)
static constexpr uint32_t GPS_BAUD = 9600;

// RGB LED, common anode, active low.
static constexpr int PIN_LED_R = 22;
static constexpr int PIN_LED_G = 16;
static constexpr int PIN_LED_B = 17;

// Resistive touch, XPT2046, shares the LCD SPI bus.
static constexpr int PIN_TOUCH_CS = 33;
static constexpr int PIN_TOUCH_IRQ = 36;

// microSD, separate SPI bus from the LCD.
static constexpr int PIN_SD_CS = 5;
static constexpr int PIN_SD_MOSI = 23;
static constexpr int PIN_SD_SCK = 18;
static constexpr int PIN_SD_MISO = 19;

// BOOT button, active low. Used as a screen-switch fallback.
static constexpr int PIN_BOOT = 0;
