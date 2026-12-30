#pragma once

// ESP32-2432S028 / ESP32-2432S028R Cheap Yellow Display.
// Display pins are also set in platformio.ini for TFT_eSPI.

static constexpr int PIN_LCD_BL = 21;

// GPS on UART2. CN1: GPIO22, GPIO27, GND, 3V3.
// GPIO22 is also on P3. GPIO35 on P3 is input-only and is not used.
// Do not use GPIO1/GPIO3 (USB UART0), GPIO21 (backlight), or the TFT/touch/SD/LED pins.
static constexpr int PIN_GPS_RX = 22;  // ESP32 RX  <- GPS TX
static constexpr int PIN_GPS_TX = 27;  // ESP32 TX  -> GPS RX (optional)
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
