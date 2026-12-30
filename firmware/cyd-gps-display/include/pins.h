#pragma once

// ESP32-2432S028 / ESP32-2432S028R Cheap Yellow Display.
// Display pins are also set in platformio.ini for TFT_eSPI.

static constexpr int PIN_LCD_BL = 21;

// GPS on UART0, remapped on the P1 header. GPIO1 is RX, GPIO3 is TX.
// These pins are shared with the CH340 USB-serial chip.
static constexpr int PIN_GPS_RX = 1;  // ESP32 RX  <- GPS TX
static constexpr int PIN_GPS_TX = 3;  // ESP32 TX  -> GPS RX (optional)
static constexpr uint32_t GPS_BAUD = 9600;

// RGB LED, common anode, active low.
static constexpr int PIN_LED_R = 4;
static constexpr int PIN_LED_G = 16;
static constexpr int PIN_LED_B = 17;

// Resistive touch, XPT2046, dedicated SPI bus (not the LCD bus).
static constexpr int PIN_TOUCH_CLK = 25;
static constexpr int PIN_TOUCH_MOSI = 32;
static constexpr int PIN_TOUCH_MISO = 39;
static constexpr int PIN_TOUCH_CS = 33;
static constexpr int PIN_TOUCH_IRQ = 36;

// microSD, VSPI. Unused by this firmware; listed so GPS is not wired here.
static constexpr int PIN_SD_CS = 5;
static constexpr int PIN_SD_MOSI = 23;
static constexpr int PIN_SD_SCK = 18;
static constexpr int PIN_SD_MISO = 19;

// BOOT button, active low. Toggles mph / km/h if touch is unused.
static constexpr int PIN_BOOT = 0;
