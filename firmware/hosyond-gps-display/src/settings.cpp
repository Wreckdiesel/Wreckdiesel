#include "settings.h"

#include <Preferences.h>

#include "theme.h"

namespace {

Preferences prefs;

int buttonTop(TFT_eSPI &tft) { return tft.height() > 280 ? 56 : 36; }
int buttonH(TFT_eSPI &tft) { return tft.height() > 280 ? 36 : 28; }

}  // namespace

void settingsLoad(AppSettings &settings) {
  prefs.begin("gpsmap", true);
  settings.rotation = prefs.getUChar("rot", 1) & 3;
  settings.theme = static_cast<uint8_t>(themeClamp(prefs.getUChar("theme", 0)));
  prefs.end();
}

void settingsSave(const AppSettings &settings) {
  prefs.begin("gpsmap", false);
  prefs.putUChar("rot", settings.rotation & 3);
  prefs.putUChar("theme", static_cast<uint8_t>(themeClamp(settings.theme)));
  prefs.end();
}

const char *rotationName(uint8_t rotation) {
  switch (rotation & 3) {
    case 0:
      return "PORTRAIT";
    case 1:
      return "LANDSCAPE";
    case 2:
      return "PORT FLIP";
    default:
      return "LAND FLIP";
  }
}

void settingsDraw(TFT_eSPI &tft, const AppSettings &settings) {
  const Theme &theme = themeAt(settings.theme);
  tft.fillScreen(theme.bg);
  tft.setTextDatum(TC_DATUM);
  tft.setTextColor(theme.fg, theme.bg);
  tft.drawString("SETTINGS", tft.width() / 2, 8, 4);

  const int top = buttonTop(tft);
  const int h = buttonH(tft);
  const int gap = 6;
  const int w = (tft.width() - 24 - gap) / 2;

  tft.setTextDatum(TL_DATUM);
  tft.setTextColor(theme.muted, theme.bg);
  tft.drawString("ORIENTATION", 12, top - 16, 2);

  for (int i = 0; i < 4; i++) {
    const int col = i % 2;
    const int row = i / 2;
    const int x = 12 + col * (w + gap);
    const int y = top + row * (h + gap);
    const bool on = settings.rotation == i;
    tft.fillRoundRect(x, y, w, h, 4, on ? theme.accent : theme.bar);
    tft.setTextDatum(MC_DATUM);
    tft.setTextColor(on ? theme.bg : TFT_WHITE, on ? theme.accent : theme.bar);
    tft.drawString(rotationName(i), x + w / 2, y + h / 2, 2);
  }

  const int themeTop = top + 2 * (h + gap) + 18;
  tft.setTextDatum(TL_DATUM);
  tft.setTextColor(theme.muted, theme.bg);
  tft.drawString("THEME", 12, themeTop - 16, 2);
  for (int i = 0; i < kThemeCount; i++) {
    const int col = i % 2;
    const int row = i / 2;
    const int x = 12 + col * (w + gap);
    const int y = themeTop + row * (h + gap);
    const Theme &choice = themeAt(i);
    const bool on = settings.theme == i;
    tft.fillRoundRect(x, y, w, h, 4, on ? choice.accent : choice.bar);
    tft.setTextDatum(MC_DATUM);
    tft.setTextColor(TFT_WHITE, on ? choice.accent : choice.bar);
    tft.drawString(choice.name, x + w / 2, y + h / 2, 2);
  }

  tft.fillRoundRect(12, tft.height() - h - 8, tft.width() - 24, h, 4, theme.accent);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(theme.bg, theme.accent);
  tft.drawString("BACK", tft.width() / 2, tft.height() - h / 2 - 8, 2);
}

int settingsHitRotation(TFT_eSPI &tft, int x, int y) {
  const int top = buttonTop(tft);
  const int h = buttonH(tft);
  const int gap = 6;
  const int w = (tft.width() - 24 - gap) / 2;
  for (int i = 0; i < 4; i++) {
    const int bx = 12 + (i % 2) * (w + gap);
    const int by = top + (i / 2) * (h + gap);
    if (x >= bx && x <= bx + w && y >= by && y <= by + h) {
      return i;
    }
  }
  return -1;
}

int settingsHitTheme(TFT_eSPI &tft, int x, int y) {
  const int top = buttonTop(tft);
  const int h = buttonH(tft);
  const int gap = 6;
  const int w = (tft.width() - 24 - gap) / 2;
  const int themeTop = top + 2 * (h + gap) + 18;
  for (int i = 0; i < kThemeCount; i++) {
    const int bx = 12 + (i % 2) * (w + gap);
    const int by = themeTop + (i / 2) * (h + gap);
    if (x >= bx && x <= bx + w && y >= by && y <= by + h) {
      return i;
    }
  }
  return -1;
}

bool settingsHitBack(TFT_eSPI &tft, int x, int y) {
  const int h = buttonH(tft);
  return x >= 12 && x <= tft.width() - 12 && y >= tft.height() - h - 8 && y <= tft.height() - 8;
}
