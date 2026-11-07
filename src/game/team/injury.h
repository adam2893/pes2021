// Player_InjuryCountdown (game 0x14132F870, confidence probable, read in part): +0x148 counts the days out and
// drops by the days passed. fidelity: exact on the one injured player of probe 39 (tests/game/injury_countdown_test.cpp).
#pragma once

namespace pes::team {

inline int injury_countdown(int days_out, int days_passed) {
  return days_out > days_passed ? days_out - days_passed : 0;
}

}  // namespace pes::team
