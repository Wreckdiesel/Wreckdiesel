#pragma once

#include <TFT_eSPI.h>
#include <stdint.h>

void wifiScanBegin();
void wifiScanStart();
bool wifiScanPoll();
bool wifiScanBusy();
void wifiScanDraw(TFT_eSPI &tft, uint8_t themeIndex);
bool wifiScanHitScan(TFT_eSPI &tft, int x, int y);
bool wifiScanHitBack(TFT_eSPI &tft, int x, int y);
