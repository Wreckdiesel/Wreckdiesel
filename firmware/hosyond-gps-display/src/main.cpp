#include <Arduino.h>
#include <TFT_eSPI.h>
#include <TinyGPSPlus.h>

#include <cmath>
#include <cstdint>
#include <cstring>

#include "pins.h"

namespace {

constexpr uint32_t kUiPeriodMs = 200;
constexpr uint32_t kDataTimeoutMs = 3000;
constexpr uint32_t kFixTimeoutMs = 3000;

TFT_eSPI tft;
TinyGPSPlus gps;
HardwareSerial gpsSerial(2);

enum class GpsState { NoData, NoFix, Fix };

struct UiSnapshot {
  GpsState state = GpsState::NoData;
  int mph = -1;
  int sats = -1;
  int heading = -1;
  int altitudeFt = INT32_MIN;
  char status[16] = "";
};

UiSnapshot lastDrawn;
uint32_t lastUiMs = 0;
uint32_t lastCharMs = 0;
bool chromeDrawn = false;

void setLed(bool r, bool g, bool b) {
  digitalWrite(PIN_LED_R, r ? LOW : HIGH);
  digitalWrite(PIN_LED_G, g ? LOW : HIGH);
  digitalWrite(PIN_LED_B, b ? LOW : HIGH);
}

GpsState currentState() {
  const uint32_t now = millis();
  if (gps.charsProcessed() < 10 || (now - lastCharMs) > kDataTimeoutMs) {
    return GpsState::NoData;
  }
  if (!gps.location.isValid() || gps.location.age() > kFixTimeoutMs) {
    return GpsState::NoFix;
  }
  return GpsState::Fix;
}

const char *statusText(GpsState state) {
  switch (state) {
    case GpsState::NoData:
      return "NO GPS DATA";
    case GpsState::NoFix:
      return "NO FIX";
    case GpsState::Fix:
      return "FIX";
  }
  return "NO FIX";
}

uint16_t statusColor(GpsState state) {
  switch (state) {
    case GpsState::NoData:
      return TFT_RED;
    case GpsState::NoFix:
      return TFT_ORANGE;
    case GpsState::Fix:
      return TFT_GREEN;
  }
  return TFT_RED;
}

void drawChrome() {
  tft.fillScreen(TFT_BLACK);
  tft.setTextDatum(TC_DATUM);
  tft.setTextColor(TFT_DARKGREY, TFT_BLACK);
  tft.drawString("GPS SPEED", tft.width() / 2, 8, 4);

  tft.setTextDatum(TC_DATUM);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawString("mph", tft.width() / 2, 168, 4);

  tft.drawFastHLine(16, 200, tft.width() - 32, TFT_DARKGREY);

  tft.setTextDatum(TL_DATUM);
  tft.setTextColor(TFT_DARKGREY, TFT_BLACK);
  tft.drawString("SATS", 20, 214, 2);
  tft.drawString("HEADING", 180, 214, 2);
  tft.drawString("ALT", 340, 214, 2);
  chromeDrawn = true;
}

void drawStatus(GpsState state) {
  const uint16_t color = statusColor(state);
  tft.fillRect(0, 286, tft.width(), 34, color);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(TFT_BLACK, color);
  tft.drawString(statusText(state), tft.width() / 2, 303, 4);
}

void drawSpeed(GpsState state, int mph) {
  tft.fillRect(0, 40, tft.width(), 124, TFT_BLACK);
  tft.setTextDatum(MC_DATUM);
  if (state != GpsState::Fix || mph < 0) {
    tft.setTextColor(TFT_RED, TFT_BLACK);
    tft.drawString("--", tft.width() / 2, 102, 8);
    return;
  }
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  char buf[8];
  snprintf(buf, sizeof(buf), "%d", mph);
  tft.drawString(buf, tft.width() / 2, 102, 8);
}

void drawField(int x, int y, const char *value, uint16_t color) {
  tft.fillRect(x, y, 140, 28, TFT_BLACK);
  tft.setTextDatum(TL_DATUM);
  tft.setTextColor(color, TFT_BLACK);
  tft.drawString(value, x, y, 4);
}

void drawMetrics(const UiSnapshot &snap) {
  char sats[12];
  char heading[16];
  char alt[16];

  if (snap.sats < 0) {
    snprintf(sats, sizeof(sats), "--");
  } else {
    snprintf(sats, sizeof(sats), "%d", snap.sats);
  }

  if (snap.heading < 0) {
    snprintf(heading, sizeof(heading), "--");
  } else {
    snprintf(heading, sizeof(heading), "%d deg", snap.heading);
  }

  if (snap.altitudeFt == INT32_MIN) {
    snprintf(alt, sizeof(alt), "--");
  } else {
    snprintf(alt, sizeof(alt), "%d ft", snap.altitudeFt);
  }

  const uint16_t valueColor = (snap.state == GpsState::Fix) ? TFT_WHITE : TFT_ORANGE;
  drawField(20, 236, sats, snap.sats < 0 ? TFT_ORANGE : valueColor);
  drawField(180, 236, heading, snap.heading < 0 ? TFT_ORANGE : valueColor);
  drawField(340, 236, alt, snap.altitudeFt == INT32_MIN ? TFT_ORANGE : valueColor);
}

UiSnapshot readSnapshot() {
  UiSnapshot snap;
  snap.state = currentState();
  strncpy(snap.status, statusText(snap.state), sizeof(snap.status) - 1);

  if (gps.satellites.isValid()) {
    snap.sats = static_cast<int>(gps.satellites.value());
  }

  if (snap.state == GpsState::Fix && gps.speed.isValid()) {
    snap.mph = static_cast<int>(lround(gps.speed.mph()));
    if (snap.mph < 0) {
      snap.mph = 0;
    }
  }

  if (snap.state == GpsState::Fix && gps.course.isValid() && gps.speed.isValid() &&
      gps.speed.mph() >= 1.0) {
    snap.heading = static_cast<int>(lround(gps.course.deg())) % 360;
  }

  if (gps.altitude.isValid()) {
    snap.altitudeFt = static_cast<int>(lround(gps.altitude.feet()));
  }

  return snap;
}

bool snapshotChanged(const UiSnapshot &a, const UiSnapshot &b) {
  return a.state != b.state || a.mph != b.mph || a.sats != b.sats || a.heading != b.heading ||
         a.altitudeFt != b.altitudeFt;
}

void applyLed(GpsState state) {
  switch (state) {
    case GpsState::NoData:
      setLed(true, false, false);
      break;
    case GpsState::NoFix:
      setLed(true, true, false);
      break;
    case GpsState::Fix:
      setLed(false, true, false);
      break;
  }
}

}  // namespace

void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.println("Hosyond GPS display starting");
  Serial.println("GPS UART: RX=IO32 TX=IO25 baud=9600 on the I2C header");

  pinMode(PIN_LED_R, OUTPUT);
  pinMode(PIN_LED_G, OUTPUT);
  pinMode(PIN_LED_B, OUTPUT);
  setLed(true, false, false);

  pinMode(PIN_LCD_BL, OUTPUT);
  digitalWrite(PIN_LCD_BL, HIGH);

  tft.init();
  tft.setRotation(1);  // landscape 480x320
  drawChrome();
  drawStatus(GpsState::NoData);
  drawSpeed(GpsState::NoData, -1);
  UiSnapshot boot;
  boot.state = GpsState::NoData;
  drawMetrics(boot);

  gpsSerial.begin(GPS_BAUD, SERIAL_8N1, PIN_GPS_RX, PIN_GPS_TX);
}

void loop() {
  while (gpsSerial.available() > 0) {
    const char c = static_cast<char>(gpsSerial.read());
    gps.encode(c);
    lastCharMs = millis();
  }

  const uint32_t now = millis();
  if (now - lastUiMs < kUiPeriodMs) {
    return;
  }
  lastUiMs = now;

  if (!chromeDrawn) {
    drawChrome();
  }

  const UiSnapshot snap = readSnapshot();
  applyLed(snap.state);

  if (!snapshotChanged(snap, lastDrawn)) {
    return;
  }

  if (snap.state != lastDrawn.state || snap.mph != lastDrawn.mph) {
    drawSpeed(snap.state, snap.mph);
  }
  if (snap.state != lastDrawn.state) {
    drawStatus(snap.state);
  }
  drawMetrics(snap);
  lastDrawn = snap;

  Serial.printf("state=%s mph=%d sats=%d hdg=%d alt_ft=%d chars=%lu\n", snap.status, snap.mph,
                snap.sats, snap.heading, snap.altitudeFt,
                static_cast<unsigned long>(gps.charsProcessed()));
}
