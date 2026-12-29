#pragma once

#include <TFT_eSPI.h>
#include <stdint.h>

void wifiScanBegin();
void wifiScanStart();
bool wifiScanPoll();
bool wifiScanBusy();
int wifiPaneWidth(TFT_eSPI &tft);
void wifiScanDraw(TFT_eSPI &tft);
bool wifiScanHitRescan(TFT_eSPI &tft, int x, int y);
