#pragma once

#include <TFT_eSPI.h>

void touchBegin(TFT_eSPI &tft, uint8_t rotation);
bool touchRead(TFT_eSPI &tft, uint16_t &x, uint16_t &y);
void touchRecalibrate(TFT_eSPI &tft, uint8_t rotation);
