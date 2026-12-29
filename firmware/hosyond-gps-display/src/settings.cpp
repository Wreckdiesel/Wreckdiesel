#include "settings.h"

#include <Preferences.h>
#include <SD.h>

#include "theme.h"

namespace {

Preferences prefs;

int buttonTop(TFT_eSPI &tft) {
  if (tft.height() >= 400) {
    return 48;
  }
  if (tft.height() >= 300) {
    return 40;
  }
  return 28;
}

int buttonH(TFT_eSPI &tft) {
  if (tft.height() >= 400) {
    return 36;
  }
  if (tft.height() >= 300) {
    return 30;
  }
  return 24;
}

int buttonGap(TFT_eSPI &tft) { return tft.height() >= 300 ? 6 : 4; }

int themeTop(TFT_eSPI &tft) {
  return buttonTop(tft) + 2 * (buttonH(tft) + buttonGap(tft)) + (tft.height() >= 300 ? 18 : 14);
}

int actionY(TFT_eSPI &tft) { return tft.height() - buttonH(tft) - 8; }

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

bool settingsLoadSd(AppSettings &settings) {
  File file = SD.open("/settings.cfg", FILE_READ);
  if (!file) {
    return false;
  }
  bool haveRot = false;
  bool haveTheme = false;
  AppSettings loaded = settings;
  while (file.available()) {
    String line = file.readStringUntil('\n');
    line.trim();
    if (line.startsWith("rotation=")) {
      loaded.rotation = static_cast<uint8_t>(line.substring(9).toInt()) & 3;
      haveRot = true;
    } else if (line.startsWith("theme=")) {
      loaded.theme = static_cast<uint8_t>(themeClamp(line.substring(6).toInt()));
      haveTheme = true;
    }
  }
  file.close();
  if (!haveRot && !haveTheme) {
    return false;
  }
  settings = loaded;
  return true;
}

bool settingsSaveSd(const AppSettings &settings) {
  if (SD.exists("/settings.cfg")) {
    SD.remove("/settings.cfg");
  }
  File file = SD.open("/settings.cfg", FILE_WRITE);
  if (!file) {
    return false;
  }
  file.printf("rotation=%u\n", settings.rotation & 3);
  file.printf("theme=%u\n", static_cast<unsigned>(themeClamp(settings.theme)));
  file.close();
  return true;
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

void settingsDraw(TFT_eSPI &tft, const AppSettings &settings, bool restartArmed) {
  const Theme &theme = themeAt(settings.theme);
  tft.fillScreen(theme.bg);
  tft.setTextDatum(TC_DATUM);
  tft.setTextColor(theme.fg, theme.bg);
  tft.drawString("SETTINGS", tft.width() / 2, 6, tft.height() >= 300 ? 4 : 2);

  const int top = buttonTop(tft);
  const int h = buttonH(tft);
  const int gap = buttonGap(tft);
  const int w = (tft.width() - 24 - gap) / 2;

  tft.setTextDatum(TL_DATUM);
  tft.setTextColor(theme.muted, theme.bg);
  tft.drawString("ORIENTATION", 12, top - 14, 2);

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

  const int themesY = themeTop(tft);
  tft.setTextDatum(TL_DATUM);
  tft.setTextColor(theme.muted, theme.bg);
  tft.drawString("THEME", 12, themesY - 14, 2);
  for (int i = 0; i < kThemeCount; i++) {
    const int col = i % 2;
    const int row = i / 2;
    const int x = 12 + col * (w + gap);
    const int y = themesY + row * (h + gap);
    const Theme &choice = themeAt(i);
    const bool on = settings.theme == i;
    tft.fillRoundRect(x, y, w, h, 4, on ? choice.accent : choice.bar);
    tft.setTextDatum(MC_DATUM);
    tft.setTextColor(TFT_WHITE, on ? choice.accent : choice.bar);
    tft.drawString(choice.name, x + w / 2, y + h / 2, 2);
  }

  const int y = actionY(tft);
  tft.fillRoundRect(12, y, w, h, 4, restartArmed ? TFT_RED : TFT_MAROON);
  tft.fillRoundRect(12 + w + gap, y, w, h, 4, theme.accent);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(TFT_WHITE, restartArmed ? TFT_RED : TFT_MAROON);
  tft.drawString(restartArmed ? "CONFIRM" : "RESTART", 12 + w / 2, y + h / 2, 2);
  tft.setTextColor(theme.bg, theme.accent);
  tft.drawString("BACK", 12 + w + gap + w / 2, y + h / 2, 2);
}

int settingsHitRotation(TFT_eSPI &tft, int x, int y) {
  const int top = buttonTop(tft);
  const int h = buttonH(tft);
  const int gap = buttonGap(tft);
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
  const int h = buttonH(tft);
  const int gap = buttonGap(tft);
  const int w = (tft.width() - 24 - gap) / 2;
  const int themesY = themeTop(tft);
  for (int i = 0; i < kThemeCount; i++) {
    const int bx = 12 + (i % 2) * (w + gap);
    const int by = themesY + (i / 2) * (h + gap);
    if (x >= bx && x <= bx + w && y >= by && y <= by + h) {
      return i;
    }
  }
  return -1;
}

bool settingsHitRestart(TFT_eSPI &tft, int x, int y) {
  const int h = buttonH(tft);
  const int gap = buttonGap(tft);
  const int w = (tft.width() - 24 - gap) / 2;
  const int by = actionY(tft);
  return x >= 12 && x <= 12 + w && y >= by && y <= by + h;
}

bool settingsHitBack(TFT_eSPI &tft, int x, int y) {
  const int h = buttonH(tft);
  const int gap = buttonGap(tft);
  const int w = (tft.width() - 24 - gap) / 2;
  const int bx = 12 + w + gap;
  const int by = actionY(tft);
  return x >= bx && x <= bx + w && y >= by && y <= by + h;
}
