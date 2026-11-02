// Referee foul severity, fidelity: exact (static, instruction-level; see FINDINGS 2026-11-02).
#pragma once
#include <cstdint>

namespace pes::referee {

struct FoulThresholds {
  uint8_t t1, t2, t3;
};

// Data, not constants in logic: the zone pair {60,80} is only `probable`
// (decoded from a static file value; confirm at run time, FINDINGS 2026-11-02).
struct RefereeRules {
  FoulThresholds normal{40, 80, 110};
  FoulThresholds zone{60, 80, 110};
};

// Which penalty box the flag means is NOT settled (FINDINGS 2026-11-02), hence the neutral name.
FoulThresholds foul_thresholds(bool in_zone_band_positive_side, const RefereeRules& rules = {});

// Severity 0..4. Labels (3 yellow, 4 red) are guess.
uint8_t score_to_severity(uint8_t score, FoulThresholds t);

}  // namespace pes::referee
