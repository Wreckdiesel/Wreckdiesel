#pragma once

#include <TFT_eSPI.h>
#include <stdint.h>

struct AppSettings {
  uint8_t rotation = 1;
  uint8_t theme = 0;
};

void settingsLoad(AppSettings &settings);
void settingsSave(const AppSettings &settings);
bool settingsLoadSd(AppSettings &settings);
bool settingsSaveSd(const AppSettings &settings);
void settingsDraw(TFT_eSPI &tft, const AppSettings &settings, bool restartArmed);
int settingsHitRotation(TFT_eSPI &tft, int x, int y);
int settingsHitTheme(TFT_eSPI &tft, int x, int y);
bool settingsHitRestart(TFT_eSPI &tft, int x, int y);
bool settingsHitBack(TFT_eSPI &tft, int x, int y);
const char *rotationName(uint8_t rotation);
