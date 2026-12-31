#include <Arduino.h>
#include <Preferences.h>
#include <SD.h>
#include <SPI.h>
#include <TFT_eSPI.h>
#include <TinyGPSPlus.h>

#include <cmath>
#include <cstdint>
#include <cstring>

#include "btlink.h"
#include "gpsfix.h"
#include "mapview.h"
#include "pins.h"
#include "track.h"

namespace {

constexpr uint32_t kUiPeriodMs = 250;
constexpr uint32_t kDataTimeoutMs = 4000;
constexpr uint32_t kFixTimeoutMs = 4000;
constexpr uint32_t kTouchDebounceMs = 350;
constexpr uint32_t kSaveBannerMs = 3000;

TFT_eSPI tft;
TinyGPSPlus nmea;
Preferences prefs;
SPIClass sdSpi(VSPI);

enum class GpsState { NoPhone, NoData, NoFix, Fix };
enum class Screen { Gps, Phone, Map };

struct UiSnapshot {
  GpsState state = GpsState::NoPhone;
  LinkState link = LinkState::Idle;
  int mph = -1;
  int sats = -1;
  int heading = -1;
  int altitudeFt = INT32_MIN;
  double lat = NAN;
  double lon = NAN;
  double hdop = NAN;
  char status[16] = "";
  char linkText[16] = "";
};

UiSnapshot lastDrawn;
GpsFix lnsFix;
bool usingLns = false;
uint32_t lastUiMs = 0;
uint32_t lastCharMs = 0;
uint32_t lastTouchMs = 0;
uint32_t saveBannerUntil = 0;
bool chromeDrawn = false;
bool sdOk = false;
bool mapDirty = true;
bool phoneDirty = true;
Screen screen = Screen::Gps;
int mapZoom = 15;
char saveStatus[16] = "";

void setLed(bool r, bool g, bool b) {
  digitalWrite(PIN_LED_R, r ? LOW : HIGH);
  digitalWrite(PIN_LED_G, g ? LOW : HIGH);
  digitalWrite(PIN_LED_B, b ? LOW : HIGH);
}

void applyFix(const GpsFix &fix) {
  lnsFix = fix;
  usingLns = true;
  lastCharMs = millis();
  if (fix.valid) {
    trackAdd(fix.lat, fix.lon, millis());
    mapDirty = true;
  }
}

void pumpGps() {
  btPoll();
  GpsFix incoming;
  if (btTakeLnsFix(incoming)) {
    applyFix(incoming);
  }
  int c = 0;
  while ((c = btReadByte()) >= 0) {
    nmea.encode(static_cast<char>(c));
    usingLns = false;
    lastCharMs = millis();
  }
  if (!usingLns && nmea.location.isUpdated() && nmea.location.isValid()) {
    trackAdd(nmea.location.lat(), nmea.location.lng(), millis());
    mapDirty = true;
  }
}

GpsState currentState() {
  const LinkState link = btState();
  if (link != LinkState::Connected && link != LinkState::Streaming) {
    return GpsState::NoPhone;
  }
  const uint32_t now = millis();
  if (lastCharMs == 0 || (now - lastCharMs) > kDataTimeoutMs) {
    return GpsState::NoData;
  }
  if (usingLns) {
    if (!lnsFix.valid || (now - lnsFix.updatedMs) > kFixTimeoutMs) {
      return GpsState::NoFix;
    }
    return GpsState::Fix;
  }
  if (!nmea.location.isValid() || nmea.location.age() > kFixTimeoutMs) {
    return GpsState::NoFix;
  }
  return GpsState::Fix;
}

const char *statusText(GpsState state) {
  switch (state) {
    case GpsState::NoPhone:
      return "NO PHONE";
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
    case GpsState::NoPhone:
      return TFT_RED;
    case GpsState::NoData:
      return TFT_RED;
    case GpsState::NoFix:
      return TFT_ORANGE;
    case GpsState::Fix:
      return TFT_GREEN;
  }
  return TFT_RED;
}

const char *linkLabel(LinkKind kind) {
  switch (kind) {
    case LinkKind::ClassicSpp:
      return "ANDROID SPP";
    case LinkKind::BleNus:
      return "IPHONE NMEA";
    case LinkKind::BleLns:
      return "IPHONE BLE";
    case LinkKind::None:
      return "NO LINK";
  }
  return "NO LINK";
}

UiSnapshot readSnapshot() {
  UiSnapshot snap;
  snap.state = currentState();
  snap.link = btState();
  strncpy(snap.status, statusText(snap.state), sizeof(snap.status) - 1);
  strncpy(snap.linkText, btStatusText(), sizeof(snap.linkText) - 1);

  if (usingLns) {
    if (lnsFix.valid) {
      snap.lat = lnsFix.lat;
      snap.lon = lnsFix.lon;
    }
    if (lnsFix.mph >= 0) {
      snap.mph = static_cast<int>(lround(lnsFix.mph));
    }
    if (lnsFix.heading >= 0 && lnsFix.mph >= 1.0) {
      snap.heading = static_cast<int>(lround(lnsFix.heading)) % 360;
    }
    if (!std::isnan(lnsFix.altitudeM)) {
      snap.altitudeFt = static_cast<int>(lround(lnsFix.altitudeM * 3.280839895));
    }
    snap.sats = lnsFix.sats;
    snap.hdop = lnsFix.hdop;
    return snap;
  }

  if (nmea.satellites.isValid()) {
    snap.sats = static_cast<int>(nmea.satellites.value());
  }
  if (nmea.hdop.isValid()) {
    snap.hdop = nmea.hdop.hdop();
  }
  if (snap.state == GpsState::Fix && nmea.location.isValid()) {
    snap.lat = nmea.location.lat();
    snap.lon = nmea.location.lng();
  }
  if (snap.state == GpsState::Fix && nmea.speed.isValid()) {
    snap.mph = static_cast<int>(lround(nmea.speed.mph()));
    if (snap.mph < 0) {
      snap.mph = 0;
    }
  }
  if (snap.state == GpsState::Fix && nmea.course.isValid() && nmea.speed.isValid() &&
      nmea.speed.mph() >= 1.0) {
    snap.heading = static_cast<int>(lround(nmea.course.deg())) % 360;
  }
  if (nmea.altitude.isValid()) {
    snap.altitudeFt = static_cast<int>(lround(nmea.altitude.feet()));
  }
  return snap;
}

bool snapshotChanged(const UiSnapshot &a, const UiSnapshot &b) {
  return a.state != b.state || a.link != b.link || a.mph != b.mph || a.sats != b.sats ||
         a.heading != b.heading || a.altitudeFt != b.altitudeFt || a.lat != b.lat || a.lon != b.lon ||
         a.hdop != b.hdop || strcmp(a.linkText, b.linkText) != 0;
}

void applyLed(GpsState state) {
  switch (state) {
    case GpsState::NoPhone:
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
  prefs.begin("cydbtgps", false);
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

void drawButton(int x, int y, int w, const char *label, uint16_t color) {
  tft.fillRoundRect(x, y, w, 24, 4, color);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(TFT_WHITE, color);
  tft.drawString(label, x + w / 2, y + 12, 2);
}

void drawChrome() {
  tft.fillScreen(TFT_BLACK);
  tft.setTextDatum(TL_DATUM);
  tft.setTextColor(TFT_RED, TFT_BLACK);
  tft.drawString("VibeGPS", 12, 8, 4);
  tft.drawString("VibeGPS", 13, 8, 4);
  drawButton(300, 6, 80, "PHONE", TFT_BLUE);
  drawButton(392, 6, 80, "MAP", TFT_NAVY);

  tft.setTextDatum(TL_DATUM);
  tft.setTextColor(TFT_DARKGREY, TFT_BLACK);
  tft.drawString("LINK", 16, 48, 2);
  tft.drawString("LAT", 16, 100, 2);
  tft.drawString("LON", 16, 132, 2);
  tft.drawString("SPEED", 16, 172, 2);
  tft.drawString("HEADING", 180, 172, 2);
  tft.drawString("ALT", 340, 172, 2);
  tft.drawString("SATS", 16, 220, 2);
  tft.drawString("ACC", 180, 220, 2);
  chromeDrawn = true;
}

void drawValue(int x, int y, int w, const char *value, uint16_t color, int font) {
  tft.fillRect(x, y, w, 24, TFT_BLACK);
  tft.setTextDatum(TL_DATUM);
  tft.setTextColor(color, TFT_BLACK);
  tft.drawString(value, x, y, font);
}

void drawGps(const UiSnapshot &snap) {
  const uint16_t valueColor = (snap.state == GpsState::Fix) ? TFT_WHITE : TFT_ORANGE;
  char line[40];

  snprintf(line, sizeof(line), "%s  %s", snap.linkText, linkLabel(btKind()));
  drawValue(70, 46, 400, line, snap.state == GpsState::NoPhone ? TFT_ORANGE : TFT_WHITE, 2);
  if (btPeerName()[0]) {
    drawValue(70, 68, 400, btPeerName(), TFT_CYAN, 2);
  } else {
    drawValue(70, 68, 400, "Tap PHONE to scan", TFT_DARKGREY, 2);
  }

  if (snap.state == GpsState::Fix && !std::isnan(snap.lat)) {
    snprintf(line, sizeof(line), "%.6f", snap.lat);
  } else {
    snprintf(line, sizeof(line), "--");
  }
  drawValue(70, 96, 240, line, valueColor, 4);

  if (snap.state == GpsState::Fix && !std::isnan(snap.lon)) {
    snprintf(line, sizeof(line), "%.6f", snap.lon);
  } else {
    snprintf(line, sizeof(line), "--");
  }
  drawValue(70, 128, 240, line, valueColor, 4);

  if (snap.mph < 0) {
    snprintf(line, sizeof(line), "--");
  } else {
    snprintf(line, sizeof(line), "%d mph", snap.mph);
  }
  drawValue(16, 190, 150, line, snap.mph < 0 ? TFT_ORANGE : valueColor, 4);

  if (snap.heading < 0) {
    snprintf(line, sizeof(line), "--");
  } else {
    snprintf(line, sizeof(line), "%d deg", snap.heading);
  }
  drawValue(180, 190, 140, line, snap.heading < 0 ? TFT_ORANGE : valueColor, 4);

  if (snap.altitudeFt == INT32_MIN) {
    snprintf(line, sizeof(line), "--");
  } else {
    snprintf(line, sizeof(line), "%d ft", snap.altitudeFt);
  }
  drawValue(340, 190, 130, line, snap.altitudeFt == INT32_MIN ? TFT_ORANGE : valueColor, 4);

  if (snap.sats < 0) {
    snprintf(line, sizeof(line), "--");
  } else {
    snprintf(line, sizeof(line), "%d", snap.sats);
  }
  drawValue(16, 238, 140, line, snap.sats < 0 ? TFT_ORANGE : valueColor, 4);

  if (std::isnan(snap.hdop)) {
    snprintf(line, sizeof(line), "--");
  } else {
    snprintf(line, sizeof(line), "HDOP %.1f", snap.hdop);
  }
  drawValue(180, 238, 200, line, std::isnan(snap.hdop) ? TFT_ORANGE : valueColor, 4);

  const uint16_t color = statusColor(snap.state);
  tft.fillRect(0, 286, tft.width(), 34, color);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(TFT_BLACK, color);
  tft.drawString(statusText(snap.state), tft.width() / 2, 303, 4);
}

void showGpsScreen(const UiSnapshot &snap) {
  chromeDrawn = false;
  drawChrome();
  drawGps(snap);
  lastDrawn = snap;
}

void showPhoneScreen() {
  tft.fillScreen(TFT_BLACK);
  tft.setTextDatum(TL_DATUM);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawString("CONNECT PHONE", 12, 8, 4);
  drawButton(300, 6, 80, "SCAN", TFT_DARKGREEN);
  drawButton(392, 6, 80, "BACK", TFT_BLUE);

  tft.setTextColor(TFT_DARKGREY, TFT_BLACK);
  tft.drawString(btScanning() ? "Scanning..." : btStatusText(), 12, 40, 2);

  const size_t n = btDeviceCount();
  if (n == 0 && !btScanning()) {
    tft.setTextColor(TFT_ORANGE, TFT_BLACK);
    tft.drawString("No GPS phone found.", 12, 72, 2);
    tft.drawString("Android: start GPS NMEA Tether", 12, 96, 2);
    tft.drawString("iPhone: start Share GPS or GPS2IP", 12, 118, 2);
  }

  for (size_t i = 0; i < n && i < 6; i++) {
    BtDevice device;
    btDevice(i, device);
    const int y = 68 + static_cast<int>(i) * 34;
    tft.fillRoundRect(12, y, 456, 30, 4, TFT_NAVY);
    tft.setTextDatum(ML_DATUM);
    tft.setTextColor(TFT_WHITE, TFT_NAVY);
    char line[48];
    const char *kind = "BT";
    if (device.kind == LinkKind::ClassicSpp) {
      kind = "SPP";
    } else if (device.kind == LinkKind::BleNus) {
      kind = "NMEA";
    } else if (device.kind == LinkKind::BleLns) {
      kind = "LNS";
    }
    snprintf(line, sizeof(line), "%s  %s", kind, device.name);
    tft.drawString(line, 22, y + 15, 2);
  }
  phoneDirty = false;
}

void showMapScreen(const UiSnapshot &snap) {
  double lat = 0;
  double lon = 0;
  bool havePos = false;
  if (snap.state == GpsState::Fix && !std::isnan(snap.lat)) {
    lat = snap.lat;
    lon = snap.lon;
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
  if (screen == Screen::Gps) {
    showGpsScreen(snap);
  } else if (screen == Screen::Phone) {
    phoneDirty = true;
    showPhoneScreen();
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

  if (screen == Screen::Gps) {
    if (y <= 36 && x >= 300 && x < 384) {
      btStartScan();
      switchScreen(Screen::Phone, snap);
    } else if (y <= 36 && x >= 392) {
      switchScreen(Screen::Map, snap);
    }
    return;
  }

  if (screen == Screen::Phone) {
    if (y <= 36 && x >= 300 && x < 384) {
      btStartScan();
      phoneDirty = true;
      return;
    }
    if (y <= 36 && x >= 392) {
      btStopScan();
      switchScreen(Screen::Gps, snap);
      return;
    }
    const size_t n = btDeviceCount();
    for (size_t i = 0; i < n && i < 6; i++) {
      const int top = 68 + static_cast<int>(i) * 34;
      if (y >= top && y <= top + 30 && x >= 12 && x <= 468) {
        btConnectIndex(i);
        switchScreen(Screen::Gps, snap);
        return;
      }
    }
    return;
  }

  if (mapHitSpeed(x, y)) {
    switchScreen(Screen::Gps, snap);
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
    if (screen == Screen::Gps) {
      switchScreen(Screen::Map, snap);
    } else {
      switchScreen(Screen::Gps, snap);
    }
  }
  wasDown = down;
}

}  // namespace

void setup() {
  Serial.begin(115200);

  pinMode(PIN_LED_R, OUTPUT);
  pinMode(PIN_LED_G, OUTPUT);
  pinMode(PIN_LED_B, OUTPUT);
  pinMode(PIN_BOOT, INPUT_PULLUP);
  pinMode(PIN_AUDIO_EN, OUTPUT);
  digitalWrite(PIN_AUDIO_EN, HIGH);
  setLed(true, false, false);

  pinMode(PIN_LCD_BL, OUTPUT);
  digitalWrite(PIN_LCD_BL, HIGH);

  tft.init();
  tft.setRotation(1);
  loadTouchCal();
  mapSetPump(pumpGps);

  mountSd();
  trackBegin(sdOk);
  btBegin();

  UiSnapshot boot = readSnapshot();
  showGpsScreen(boot);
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

  if (screen == Screen::Phone) {
    static size_t lastPhoneCount = 0;
    static bool lastScanning = false;
    if (phoneDirty || btDeviceCount() != lastPhoneCount || btScanning() != lastScanning) {
      lastPhoneCount = btDeviceCount();
      lastScanning = btScanning();
      showPhoneScreen();
    }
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

  if (!chromeDrawn) {
    drawChrome();
  }
  if (!snapshotChanged(snap, lastDrawn)) {
    return;
  }
  drawGps(snap);
  lastDrawn = snap;
}
