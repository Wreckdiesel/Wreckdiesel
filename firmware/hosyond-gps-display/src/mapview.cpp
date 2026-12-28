#include "mapview.h"

#include <SD.h>

#include <cmath>
#include <cstdint>
#include <cstdio>

#include "theme.h"
#include "track.h"

namespace {

constexpr int kTile = 256;
constexpr int kMinZoom = 12;
constexpr int kMaxZoom = 18;

GpsPumpFn pumpFn = nullptr;
int themeIndex = 0;

struct MapLayout {
  int top = 24;
  int bottom = 200;
  int btnY = 210;
  int btnH = 22;
  int zoomOutX = 4;
  int zoomInX = 40;
  int saveX = 76;
  int speedX = 130;
  int setX = 190;
  int btnW = 32;
  int saveW = 48;
  int speedW = 54;
  int setW = 40;
};

MapLayout layout;

void pump() {
  if (pumpFn) {
    pumpFn();
  }
}

void computeLayout(TFT_eSPI &tft) {
  layout.top = tft.height() > 280 ? 28 : 22;
  layout.btnH = tft.height() > 280 ? 22 : 20;
  layout.bottom = tft.height() - layout.btnH - 8;
  layout.btnY = layout.bottom + 4;
  layout.btnW = tft.width() > 300 ? 40 : 28;
  layout.saveW = tft.width() > 300 ? 64 : 46;
  layout.speedW = tft.width() > 300 ? 70 : 52;
  layout.setW = tft.width() > 300 ? 48 : 36;
  layout.zoomOutX = 4;
  layout.zoomInX = layout.zoomOutX + layout.btnW + 4;
  layout.saveX = layout.zoomInX + layout.btnW + 4;
  layout.speedX = layout.saveX + layout.saveW + 4;
  layout.setX = layout.speedX + layout.speedW + 4;
}

bool hit(int x, int y, int bx, int w) {
  return x >= bx && x <= bx + w && y >= layout.btnY && y <= layout.btnY + layout.btnH;
}

void latLonToWorld(double lat, double lon, int zoom, double &wx, double &wy) {
  const double n = static_cast<double>(1 << zoom);
  wx = (lon + 180.0) / 360.0 * n * kTile;
  const double latRad = lat * M_PI / 180.0;
  const double merc = log(tan(latRad) + 1.0 / cos(latRad));
  wy = (1.0 - merc / M_PI) / 2.0 * n * kTile;
}

bool drawTile565(TFT_eSPI &tft, int zoom, int tileX, int tileY, int screenX, int screenY) {
  char path[48];
  snprintf(path, sizeof(path), "/maps/%d/%d/%d.565", zoom, tileX, tileY);
  File file = SD.open(path, FILE_READ);
  if (!file) {
    return false;
  }
  if (file.size() < static_cast<size_t>(kTile * kTile * 2)) {
    file.close();
    return false;
  }

  uint16_t row[kTile];
  tft.setSwapBytes(true);
  for (int y = 0; y < kTile; y++) {
    const int sy = screenY + y;
    pump();
    if (sy + 1 <= layout.top || sy >= layout.bottom) {
      file.seek(static_cast<uint32_t>((y + 1) * kTile * 2));
      continue;
    }
    if (file.read(reinterpret_cast<uint8_t *>(row), kTile * 2) != kTile * 2) {
      file.close();
      tft.setSwapBytes(false);
      return false;
    }

    int srcX = 0;
    int dstX = screenX;
    int width = kTile;
    if (dstX < 0) {
      srcX = -dstX;
      width -= srcX;
      dstX = 0;
    }
    if (dstX + width > tft.width()) {
      width = tft.width() - dstX;
    }
    if (width > 0 && sy >= layout.top && sy < layout.bottom) {
      tft.pushImage(dstX, sy, width, 1, row + srcX);
    }
  }
  file.close();
  tft.setSwapBytes(false);
  return true;
}

void drawGrid(TFT_eSPI &tft, const Theme &theme) {
  tft.fillRect(0, layout.top, tft.width(), layout.bottom - layout.top, theme.bg);
  for (int x = 0; x < tft.width(); x += 40) {
    tft.drawFastVLine(x, layout.top, layout.bottom - layout.top, theme.muted);
  }
  for (int y = layout.top; y < layout.bottom; y += 40) {
    tft.drawFastHLine(0, y, tft.width(), theme.muted);
  }
}

void drawTrackAndPosition(TFT_eSPI &tft, const Theme &theme, int zoom, double centerLat,
                          double centerLon, bool havePos) {
  double centerX = 0;
  double centerY = 0;
  latLonToWorld(centerLat, centerLon, zoom, centerX, centerY);
  const int midX = tft.width() / 2;
  const int midY = (layout.top + layout.bottom) / 2;

  int prevX = 0;
  int prevY = 0;
  bool havePrev = false;
  const size_t n = trackCount();
  for (size_t i = 0; i < n; i++) {
    double lat = 0;
    double lon = 0;
    if (!trackPoint(i, lat, lon)) {
      continue;
    }
    double wx = 0;
    double wy = 0;
    latLonToWorld(lat, lon, zoom, wx, wy);
    const int sx = static_cast<int>(lround(wx - centerX)) + midX;
    const int sy = static_cast<int>(lround(wy - centerY)) + midY;
    if (havePrev) {
      tft.drawLine(prevX, prevY, sx, sy, theme.track);
    }
    prevX = sx;
    prevY = sy;
    havePrev = true;
    if ((i & 31) == 0) {
      pump();
    }
  }

  if (havePos) {
    tft.fillCircle(midX, midY, 5, theme.pos);
    tft.drawCircle(midX, midY, 6, theme.fg);
  }
}

void drawButton(TFT_eSPI &tft, int x, int w, const char *label, uint16_t fill) {
  tft.fillRoundRect(x, layout.btnY, w, layout.btnH, 3, fill);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(TFT_WHITE, fill);
  tft.drawString(label, x + w / 2, layout.btnY + layout.btnH / 2, 2);
}

}  // namespace

void mapSetPump(GpsPumpFn pump) { pumpFn = pump; }

void mapSetTheme(int theme) { themeIndex = theme; }

int mapClampZoom(int zoom) {
  if (zoom < kMinZoom) {
    return kMinZoom;
  }
  if (zoom > kMaxZoom) {
    return kMaxZoom;
  }
  return zoom;
}

void mapDraw(TFT_eSPI &tft, bool sdOk, int zoom, double lat, double lon, bool havePos, int mph,
             const char *status, const char *saveStatus) {
  const Theme &theme = themeAt(themeIndex);
  computeLayout(tft);
  zoom = mapClampZoom(zoom);
  tft.fillRect(0, 0, tft.width(), layout.top, theme.bar);
  tft.setTextDatum(ML_DATUM);
  tft.setTextColor(TFT_WHITE, theme.bar);
  char top[40];
  snprintf(top, sizeof(top), "MAP z%d %s", zoom, sdOk ? "SD" : "NO SD");
  tft.drawString(top, 6, layout.top / 2, 2);
  tft.setTextDatum(MR_DATUM);
  if (mph >= 0) {
    char speed[16];
    snprintf(speed, sizeof(speed), "%d mph", mph);
    tft.drawString(speed, tft.width() - 6, layout.top / 2, 2);
  } else {
    tft.drawString("-- mph", tft.width() - 6, layout.top / 2, 2);
  }

  drawGrid(tft, theme);

  bool drewTile = false;
  if (sdOk && havePos) {
    double centerX = 0;
    double centerY = 0;
    latLonToWorld(lat, lon, zoom, centerX, centerY);
    const int midX = tft.width() / 2;
    const int midY = (layout.top + layout.bottom) / 2;
    const int left = static_cast<int>(floor(centerX)) - midX;
    const int top = static_cast<int>(floor(centerY)) - midY;
    const int right = left + tft.width();
    const int bottom = top + (layout.bottom - layout.top);
    const int tileX0 = left / kTile;
    const int tileY0 = top / kTile;
    const int tileX1 = (right - 1) / kTile;
    const int tileY1 = (bottom - 1) / kTile;
    const int maxTile = (1 << zoom) - 1;

    for (int ty = tileY0; ty <= tileY1; ty++) {
      for (int tx = tileX0; tx <= tileX1; tx++) {
        pump();
        if (tx < 0 || ty < 0 || tx > maxTile || ty > maxTile) {
          continue;
        }
        const int screenX = tx * kTile - left;
        const int screenY = ty * kTile - top + layout.top;
        if (drawTile565(tft, zoom, tx, ty, screenX, screenY)) {
          drewTile = true;
        } else {
          tft.fillRect(screenX, screenY, kTile, kTile, tft.color565(30, 30, 30));
        }
      }
    }
  }

  if (!drewTile) {
    tft.setTextDatum(TC_DATUM);
    tft.setTextColor(TFT_ORANGE, theme.bg);
    tft.drawString(sdOk ? "NO MAP TILES" : "NO SD CARD", tft.width() / 2, layout.top + 6, 2);
  }

  if (havePos) {
    drawTrackAndPosition(tft, theme, zoom, lat, lon, true);
  } else {
    tft.setTextDatum(MC_DATUM);
    tft.setTextColor(TFT_RED, theme.bg);
    tft.drawString("NO FIX", tft.width() / 2, (layout.top + layout.bottom) / 2, 4);
  }

  tft.fillRect(0, layout.bottom, tft.width(), tft.height() - layout.bottom, theme.bg);
  drawButton(tft, layout.zoomOutX, layout.btnW, "-", TFT_DARKGREY);
  drawButton(tft, layout.zoomInX, layout.btnW, "+", TFT_DARKGREY);
  drawButton(tft, layout.saveX, layout.saveW, "SAVE", TFT_DARKGREEN);
  drawButton(tft, layout.speedX, layout.speedW, "SPEED", TFT_BLUE);
  drawButton(tft, layout.setX, layout.setW, "SET", TFT_NAVY);
  if (layout.setX + layout.setW + 4 < tft.width() - 4) {
    tft.setTextDatum(ML_DATUM);
    tft.setTextColor(theme.muted, theme.bg);
    tft.drawString(saveStatus && saveStatus[0] ? saveStatus : status, layout.setX + layout.setW + 6,
                   layout.btnY + layout.btnH / 2, 2);
  }
}

bool mapHitZoomOut(int x, int y) { return hit(x, y, layout.zoomOutX, layout.btnW); }
bool mapHitZoomIn(int x, int y) { return hit(x, y, layout.zoomInX, layout.btnW); }
bool mapHitSave(int x, int y) { return hit(x, y, layout.saveX, layout.saveW); }
bool mapHitSpeed(int x, int y) { return hit(x, y, layout.speedX, layout.speedW); }
bool mapHitSettings(int x, int y) { return hit(x, y, layout.setX, layout.setW); }
