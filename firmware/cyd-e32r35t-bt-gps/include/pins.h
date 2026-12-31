#pragma once

// LCDWIKI E32R35T, 3.5" 320x480 ESP32-32E.
// Confirmed from the LCDWIKI E32R35T specification pin table and wiki.
// Display pins are also set in platformio.ini for TFT_eSPI.

static constexpr int PIN_LCD_BL = 27;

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

// Audio amp enable, active low. Drive high so the speaker stays quiet.
static constexpr int PIN_AUDIO_EN = 4;

// BOOT button, active low. Used as a screen-switch fallback.
static constexpr int PIN_BOOT = 0;
