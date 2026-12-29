#pragma once

#include <TFT_eSPI.h>

// Built-in boot splash. Replace the drawing in src/splash.cpp, or set
// SPLASH_USE_BITMAP to 1 and replace the RGB565 pixels in include/splash_image.h.
void splashShow(TFT_eSPI &tft);
