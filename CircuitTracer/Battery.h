#pragma once
#include <stdint.h>

namespace tracer {
// A rough, voltage-based indication for a single-cell LiPo, not a fuel gauge.
constexpr int8_t batteryBars(uint16_t mv) {
  return mv < 2800 || mv > 4350 ? -1 :
         mv >= 3950 ? 3 :
         mv >= 3750 ? 2 :
         mv >= 3550 ? 1 : 0;
}
}
