#include "mapview.h"

#include <SD.h>

#include <cmath>
#include <cstdint>
#include <cstdio>

#include "track.h"

namespace {

constexpr int kTile = 256;
constexpr int kMapTop = 28;
constexpr int kMapBottom = 292;
constexpr int kMinZoom = 12;
constexpr int kMaxZoom = 18;

GpsPumpFn pumpFn = nullptr;

void pump() {
  if (pumpFn) {
    pumpFn();
  }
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
    if (sy + 1 <= kMapTop || sy >= kMapBottom) {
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
    if (width > 0 && sy >= kMapTop && sy < kMapBottom) {
      tft.pushImage(dstX, sy, width, 1, row + srcX);
    }
  }
  file.close();
  tft.setSwapBytes(false);
  return true;
}

void drawGrid(TFT_eSPI &tft) {
  tft.fillRect(0, kMapTop, tft.width(), kMapBottom - kMapTop, TFT_BLACK);
  for (int x = 0; x < tft.width(); x += 40) {
    tft.drawFastVLine(x, kMapTop, kMapBottom - kMapTop, TFT_DARKGREY);
  }
  for (int y = kMapTop; y < kMapBottom; y += 40) {
    tft.drawFastHLine(0, y, tft.width(), TFT_DARKGREY);
  }
}

void drawTrackAndPosition(TFT_eSPI &tft, int zoom, double centerLat, double centerLon,
                          bool havePos) {
  double centerX = 0;
  double centerY = 0;
  latLonToWorld(centerLat, centerLon, zoom, centerX, centerY);
  const int midX = tft.width() / 2;
  const int midY = (kMapTop + kMapBottom) / 2;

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
      tft.drawLine(prevX, prevY, sx, sy, TFT_YELLOW);
    }
    prevX = sx;
    prevY = sy;
    havePrev = true;
    if ((i & 31) == 0) {
      pump();
    }
  }

  if (havePos) {
    tft.fillCircle(midX, midY, 5, TFT_CYAN);
    tft.drawCircle(midX, midY, 6, TFT_WHITE);
  }
}

}  // namespace

void mapSetPump(GpsPumpFn pump) { pumpFn = pump; }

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
  zoom = mapClampZoom(zoom);
  tft.fillRect(0, 0, tft.width(), kMapTop, TFT_NAVY);
  tft.setTextDatum(ML_DATUM);
  tft.setTextColor(TFT_WHITE, TFT_NAVY);
  char top[40];
  snprintf(top, sizeof(top), "MAP  z%d  %s", zoom, sdOk ? "SD" : "NO SD");
  tft.drawString(top, 8, 14, 2);
  tft.setTextDatum(MR_DATUM);
  if (mph >= 0) {
    char speed[16];
    snprintf(speed, sizeof(speed), "%d mph", mph);
    tft.drawString(speed, tft.width() - 8, 14, 2);
  } else {
    tft.drawString("-- mph", tft.width() - 8, 14, 2);
  }

  drawGrid(tft);

  bool drewTile = false;
  if (sdOk && havePos) {
    double centerX = 0;
    double centerY = 0;
    latLonToWorld(lat, lon, zoom, centerX, centerY);
    const int midX = tft.width() / 2;
    const int midY = (kMapTop + kMapBottom) / 2;
    const int left = static_cast<int>(floor(centerX)) - midX;
    const int top = static_cast<int>(floor(centerY)) - midY;
    const int right = left + tft.width();
    const int bottom = top + (kMapBottom - kMapTop);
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
        const int screenY = ty * kTile - top + kMapTop;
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
    tft.setTextColor(TFT_ORANGE, TFT_BLACK);
    tft.drawString(sdOk ? "NO MAP TILES" : "NO SD CARD", tft.width() / 2, kMapTop + 8, 2);
  }

  if (havePos) {
    drawTrackAndPosition(tft, zoom, lat, lon, true);
  } else {
    tft.setTextDatum(MC_DATUM);
    tft.setTextColor(TFT_RED, TFT_BLACK);
    tft.drawString("WAITING FOR FIX", tft.width() / 2, (kMapTop + kMapBottom) / 2, 4);
  }

  tft.fillRect(0, kMapBottom, tft.width(), tft.height() - kMapBottom, TFT_BLACK);
  tft.fillRoundRect(4, 296, 48, 20, 4, TFT_DARKGREY);
  tft.fillRoundRect(56, 296, 48, 20, 4, TFT_DARKGREY);
  tft.fillRoundRect(112, 296, 80, 20, 4, TFT_DARKGREEN);
  tft.fillRoundRect(200, 296, 90, 20, 4, TFT_BLUE);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(TFT_WHITE, TFT_DARKGREY);
  tft.drawString("-", 28, 306, 2);
  tft.drawString("+", 80, 306, 2);
  tft.setTextColor(TFT_WHITE, TFT_DARKGREEN);
  tft.drawString("SAVE", 152, 306, 2);
  tft.setTextColor(TFT_WHITE, TFT_BLUE);
  tft.drawString("SPEED", 245, 306, 2);
  tft.setTextDatum(ML_DATUM);
  tft.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
  tft.drawString(saveStatus && saveStatus[0] ? saveStatus : status, 300, 306, 2);
}

bool mapHitZoomOut(int x, int y) { return x >= 4 && x <= 52 && y >= 296 && y <= 316; }

bool mapHitZoomIn(int x, int y) { return x >= 56 && x <= 104 && y >= 296 && y <= 316; }

bool mapHitSave(int x, int y) { return x >= 112 && x <= 192 && y >= 296 && y <= 316; }

bool mapHitSpeed(int x, int y) { return x >= 200 && x <= 290 && y >= 296 && y <= 316; }
