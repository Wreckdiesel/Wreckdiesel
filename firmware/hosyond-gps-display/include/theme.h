#pragma once

#include <TFT_eSPI.h>
#include <cstdint>

struct Theme {
  const char *name;
  uint16_t bg;
  uint16_t fg;
  uint16_t muted;
  uint16_t accent;
  uint16_t bar;
  uint16_t track;
  uint16_t pos;
};

constexpr int kThemeCount = 4;
const Theme &themeAt(int index);
int themeClamp(int index);
