#include "foul_severity.h"

namespace pes::referee {

FoulThresholds foul_thresholds(bool in_zone_band_positive_side, const RefereeRules& rules) {
  return in_zone_band_positive_side ? rules.zone : rules.normal;
}

uint8_t score_to_severity(uint8_t score, FoulThresholds t) {
  if (score < t.t1) return 0;
  if (score < t.t2) {
    // 8-bit subtract, reached only when t2 > score >= t1, so t2 > t1 here.
    const uint8_t mid = static_cast<uint8_t>(t.t1 + (static_cast<uint8_t>(t.t2 - t.t1) >> 1));
    return score > mid ? 2 : 1;
  }
  return score < t.t3 ? 3 : 4;
}

}  // namespace pes::referee
