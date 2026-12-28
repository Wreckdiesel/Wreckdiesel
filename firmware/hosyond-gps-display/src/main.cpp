#include <Arduino.h>
#include <Preferences.h>
#include <SD.h>
#include <SPI.h>
#include <TFT_eSPI.h>
#include <TinyGPSPlus.h>

#include <cmath>
#include <cstdint>
#include <cstring>

#include "mapview.h"
#include "pins.h"
#include "track.h"

namespace {

constexpr uint32_t kUiPeriodMs = 200;
constexpr uint32_t kDataTimeoutMs = 3000;
constexpr uint32_t kFixTimeoutMs = 3000;
constexpr uint32_t kTouchDebounceMs = 350;
constexpr uint32_t kSaveBannerMs = 3000;

TFT_eSPI tft;
TinyGPSPlus gps;
Preferences prefs;
SPIClass sdSpi(VSPI);

enum class GpsState { NoData, NoFix, Fix };
enum class Screen { Speed, Map };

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
uint32_t lastTouchMs = 0;
uint32_t saveBannerUntil = 0;
bool chromeDrawn = false;
bool sdOk = false;
bool mapDirty = true;
Screen screen = Screen::Speed;
int mapZoom = 15;
char saveStatus[16] = "";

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

void pumpGps() {
  while (Serial.available() > 0) {
    const char c = static_cast<char>(Serial.read());
    gps.encode(c);
    lastCharMs = millis();
  }
  if (gps.location.isUpdated() && gps.location.isValid()) {
    trackAdd(gps.location.lat(), gps.location.lng(), millis());
    mapDirty = true;
  }
}

void drawChrome() {
  tft.fillScreen(TFT_BLACK);
  tft.setTextDatum(TC_DATUM);
  tft.setTextColor(TFT_DARKGREY, TFT_BLACK);
  tft.drawString("GPS SPEED", tft.width() / 2, 8, 4);

  tft.fillRoundRect(392, 6, 80, 24, 4, TFT_BLUE);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(TFT_WHITE, TFT_BLUE);
  tft.drawString("MAP", 432, 18, 2);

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

bool mountSd() {
  pinMode(PIN_SD_CS, OUTPUT);
  digitalWrite(PIN_SD_CS, HIGH);
  sdSpi.begin(PIN_SD_SCK, PIN_SD_MISO, PIN_SD_MOSI, PIN_SD_CS);
  sdOk = SD.begin(PIN_SD_CS, sdSpi);
  return sdOk;
}

void loadTouchCal() {
  uint16_t cal[5] = {0, 0, 0, 0, 0};
  prefs.begin("gpsmap", false);
  const size_t n = prefs.getBytes("touch", cal, sizeof(cal));
  if (n == sizeof(cal) && cal[0] != 0 && cal[1] != 0) {
    tft.setTouch(cal);
    prefs.end();
    return;
  }

  tft.fillScreen(TFT_BLACK);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.setTextDatum(TC_DATUM);
  tft.drawString("Touch the corners", tft.width() / 2, 20, 4);
  tft.calibrateTouch(cal, TFT_MAGENTA, TFT_BLACK, 15);
  prefs.putBytes("touch", cal, sizeof(cal));
  prefs.end();
  tft.setTouch(cal);
}

void showSpeedScreen(const UiSnapshot &snap) {
  chromeDrawn = false;
  drawChrome();
  drawStatus(snap.state);
  drawSpeed(snap.state, snap.mph);
  drawMetrics(snap);
  lastDrawn = snap;
}

void showMapScreen(const UiSnapshot &snap) {
  double lat = 0;
  double lon = 0;
  bool havePos = false;
  if (snap.state == GpsState::Fix && gps.location.isValid()) {
    lat = gps.location.lat();
    lon = gps.location.lng();
    havePos = true;
  } else if (trackLast(lat, lon)) {
    havePos = true;
  }
  const char *banner = (millis() < saveBannerUntil) ? saveStatus : "";
  mapDraw(tft, sdOk, mapZoom, lat, lon, havePos, snap.mph, snap.status, banner);
  mapDirty = false;
}

void setSaveBanner(const char *text) {
  strncpy(saveStatus, text, sizeof(saveStatus) - 1);
  saveStatus[sizeof(saveStatus) - 1] = '\0';
  saveBannerUntil = millis() + kSaveBannerMs;
  mapDirty = true;
}

void handleSave() {
  sdOk = mountSd();
  const TrackSaveResult result = trackSave(sdOk);
  setSaveBanner(trackSaveText(result));
}

void switchScreen(Screen next, const UiSnapshot &snap) {
  screen = next;
  if (screen == Screen::Speed) {
    showSpeedScreen(snap);
  } else {
    mapDirty = true;
    showMapScreen(snap);
  }
}

void handleTouch(const UiSnapshot &snap) {
  uint16_t x = 0;
  uint16_t y = 0;
  if (!tft.getTouch(&x, &y)) {
    return;
  }
  const uint32_t now = millis();
  if (now - lastTouchMs < kTouchDebounceMs) {
    return;
  }
  lastTouchMs = now;

  if (screen == Screen::Speed) {
    if (x >= 392 && y <= 36) {
      switchScreen(Screen::Map, snap);
    }
    return;
  }

  if (mapHitSpeed(x, y)) {
    switchScreen(Screen::Speed, snap);
  } else if (mapHitZoomOut(x, y)) {
    mapZoom = mapClampZoom(mapZoom - 1);
    mapDirty = true;
  } else if (mapHitZoomIn(x, y)) {
    mapZoom = mapClampZoom(mapZoom + 1);
    mapDirty = true;
  } else if (mapHitSave(x, y)) {
    handleSave();
  }
}

void handleBootButton(const UiSnapshot &snap) {
  static bool wasDown = false;
  const bool down = digitalRead(PIN_BOOT) == LOW;
  if (down && !wasDown) {
    switchScreen(screen == Screen::Speed ? Screen::Map : Screen::Speed, snap);
  }
  wasDown = down;
}

}  // namespace

void setup() {
  // UART0 is the GPS port, remapped so RX is silk TXD/GPIO1 and TX is silk
  // RXD/GPIO3. Do not print debug text; the header is shared with the CH340.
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
  tft.setRotation(1);  // landscape 480x320
  loadTouchCal();
  mapSetPump(pumpGps);

  mountSd();
  trackBegin(sdOk);

  UiSnapshot boot = readSnapshot();
  showSpeedScreen(boot);
}

void loop() {
  pumpGps();
  const UiSnapshot snap = readSnapshot();
  applyLed(snap.state);
  handleTouch(snap);
  handleBootButton(snap);

  const uint32_t now = millis();
  if (now - lastUiMs < kUiPeriodMs) {
    return;
  }
  lastUiMs = now;

  if (screen == Screen::Map) {
    if (saveBannerUntil != 0 && now >= saveBannerUntil) {
      saveBannerUntil = 0;
      saveStatus[0] = '\0';
      mapDirty = true;
    }
    if (mapDirty || snap.state != lastDrawn.state || snap.mph != lastDrawn.mph) {
      showMapScreen(snap);
      lastDrawn = snap;
    }
    return;
  }

  if (!chromeDrawn) {
    drawChrome();
  }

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
}
