#pragma once

// Board pins. Display SPI pins are also set in platformio.ini for TFT_eSPI.

#if defined(BOARD_CYD)

// ESP32-2432S028 2.8" ILI9341. GPS uses P3, not the P1 UART0 header.
static constexpr int PIN_LCD_BL = 21;
static constexpr int PIN_GPS_RX = 35;  // P3 IO35 <- GPS TX
static constexpr int PIN_GPS_TX = 22;  // P3 IO22 -> GPS RX (optional)
static constexpr uint32_t GPS_BAUD = 9600;
static constexpr int PIN_LED_R = 4;
static constexpr int PIN_LED_G = 16;
static constexpr int PIN_LED_B = 17;
static constexpr int PIN_TOUCH_CS = 33;
static constexpr int PIN_TOUCH_IRQ = 36;
static constexpr int PIN_TOUCH_CLK = 25;
static constexpr int PIN_TOUCH_MOSI = 32;
static constexpr int PIN_TOUCH_MISO = 39;
static constexpr int PIN_SD_CS = 5;
static constexpr int PIN_SD_MOSI = 23;
static constexpr int PIN_SD_SCK = 18;
static constexpr int PIN_SD_MISO = 19;
static constexpr int PIN_BOOT = 0;
static constexpr bool kTouchSharesLcdSpi = false;
static constexpr bool kGpsUsesUart0 = false;

#else

// Hosyond 4.0" 320x480 ESP32-32E (LCDWIKI E32R40T class).
static constexpr int PIN_LCD_BL = 27;
// UART header silk: RXD = GPIO3, TXD = GPIO1.
// Firmware receives on TXD and transmits on RXD so GPS TX -> TXD and GPS RX -> RXD.
static constexpr int PIN_GPS_RX = 1;
static constexpr int PIN_GPS_TX = 3;
static constexpr uint32_t GPS_BAUD = 9600;
static constexpr int PIN_LED_R = 22;
static constexpr int PIN_LED_G = 16;
static constexpr int PIN_LED_B = 17;
static constexpr int PIN_TOUCH_CS = 33;
static constexpr int PIN_TOUCH_IRQ = 36;
static constexpr int PIN_SD_CS = 5;
static constexpr int PIN_SD_MOSI = 23;
static constexpr int PIN_SD_SCK = 18;
static constexpr int PIN_SD_MISO = 19;
static constexpr int PIN_BOOT = 0;
static constexpr bool kTouchSharesLcdSpi = true;
static constexpr bool kGpsUsesUart0 = true;

#endif
