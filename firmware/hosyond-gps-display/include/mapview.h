#pragma once

#include <TFT_eSPI.h>

using GpsPumpFn = void (*)();

void mapSetPump(GpsPumpFn pump);
void mapSetTheme(int theme);
void mapDraw(TFT_eSPI &tft, bool sdOk, int zoom, double lat, double lon, bool havePos, int mph,
             const char *status, const char *saveStatus);
bool mapHitZoomOut(int x, int y);
bool mapHitZoomIn(int x, int y);
bool mapHitSave(int x, int y);
bool mapHitSpeed(int x, int y);
bool mapHitSettings(int x, int y);
int mapClampZoom(int zoom);
