#include <Arduino.h>
#include <SD.h>
#include <SPI.h>
#include <TFT_eSPI.h>
#include <TinyGPSPlus.h>

#include <cmath>
#include <cstdint>
#include <cstring>

#include "mapview.h"
#include "pins.h"
#include "settings.h"
#include "splash.h"
#include "theme.h"
#include "touch_input.h"
#include "track.h"
#include "wifiscan.h"

namespace {

constexpr uint32_t kUiPeriodMs = 200;
constexpr uint32_t kDataTimeoutMs = 3000;
constexpr uint32_t kFixTimeoutMs = 3000;
constexpr uint32_t kTouchDebounceMs = 350;
constexpr uint32_t kSaveBannerMs = 3000;
constexpr uint32_t kRestartArmMs = 4000;

TFT_eSPI tft;
TinyGPSPlus gps;
SPIClass sdSpi(VSPI);
#if !defined(BOARD_CYD)
#else
HardwareSerial gpsSerial(2);
#endif

enum class GpsState { NoData, NoFix, Fix };
enum class Screen { Speed, Map, Settings, Wifi };

struct UiSnapshot {
  GpsState state = GpsState::NoData;
  int mph = -1;
  int sats = -1;
  int heading = -1;
  int altitudeFt = INT32_MIN;
  bool havePos = false;
  double lat = 0;
  double lon = 0;
  char status[16] = "";
};

UiSnapshot lastDrawn;
AppSettings settings;
uint32_t lastUiMs = 0;
uint32_t lastCharMs = 0;
uint32_t lastTouchMs = 0;
uint32_t saveBannerUntil = 0;
bool chromeDrawn = false;
bool sdOk = false;
bool mapDirty = true;
Screen screen = Screen::Speed;
Screen settingsReturn = Screen::Speed;
int mapZoom = 15;
char saveStatus[16] = "";
bool restartArmed = false;
uint32_t restartArmedAt = 0;

Stream &gpsPort() {
#if defined(BOARD_CYD)
  return gpsSerial;
#else
  return Serial;
#endif
}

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
  Stream &port = gpsPort();
  while (port.available() > 0) {
    const char c = static_cast<char>(port.read());
    gps.encode(c);
    lastCharMs = millis();
  }
  if (gps.location.isUpdated() && gps.location.isValid()) {
    trackAdd(gps.location.lat(), gps.location.lng(), millis());
    mapDirty = true;
  }
}

bool landscape() { return tft.width() >= tft.height(); }

int speedBtnW() {
  if (tft.width() >= 400) {
    return 64;
  }
  if (tft.width() >= 300) {
    return 48;
  }
  return 44;
}

void drawSpeedNavButtons() {
  const int btnW = speedBtnW();
  const int btnH = 22;
  const int gap = 6;
  const int mapX = tft.width() - btnW - 6;
  const int setX = mapX - btnW - gap;
  const int wifiX = setX - btnW - gap;
  tft.fillRoundRect(mapX, 4, btnW, btnH, 4, TFT_BLUE);
  tft.fillRoundRect(setX, 4, btnW, btnH, 4, TFT_NAVY);
  tft.fillRoundRect(wifiX, 4, btnW, btnH, 4, TFT_DARKCYAN);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(TFT_WHITE, TFT_BLUE);
  tft.drawString("MAP", mapX + btnW / 2, 4 + btnH / 2, 2);
  tft.setTextColor(TFT_WHITE, TFT_NAVY);
  tft.drawString("SET", setX + btnW / 2, 4 + btnH / 2, 2);
  tft.setTextColor(TFT_WHITE, TFT_DARKCYAN);
  tft.drawString("WIFI", wifiX + btnW / 2, 4 + btnH / 2, 2);
}

#if !defined(BOARD_CYD)
struct SpeedPaint {
  uint16_t bg;
  uint16_t fg;
  uint16_t muted;
};

bool hosyondBlinkOn() { return ((millis() / 400) & 1) == 0; }

bool hosyondOverLimit(GpsState state, int mph) {
  return state == GpsState::Fix && mph > 20;
}

SpeedPaint hosyondSpeedPaint(GpsState state, int mph) {
  const Theme &theme = themeAt(settings.theme);
  if (state != GpsState::Fix || mph < 0) {
    return {theme.bg, theme.fg, theme.muted};
  }
  if (mph < 5) {
    return {TFT_BLACK, TFT_WHITE, TFT_DARKGREY};
  }
  if (mph < 10) {
    return {0x07E0, TFT_BLACK, 0x0320};
  }
  if (mph <= 20) {
    return {0xF800, TFT_WHITE, 0xFBE0};
  }
  if (hosyondBlinkOn()) {
    return {0xF800, TFT_WHITE, 0xFBE0};
  }
  return {TFT_BLACK, TFT_WHITE, TFT_DARKGREY};
}

int hosyondSpeedScale() {
  tft.setTextSize(2);
  const int wide = tft.textWidth("888", 8);
  tft.setTextSize(1);
  return wide <= tft.width() ? 2 : 1;
}

int hosyondMphY() { return landscape() ? 190 : 248; }
#endif

void drawChrome() {
  const Theme &theme = themeAt(settings.theme);
  tft.fillScreen(theme.bg);
  tft.setTextDatum(TL_DATUM);
  tft.setTextColor(theme.muted, theme.bg);
  tft.drawString("GPS SPEED", 6, 6, landscape() ? 4 : 2);
  drawSpeedNavButtons();

  tft.setTextDatum(TC_DATUM);
  tft.setTextColor(theme.fg, theme.bg);
  tft.drawString("mph", tft.width() / 2, landscape() ? 126 : 156, 2);
  chromeDrawn = true;
}

#if !defined(BOARD_CYD)
void drawHosyondChrome(const UiSnapshot &snap) {
  const SpeedPaint paint = hosyondSpeedPaint(snap.state, snap.mph);
  tft.fillScreen(paint.bg);
  tft.setTextDatum(TL_DATUM);
  tft.setTextColor(paint.muted, paint.bg);
  tft.drawString("GPS SPEED", 6, 6, landscape() ? 4 : 2);
  drawSpeedNavButtons();

  tft.setTextDatum(TC_DATUM);
  tft.setTextColor(paint.fg, paint.bg);
  tft.drawString("mph", tft.width() / 2, hosyondMphY(), 4);
  chromeDrawn = true;
}
#endif

void drawStatus(GpsState state) {
  const uint16_t color = statusColor(state);
  const int y = tft.height() - 28;
  tft.fillRect(0, y, tft.width(), 28, color);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(TFT_BLACK, color);
  tft.drawString(statusText(state), tft.width() / 2, y + 14, 2);
}

void drawSpeed(GpsState state, int mph) {
  const Theme &theme = themeAt(settings.theme);
  const int top = 32;
  const int height = landscape() ? 90 : 116;
  tft.fillRect(0, top, tft.width(), height, theme.bg);
  tft.setTextDatum(MC_DATUM);
  if (state != GpsState::Fix || mph < 0) {
    tft.setTextColor(TFT_RED, theme.bg);
    tft.drawString("--", tft.width() / 2, top + height / 2, landscape() ? 8 : 7);
    return;
  }
  tft.setTextColor(theme.fg, theme.bg);
  char buf[8];
  snprintf(buf, sizeof(buf), "%d", mph);
  tft.drawString(buf, tft.width() / 2, top + height / 2, landscape() ? 8 : 7);
}

#if !defined(BOARD_CYD)
void drawHosyondSpeed(GpsState state, int mph) {
  const SpeedPaint paint = hosyondSpeedPaint(state, mph);
  const int top = 32;
  const int height = hosyondMphY() - top - 8;
  tft.fillRect(0, top, tft.width(), height, paint.bg);
  tft.setTextDatum(MC_DATUM);
  tft.setTextSize(hosyondSpeedScale());
  if (state != GpsState::Fix || mph < 0) {
    tft.setTextColor(TFT_RED, paint.bg);
    tft.drawString("--", tft.width() / 2, top + height / 2, 8);
    tft.setTextSize(1);
    return;
  }
  tft.setTextColor(paint.fg, paint.bg);
  char buf[8];
  snprintf(buf, sizeof(buf), "%d", mph);
  tft.drawString(buf, tft.width() / 2, top + height / 2, 8);
  tft.setTextSize(1);
}
#endif

void drawMetrics(const UiSnapshot &snap) {
  const Theme &theme = themeAt(settings.theme);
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
    snprintf(heading, sizeof(heading), "%d", snap.heading);
  }
  if (snap.altitudeFt == INT32_MIN) {
    snprintf(alt, sizeof(alt), "--");
  } else {
    snprintf(alt, sizeof(alt), "%d ft", snap.altitudeFt);
  }

  const int y = tft.height() - 96;
  tft.fillRect(0, y, tft.width(), 36, theme.bg);
  tft.setTextDatum(TL_DATUM);
  tft.setTextColor(theme.muted, theme.bg);
  const int col = tft.width() / 3;
  tft.drawString("SATS", 8, y, 2);
  tft.drawString("HDG", col + 8, y, 2);
  tft.drawString("ALT", 2 * col + 8, y, 2);
  const uint16_t valueColor = (snap.state == GpsState::Fix) ? theme.fg : TFT_ORANGE;
  tft.setTextColor(snap.sats < 0 ? TFT_ORANGE : valueColor, theme.bg);
  tft.drawString(sats, 8, y + 16, 2);
  tft.setTextColor(snap.heading < 0 ? TFT_ORANGE : valueColor, theme.bg);
  tft.drawString(heading, col + 8, y + 16, 2);
  tft.setTextColor(snap.altitudeFt == INT32_MIN ? TFT_ORANGE : valueColor, theme.bg);
  tft.drawString(alt, 2 * col + 8, y + 16, 2);
}

void drawLatLon(const UiSnapshot &snap, uint16_t bg, uint16_t fg, uint16_t muted) {
  char line[40];
  if (snap.havePos) {
    if (tft.width() >= 300) {
      snprintf(line, sizeof(line), "LAT %.6f  LON %.6f", snap.lat, snap.lon);
    } else {
      snprintf(line, sizeof(line), "%.5f  %.5f", snap.lat, snap.lon);
    }
  } else {
    snprintf(line, sizeof(line), "LAT --  LON --");
  }
#if defined(BOARD_CYD)
  const int y = tft.height() - 56;
#else
  const int y = tft.height() - 62;
#endif
  tft.fillRect(0, y, tft.width(), 24, bg);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(snap.havePos ? fg : muted, bg);
  tft.drawString(line, tft.width() / 2, y + 12, 2);
}

#if !defined(BOARD_CYD)
void drawHosyondMetrics(const UiSnapshot &snap) {
  const SpeedPaint paint = hosyondSpeedPaint(snap.state, snap.mph);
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
    snprintf(heading, sizeof(heading), "%d", snap.heading);
  }
  if (snap.altitudeFt == INT32_MIN) {
    snprintf(alt, sizeof(alt), "--");
  } else {
    snprintf(alt, sizeof(alt), "%d ft", snap.altitudeFt);
  }

  const int y = tft.height() - 98;
  tft.fillRect(0, y, tft.width(), 32, paint.bg);
  tft.setTextDatum(TL_DATUM);
  tft.setTextColor(paint.muted, paint.bg);
  const int col = tft.width() / 3;
  tft.drawString("SATS", 8, y, 2);
  tft.drawString("HDG", col + 8, y, 2);
  tft.drawString("ALT", 2 * col + 8, y, 2);
  tft.setTextColor(paint.fg, paint.bg);
  tft.drawString(sats, 8, y + 16, 2);
  tft.drawString(heading, col + 8, y + 16, 2);
  tft.drawString(alt, 2 * col + 8, y + 16, 2);
}
#endif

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
  if (snap.state == GpsState::Fix && gps.location.isValid()) {
    snap.havePos = true;
    snap.lat = gps.location.lat();
    snap.lon = gps.location.lng();
  }
  return snap;
}

bool snapshotChanged(const UiSnapshot &a, const UiSnapshot &b) {
  if (a.state != b.state || a.mph != b.mph || a.sats != b.sats || a.heading != b.heading ||
      a.altitudeFt != b.altitudeFt || a.havePos != b.havePos) {
    return true;
  }
  if (!a.havePos) {
    return false;
  }
  return fabs(a.lat - b.lat) > 0.000001 || fabs(a.lon - b.lon) > 0.000001;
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

void applyDisplaySettings() {
  tft.setRotation(settings.rotation);
  mapSetTheme(settings.theme);
  touchBegin(tft, settings.rotation);
}

void showSpeedScreen(const UiSnapshot &snap) {
  chromeDrawn = false;
#if defined(BOARD_CYD)
  drawChrome();
  drawStatus(snap.state);
  drawSpeed(snap.state, snap.mph);
  drawMetrics(snap);
  {
    const Theme &theme = themeAt(settings.theme);
    drawLatLon(snap, theme.bg, theme.fg, theme.muted);
  }
#else
  drawHosyondChrome(snap);
  drawStatus(snap.state);
  drawHosyondSpeed(snap.state, snap.mph);
  drawHosyondMetrics(snap);
  {
    const SpeedPaint paint = hosyondSpeedPaint(snap.state, snap.mph);
    drawLatLon(snap, paint.bg, paint.fg, paint.muted);
  }
#endif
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

void persistSettings() {
  settingsSave(settings);
  sdOk = mountSd();
  if (sdOk) {
    settingsSaveSd(settings);
  }
}

void showCurrent(const UiSnapshot &snap) {
  if (screen == Screen::Speed) {
    showSpeedScreen(snap);
  } else if (screen == Screen::Map) {
    mapDirty = true;
    showMapScreen(snap);
  } else if (screen == Screen::Wifi) {
    wifiScanDraw(tft, settings.theme);
  } else {
    restartArmed = false;
    settingsDraw(tft, settings, restartArmed);
  }
}

void setSaveBanner(const char *text) {
  strncpy(saveStatus, text, sizeof(saveStatus) - 1);
  saveStatus[sizeof(saveStatus) - 1] = '\0';
  saveBannerUntil = millis() + kSaveBannerMs;
  mapDirty = true;
}

void handleSave() {
  sdOk = mountSd();
  setSaveBanner(trackSaveText(trackSave(sdOk)));
}

void switchScreen(Screen next, const UiSnapshot &snap) {
  screen = next;
  showCurrent(snap);
}

bool hitSpeedButtons(int x, int y, bool &mapBtn, bool &setBtn, bool &wifiBtn) {
  const int btnW = speedBtnW();
  const int btnH = 22;
  const int gap = 6;
  const int mapX = tft.width() - btnW - 6;
  const int setX = mapX - btnW - gap;
  const int wifiX = setX - btnW - gap;
  mapBtn = x >= mapX && y <= 4 + btnH;
  setBtn = x >= setX && x < mapX && y <= 4 + btnH;
  wifiBtn = x >= wifiX && x < setX && y <= 4 + btnH;
  return mapBtn || setBtn || wifiBtn;
}

void handleTouch(const UiSnapshot &snap) {
  uint16_t x = 0;
  uint16_t y = 0;
  if (!touchRead(tft, x, y)) {
    return;
  }
  const uint32_t now = millis();
  if (now - lastTouchMs < kTouchDebounceMs) {
    return;
  }
  lastTouchMs = now;

  if (screen == Screen::Speed) {
    bool mapBtn = false;
    bool setBtn = false;
    bool wifiBtn = false;
    if (hitSpeedButtons(x, y, mapBtn, setBtn, wifiBtn)) {
      if (mapBtn) {
        switchScreen(Screen::Map, snap);
      } else if (setBtn) {
        settingsReturn = Screen::Speed;
        switchScreen(Screen::Settings, snap);
      } else {
        switchScreen(Screen::Wifi, snap);
      }
    }
    return;
  }

  if (screen == Screen::Wifi) {
    if (wifiScanHitScan(tft, x, y)) {
      wifiScanStart();
      wifiScanDraw(tft, settings.theme);
    } else if (wifiScanHitBack(tft, x, y)) {
      switchScreen(Screen::Speed, snap);
    }
    return;
  }

  if (screen == Screen::Settings) {
    const int rot = settingsHitRotation(tft, x, y);
    const int theme = settingsHitTheme(tft, x, y);
    if (rot >= 0 && rot != settings.rotation) {
      settings.rotation = static_cast<uint8_t>(rot);
      persistSettings();
      applyDisplaySettings();
      restartArmed = false;
      settingsDraw(tft, settings, restartArmed);
    } else if (theme >= 0 && theme != settings.theme) {
      settings.theme = static_cast<uint8_t>(theme);
      persistSettings();
      mapSetTheme(settings.theme);
      restartArmed = false;
      settingsDraw(tft, settings, restartArmed);
    } else if (settingsHitRestart(tft, x, y)) {
      if (restartArmed) {
        ESP.restart();
      }
      restartArmed = true;
      restartArmedAt = millis();
      settingsDraw(tft, settings, restartArmed);
    } else if (settingsHitBack(tft, x, y)) {
      restartArmed = false;
      switchScreen(settingsReturn, snap);
    } else if (restartArmed) {
      restartArmed = false;
      settingsDraw(tft, settings, restartArmed);
    }
    return;
  }

  if (mapHitSpeed(x, y)) {
    switchScreen(Screen::Speed, snap);
  } else if (mapHitSettings(x, y)) {
    settingsReturn = Screen::Map;
    switchScreen(Screen::Settings, snap);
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
    if (screen == Screen::Settings) {
      switchScreen(settingsReturn, snap);
    } else if (screen == Screen::Wifi) {
      switchScreen(Screen::Speed, snap);
    } else {
      switchScreen(screen == Screen::Speed ? Screen::Map : Screen::Speed, snap);
    }
  }
  wasDown = down;
}

}  // namespace

void setup() {
  settingsLoad(settings);

#if defined(BOARD_CYD)
  gpsSerial.setRxBufferSize(1024);
  gpsSerial.begin(GPS_BAUD, SERIAL_8N1, PIN_GPS_RX, PIN_GPS_TX);
#else
  Serial.setRxBufferSize(1024);
  Serial.begin(GPS_BAUD, SERIAL_8N1, PIN_GPS_RX, PIN_GPS_TX);
#endif

  pinMode(PIN_LED_R, OUTPUT);
  pinMode(PIN_LED_G, OUTPUT);
  pinMode(PIN_LED_B, OUTPUT);
  pinMode(PIN_BOOT, INPUT_PULLUP);
  setLed(true, false, false);

  pinMode(PIN_LCD_BL, OUTPUT);
  digitalWrite(PIN_LCD_BL, HIGH);

  tft.init();
  mountSd();
  if (sdOk) {
    if (settingsLoadSd(settings)) {
      settingsSave(settings);
    } else {
      settingsSaveSd(settings);
    }
  }
  applyDisplaySettings();
  splashShow(tft);
  mapSetPump(pumpGps);

  trackBegin(sdOk);
  wifiScanBegin();

  showSpeedScreen(readSnapshot());
}

void loop() {
  pumpGps();
  const bool wifiUpdated = wifiScanPoll();
  const UiSnapshot snap = readSnapshot();
  applyLed(snap.state);
  handleTouch(snap);
  handleBootButton(snap);
  if (wifiUpdated && screen == Screen::Wifi) {
    wifiScanDraw(tft, settings.theme);
  }

  const uint32_t now = millis();
  if (now - lastUiMs < kUiPeriodMs) {
    return;
  }
  lastUiMs = now;

  if (screen == Screen::Settings) {
    if (restartArmed && now - restartArmedAt >= kRestartArmMs) {
      restartArmed = false;
      settingsDraw(tft, settings, restartArmed);
    }
    return;
  }

  if (screen == Screen::Wifi) {
    return;
  }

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

#if !defined(BOARD_CYD)
  static bool lastBlinkOn = true;
  const bool blinkOn = hosyondBlinkOn();
  const bool blinkChanged = hosyondOverLimit(snap.state, snap.mph) && blinkOn != lastBlinkOn;
  lastBlinkOn = blinkOn;
  if (!chromeDrawn || snapshotChanged(snap, lastDrawn) || blinkChanged) {
    showSpeedScreen(snap);
  }
  return;
#else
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
  {
    const Theme &theme = themeAt(settings.theme);
    drawLatLon(snap, theme.bg, theme.fg, theme.muted);
  }
  lastDrawn = snap;
#endif
}
