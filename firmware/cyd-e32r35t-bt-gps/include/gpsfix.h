#pragma once

#include <cmath>
#include <cstdint>

struct GpsFix {
  bool valid = false;
  double lat = 0;
  double lon = 0;
  double mph = -1;
  double heading = -1;
  double altitudeM = NAN;
  int sats = -1;
  double hdop = NAN;
  double accuracyM = NAN;
  uint32_t updatedMs = 0;
};
