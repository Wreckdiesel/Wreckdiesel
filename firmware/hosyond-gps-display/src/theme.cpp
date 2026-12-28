#include "theme.h"

namespace {

const Theme kThemes[kThemeCount] = {
    {"NIGHT", TFT_BLACK, TFT_WHITE, TFT_DARKGREY, TFT_CYAN, TFT_NAVY, TFT_YELLOW, TFT_CYAN},
    {"DAY", TFT_WHITE, TFT_BLACK, TFT_DARKGREY, TFT_BLUE, TFT_NAVY, TFT_RED, TFT_BLUE},
    {"AMBER", TFT_BLACK, 0xFD20, 0xBC40, 0xFD20, 0x4208, 0xFFE0, 0xFD20},
    {"OCEAN", 0x0010, TFT_WHITE, 0x5D1C, TFT_CYAN, 0x000F, TFT_YELLOW, TFT_CYAN},
};

}  // namespace

int themeClamp(int index) {
  if (index < 0) {
    return 0;
  }
  if (index >= kThemeCount) {
    return kThemeCount - 1;
  }
  return index;
}

const Theme &themeAt(int index) { return kThemes[themeClamp(index)]; }
