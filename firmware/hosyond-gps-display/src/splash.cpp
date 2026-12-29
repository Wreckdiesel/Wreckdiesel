#include "splash.h"

#include "splash_image.h"

namespace {

constexpr uint32_t kSplashMs = 1800;

void drawBitmap(TFT_eSPI &tft) {
  const int scaleX = tft.width() / kSplashWidth;
  const int scaleY = tft.height() / kSplashHeight;
  const int scale = scaleX < scaleY ? scaleX : scaleY;
  const int drawW = kSplashWidth * scale;
  const int drawH = kSplashHeight * scale;
  const int x0 = (tft.width() - drawW) / 2;
  const int y0 = (tft.height() - drawH) / 2;
  for (int y = 0; y < kSplashHeight; y++) {
    for (int x = 0; x < kSplashWidth; x++) {
      tft.fillRect(x0 + x * scale, y0 + y * scale, scale, scale,
                   kSplashPixels[y * kSplashWidth + x]);
    }
  }
}

void drawBuiltin(TFT_eSPI &tft) {
  tft.fillScreen(0x0010);
  const int cx = tft.width() / 2;
  const int cy = tft.height() / 2 - 12;
  const int radius = (tft.width() < tft.height() ? tft.width() : tft.height()) / 4;
  tft.fillCircle(cx, cy, radius, 0x07FF);
  tft.fillCircle(cx, cy, radius - 10, 0x0010);
  tft.fillCircle(cx, cy, 10, TFT_WHITE);
  tft.setTextDatum(TC_DATUM);
  tft.setTextColor(TFT_WHITE, 0x0010);
  tft.drawString("GPS", cx, cy + radius + 16, tft.width() >= 300 ? 4 : 2);
  tft.setTextColor(0x07FF, 0x0010);
  tft.drawString("SPEED", cx, cy + radius + (tft.width() >= 300 ? 48 : 36), 2);
}

}  // namespace

void splashShow(TFT_eSPI &tft) {
#if SPLASH_USE_BITMAP
  tft.fillScreen(TFT_BLACK);
  drawBitmap(tft);
#else
  drawBuiltin(tft);
#endif
  delay(kSplashMs);
}
