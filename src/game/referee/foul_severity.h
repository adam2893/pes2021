// Referee foul severity, fidelity: exact (static, instruction-level; see FINDINGS 2026-11-02).
#pragma once
#include <cstdint>

namespace pes::referee {

struct FoulThresholds {
  uint8_t t1, t2, t3;
};

// Data, not constants in logic. The zone pair {60,80} matches the game at run time
// (P1 capture, FINDINGS 2026-11-03; replay cases in tests/behaviour/referee/).
struct RefereeRules {
  FoulThresholds normal{40, 80, 110};
  FoulThresholds zone{60, 80, 110};
};

// The flag is the penalty-restart zone: inside the box the fouling team defends (probable, FINDINGS
// 2026-11-03 team direction). The name stays neutral until that is confirmed at run time.
FoulThresholds foul_thresholds(bool in_zone_band_positive_side, const RefereeRules& rules = {});

// Severity 0..4. Labels (3 yellow, 4 red) are guess.
uint8_t score_to_severity(uint8_t score, FoulThresholds t);

}  // namespace pes::referee
