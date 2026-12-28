#include "touch_input.h"

#include <Arduino.h>
#include <Preferences.h>

#include "pins.h"

namespace {

Preferences prefs;

#if !defined(BOARD_CYD)
uint16_t cal[5] = {0, 0, 0, 0, 0};
#else
int16_t rawX0 = 300;
int16_t rawX1 = 3700;
int16_t rawY0 = 300;
int16_t rawY1 = 3700;
bool swapXY = false;
bool invertX = false;
bool invertY = false;

void touchBusIdle() {
  pinMode(PIN_TOUCH_CLK, OUTPUT);
  pinMode(PIN_TOUCH_MOSI, OUTPUT);
  pinMode(PIN_TOUCH_MISO, INPUT);
  pinMode(PIN_TOUCH_CS, OUTPUT);
  digitalWrite(PIN_TOUCH_CS, HIGH);
  digitalWrite(PIN_TOUCH_CLK, LOW);
}

uint16_t xptTransfer(uint8_t cmd) {
  digitalWrite(PIN_TOUCH_CS, LOW);
  for (int i = 7; i >= 0; i--) {
    digitalWrite(PIN_TOUCH_MOSI, (cmd >> i) & 1);
    digitalWrite(PIN_TOUCH_CLK, HIGH);
    digitalWrite(PIN_TOUCH_CLK, LOW);
  }
  uint16_t value = 0;
  for (int i = 0; i < 16; i++) {
    digitalWrite(PIN_TOUCH_CLK, HIGH);
    value = static_cast<uint16_t>((value << 1) | digitalRead(PIN_TOUCH_MISO));
    digitalWrite(PIN_TOUCH_CLK, LOW);
  }
  digitalWrite(PIN_TOUCH_CS, HIGH);
  return value >> 3;
}

bool readRaw(int16_t &x, int16_t &y) {
  if (digitalRead(PIN_TOUCH_IRQ) == HIGH) {
    return false;
  }
  const uint16_t z1 = xptTransfer(0xB0);
  const uint16_t z2 = xptTransfer(0xC0);
  const int pressure = static_cast<int>(z1) + 4095 - static_cast<int>(z2);
  if (pressure < 400) {
    return false;
  }
  x = static_cast<int16_t>(xptTransfer(0xD0));
  y = static_cast<int16_t>(xptTransfer(0x90));
  return x > 100 && y > 100;
}

void mapRaw(TFT_eSPI &tft, int16_t rawX, int16_t rawY, uint16_t &x, uint16_t &y) {
  int16_t sx = rawX;
  int16_t sy = rawY;
  if (swapXY) {
    const int16_t tmp = sx;
    sx = sy;
    sy = tmp;
  }
  const int16_t x0 = invertX ? rawX1 : rawX0;
  const int16_t x1 = invertX ? rawX0 : rawX1;
  const int16_t y0 = invertY ? rawY1 : rawY0;
  const int16_t y1 = invertY ? rawY0 : rawY1;
  long mx = map(sx, x0, x1, 0, tft.width() - 1);
  long my = map(sy, y0, y1, 0, tft.height() - 1);
  if (mx < 0) mx = 0;
  if (my < 0) my = 0;
  if (mx >= tft.width()) mx = tft.width() - 1;
  if (my >= tft.height()) my = tft.height() - 1;
  x = static_cast<uint16_t>(mx);
  y = static_cast<uint16_t>(my);
}

bool waitRaw(int16_t &x, int16_t &y) {
  const uint32_t start = millis();
  while (millis() - start < 15000) {
    if (readRaw(x, y)) {
      while (digitalRead(PIN_TOUCH_IRQ) == LOW) {
        delay(10);
      }
      return true;
    }
    delay(10);
  }
  return false;
}
#endif

void calKey(char *key, uint8_t rotation) { snprintf(key, 8, "t%u", rotation & 3); }

}  // namespace

void touchBegin(TFT_eSPI &tft, uint8_t rotation) {
  char key[8];
  calKey(key, rotation);
  prefs.begin("gpsmap", false);

#if defined(BOARD_CYD)
  touchBusIdle();
  pinMode(PIN_TOUCH_IRQ, INPUT);
  if (prefs.getBytesLength(key) == 12) {
    int16_t saved[6];
    prefs.getBytes(key, saved, sizeof(saved));
    rawX0 = saved[0];
    rawX1 = saved[1];
    rawY0 = saved[2];
    rawY1 = saved[3];
    swapXY = saved[4] != 0;
    invertX = saved[5] & 1;
    invertY = saved[5] & 2;
    prefs.end();
    return;
  }
  prefs.end();
  touchRecalibrate(tft, rotation);
#else
  const size_t n = prefs.getBytes(key, cal, sizeof(cal));
  if (n == sizeof(cal) && cal[0] != 0 && cal[1] != 0) {
    tft.setTouch(cal);
    prefs.end();
    return;
  }
  prefs.end();
  touchRecalibrate(tft, rotation);
#endif
}

void touchRecalibrate(TFT_eSPI &tft, uint8_t rotation) {
  char key[8];
  calKey(key, rotation);
  tft.fillScreen(TFT_BLACK);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.setTextDatum(TC_DATUM);
  tft.drawString("Touch the corners", tft.width() / 2, 16, 2);

#if defined(BOARD_CYD)
  const int margin = 16;
  const int targets[4][2] = {{margin, margin},
                             {tft.width() - margin, margin},
                             {tft.width() - margin, tft.height() - margin},
                             {margin, tft.height() - margin}};
  int16_t raw[4][2];
  for (int i = 0; i < 4; i++) {
    tft.fillCircle(targets[i][0], targets[i][1], 6, TFT_MAGENTA);
    if (!waitRaw(raw[i][0], raw[i][1])) {
      raw[i][0] = 300;
      raw[i][1] = 300;
    }
    tft.fillCircle(targets[i][0], targets[i][1], 6, TFT_BLACK);
  }
  const int dx = abs(raw[1][0] - raw[0][0]);
  const int dy = abs(raw[1][1] - raw[0][1]);
  swapXY = dy > dx;
  if (!swapXY) {
    rawX0 = (raw[0][0] + raw[3][0]) / 2;
    rawX1 = (raw[1][0] + raw[2][0]) / 2;
    rawY0 = (raw[0][1] + raw[1][1]) / 2;
    rawY1 = (raw[2][1] + raw[3][1]) / 2;
  } else {
    rawX0 = (raw[0][1] + raw[3][1]) / 2;
    rawX1 = (raw[1][1] + raw[2][1]) / 2;
    rawY0 = (raw[0][0] + raw[1][0]) / 2;
    rawY1 = (raw[2][0] + raw[3][0]) / 2;
  }
  invertX = false;
  invertY = false;
  int16_t saved[6] = {rawX0, rawX1, rawY0, rawY1, static_cast<int16_t>(swapXY ? 1 : 0), 0};
  prefs.begin("gpsmap", false);
  prefs.putBytes(key, saved, sizeof(saved));
  prefs.end();
#else
  tft.calibrateTouch(cal, TFT_MAGENTA, TFT_BLACK, 15);
  prefs.begin("gpsmap", false);
  prefs.putBytes(key, cal, sizeof(cal));
  prefs.end();
  tft.setTouch(cal);
#endif
}

bool touchRead(TFT_eSPI &tft, uint16_t &x, uint16_t &y) {
#if defined(BOARD_CYD)
  int16_t rawX = 0;
  int16_t rawY = 0;
  if (!readRaw(rawX, rawY)) {
    return false;
  }
  mapRaw(tft, rawX, rawY, x, y);
  return true;
#else
  return tft.getTouch(&x, &y);
#endif
}
