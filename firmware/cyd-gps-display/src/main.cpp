#include <Arduino.h>
#include <SPI.h>
#include <TFT_eSPI.h>
#include <TinyGPSPlus.h>
#include <XPT2046_Touchscreen.h>

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>

#include "pins.h"

namespace {

constexpr uint32_t kUiPeriodMs = 200;
constexpr uint32_t kDataTimeoutMs = 3000;
constexpr uint32_t kFixTimeoutMs = 3000;
constexpr uint32_t kTouchDebounceMs = 350;

// Typical CYD raw touch range. Mapping is approximate without a live calibration.
constexpr int kTouchRawMin = 200;
constexpr int kTouchRawMax = 3900;
constexpr int kTouchZMin = 200;

TFT_eSPI tft;
TinyGPSPlus gps;
XPT2046_Touchscreen touch(PIN_TOUCH_CS, PIN_TOUCH_IRQ);

enum class GpsState { Waiting, NoFix, Fix };

struct UiSnapshot {
  GpsState state = GpsState::Waiting;
  bool useKmh = false;
  int sats = -1;
  int heading = -1;
  double lat = 0;
  double lon = 0;
  double speed = -1;
  double altitudeM = NAN;
  bool haveLatLon = false;
  bool haveTime = false;
  int hour = 0;
  int minute = 0;
  int second = 0;
  int year = 0;
  int month = 0;
  int day = 0;
};

UiSnapshot lastDrawn;
uint32_t lastUiMs = 0;
uint32_t lastCharMs = 0;
uint32_t lastTouchMs = 0;
bool chromeDrawn = false;
bool useKmh = false;

void setLed(bool r, bool g, bool b) {
  digitalWrite(PIN_LED_R, r ? LOW : HIGH);
  digitalWrite(PIN_LED_G, g ? LOW : HIGH);
  digitalWrite(PIN_LED_B, b ? LOW : HIGH);
}

GpsState currentState() {
  const uint32_t now = millis();
  if (gps.charsProcessed() < 10 || (now - lastCharMs) > kDataTimeoutMs) {
    return GpsState::Waiting;
  }
  if (!gps.location.isValid() || gps.location.age() > kFixTimeoutMs) {
    return GpsState::NoFix;
  }
  return GpsState::Fix;
}

const char *statusText(GpsState state) {
  switch (state) {
    case GpsState::Waiting:
      return "WAITING";
    case GpsState::NoFix:
      return "NO FIX";
    case GpsState::Fix:
      return "FIX";
  }
  return "WAITING";
}

uint16_t statusColor(GpsState state) {
  switch (state) {
    case GpsState::Waiting:
      return TFT_RED;
    case GpsState::NoFix:
      return TFT_ORANGE;
    case GpsState::Fix:
      return TFT_GREEN;
  }
  return TFT_RED;
}

void pumpGps() {
  while (Serial.available() > 0) {
    const char c = static_cast<char>(Serial.read());
    gps.encode(c);
    lastCharMs = millis();
  }
}

void applyLed(GpsState state) {
  switch (state) {
    case GpsState::Waiting:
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

void drawUnitButton() {
  tft.fillRoundRect(248, 6, 66, 22, 4, TFT_NAVY);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(TFT_WHITE, TFT_NAVY);
  tft.drawString(useKmh ? "km/h" : "mph", 281, 17, 2);
}

void drawChrome() {
  tft.fillScreen(TFT_BLACK);
  tft.setTextDatum(TL_DATUM);
  tft.setTextColor(TFT_CYAN, TFT_BLACK);
  tft.drawString("CYD GPS", 8, 8, 4);
  drawUnitButton();

  tft.setTextColor(TFT_DARKGREY, TFT_BLACK);
  tft.drawString("LAT", 8, 78, 2);
  tft.drawString("LON", 8, 104, 2);
  tft.drawString("SPD", 8, 130, 2);
  tft.drawString("HDG", 168, 130, 2);
  tft.drawString("ALT", 8, 156, 2);
  tft.drawString("SAT", 168, 156, 2);
  tft.drawString("UTC", 8, 182, 2);
  chromeDrawn = true;
}

void drawStatus(GpsState state) {
  const uint16_t color = statusColor(state);
  tft.fillRect(0, 40, tft.width(), 28, color);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(TFT_BLACK, color);
  tft.drawString(statusText(state), tft.width() / 2, 54, 4);
}

void drawValue(int x, int y, int w, const char *value, uint16_t color) {
  tft.fillRect(x, y, w, 20, TFT_BLACK);
  tft.setTextDatum(TL_DATUM);
  tft.setTextColor(color, TFT_BLACK);
  tft.drawString(value, x, y, 2);
}

UiSnapshot readSnapshot() {
  UiSnapshot snap;
  snap.state = currentState();
  snap.useKmh = useKmh;

  if (gps.satellites.isValid()) {
    snap.sats = static_cast<int>(gps.satellites.value());
  }

  if (snap.state == GpsState::Fix && gps.location.isValid()) {
    snap.haveLatLon = true;
    snap.lat = gps.location.lat();
    snap.lon = gps.location.lng();
  }

  if (snap.state == GpsState::Fix && gps.speed.isValid()) {
    snap.speed = useKmh ? gps.speed.kmph() : gps.speed.mph();
    if (snap.speed < 0) {
      snap.speed = 0;
    }
  }

  if (snap.state == GpsState::Fix && gps.course.isValid() && gps.speed.isValid() &&
      gps.speed.mph() >= 1.0) {
    snap.heading = static_cast<int>(lround(gps.course.deg())) % 360;
  }

  if (gps.altitude.isValid()) {
    snap.altitudeM = gps.altitude.meters();
  }

  if (gps.time.isValid() && gps.date.isValid()) {
    snap.haveTime = true;
    snap.hour = gps.time.hour();
    snap.minute = gps.time.minute();
    snap.second = gps.time.second();
    snap.year = gps.date.year();
    snap.month = gps.date.month();
    snap.day = gps.date.day();
  }

  return snap;
}

bool snapshotChanged(const UiSnapshot &a, const UiSnapshot &b) {
  return a.state != b.state || a.useKmh != b.useKmh || a.sats != b.sats || a.heading != b.heading ||
         a.haveLatLon != b.haveLatLon || a.haveTime != b.haveTime || a.speed != b.speed ||
         a.altitudeM != b.altitudeM || a.lat != b.lat || a.lon != b.lon || a.hour != b.hour ||
         a.minute != b.minute || a.second != b.second || a.year != b.year || a.month != b.month ||
         a.day != b.day;
}

void drawMetrics(const UiSnapshot &snap) {
  char lat[20];
  char lon[20];
  char spd[20];
  char hdg[16];
  char alt[16];
  char sat[12];
  char utc[28];

  if (snap.haveLatLon) {
    snprintf(lat, sizeof(lat), "%.6f", snap.lat);
    snprintf(lon, sizeof(lon), "%.6f", snap.lon);
  } else {
    snprintf(lat, sizeof(lat), "--");
    snprintf(lon, sizeof(lon), "--");
  }

  if (snap.speed < 0) {
    snprintf(spd, sizeof(spd), "--");
  } else {
    snprintf(spd, sizeof(spd), "%.1f %s", snap.speed, snap.useKmh ? "km/h" : "mph");
  }

  if (snap.heading < 0) {
    snprintf(hdg, sizeof(hdg), "--");
  } else {
    snprintf(hdg, sizeof(hdg), "%d deg", snap.heading);
  }

  if (std::isnan(snap.altitudeM)) {
    snprintf(alt, sizeof(alt), "--");
  } else {
    snprintf(alt, sizeof(alt), "%.0f m", snap.altitudeM);
  }

  if (snap.sats < 0) {
    snprintf(sat, sizeof(sat), "--");
  } else {
    snprintf(sat, sizeof(sat), "%d", snap.sats);
  }

  if (snap.haveTime) {
    snprintf(utc, sizeof(utc), "%04d-%02d-%02d %02d:%02d:%02d", snap.year, snap.month, snap.day,
             snap.hour, snap.minute, snap.second);
  } else {
    snprintf(utc, sizeof(utc), "--");
  }

  const uint16_t live = (snap.state == GpsState::Fix) ? TFT_WHITE : TFT_ORANGE;
  drawValue(48, 78, 260, lat, snap.haveLatLon ? live : TFT_ORANGE);
  drawValue(48, 104, 260, lon, snap.haveLatLon ? live : TFT_ORANGE);
  drawValue(48, 130, 110, spd, snap.speed < 0 ? TFT_ORANGE : live);
  drawValue(208, 130, 104, hdg, snap.heading < 0 ? TFT_ORANGE : live);
  drawValue(48, 156, 110, alt, std::isnan(snap.altitudeM) ? TFT_ORANGE : live);
  drawValue(208, 156, 104, sat, snap.sats < 0 ? TFT_ORANGE : live);
  drawValue(48, 182, 260, utc, snap.haveTime ? live : TFT_ORANGE);

  tft.fillRect(0, 214, tft.width(), 26, TFT_BLACK);
  tft.setTextDatum(TL_DATUM);
  tft.setTextColor(TFT_DARKGREY, TFT_BLACK);
  if (snap.state == GpsState::Waiting) {
    tft.drawString("No NMEA on GPIO1. Screen works without GPS.", 8, 216, 2);
  } else if (snap.state == GpsState::NoFix) {
    tft.drawString("NMEA arriving. Waiting for a location fix.", 8, 216, 2);
  } else {
    tft.drawString("Tap mph/km/h or press BOOT to change units.", 8, 216, 2);
  }
}

void toggleUnits() {
  useKmh = !useKmh;
  chromeDrawn = false;
}

bool readTouch(int &sx, int &sy) {
  if (!touch.touched()) {
    return false;
  }
  const TS_Point p = touch.getPoint();
  if (p.z < kTouchZMin) {
    return false;
  }
  // Landscape rotation 1: CYD touch axes are swapped relative to the panel.
  sx = map(p.y, kTouchRawMin, kTouchRawMax, 0, tft.width() - 1);
  sy = map(p.x, kTouchRawMin, kTouchRawMax, tft.height() - 1, 0);
  sx = constrain(sx, 0, tft.width() - 1);
  sy = constrain(sy, 0, tft.height() - 1);
  return true;
}

void handleTouch() {
  int x = 0;
  int y = 0;
  if (!readTouch(x, y)) {
    return;
  }
  const uint32_t now = millis();
  if (now - lastTouchMs < kTouchDebounceMs) {
    return;
  }
  lastTouchMs = now;
  if (x >= 240 && y <= 36) {
    toggleUnits();
  }
}

void handleBootButton() {
  static bool wasDown = false;
  const bool down = digitalRead(PIN_BOOT) == LOW;
  if (down && !wasDown) {
    toggleUnits();
  }
  wasDown = down;
}

}  // namespace

void setup() {
  // UART0 is the GPS port, remapped so RX is GPIO1 and TX is GPIO3.
  // Do not print debug text; the P1 header is shared with the CH340.
  Serial.setRxBufferSize(1024);
  Serial.begin(GPS_BAUD, SERIAL_8N1, PIN_GPS_RX, PIN_GPS_TX);

  pinMode(PIN_LED_R, OUTPUT);
  pinMode(PIN_LED_G, OUTPUT);
  pinMode(PIN_LED_B, OUTPUT);
  pinMode(PIN_BOOT, INPUT_PULLUP);
  setLed(true, false, false);

  pinMode(PIN_LCD_BL, OUTPUT);
  digitalWrite(PIN_LCD_BL, HIGH);

  tft.init();
  tft.setRotation(1);  // landscape 320x240

  // XPT2046 is on VSPI with CYD-specific pins. The library calls SPI.begin()
  // with the default VSPI pins, so remap afterwards. The LCD uses HSPI.
  touch.begin();
  SPI.begin(PIN_TOUCH_CLK, PIN_TOUCH_MISO, PIN_TOUCH_MOSI, PIN_TOUCH_CS);
  touch.setRotation(1);

  UiSnapshot boot = readSnapshot();
  drawChrome();
  drawStatus(boot.state);
  drawMetrics(boot);
  lastDrawn = boot;
}

void loop() {
  pumpGps();
  const UiSnapshot snap = readSnapshot();
  applyLed(snap.state);
  handleTouch();
  handleBootButton();

  const uint32_t now = millis();
  if (now - lastUiMs < kUiPeriodMs) {
    return;
  }
  lastUiMs = now;

  if (!chromeDrawn) {
    drawChrome();
    drawStatus(snap.state);
    drawMetrics(snap);
    lastDrawn = snap;
    return;
  }

  if (!snapshotChanged(snap, lastDrawn)) {
    return;
  }

  if (snap.state != lastDrawn.state) {
    drawStatus(snap.state);
  }
  drawMetrics(snap);
  lastDrawn = snap;
}
