// Player_InjuryCountdown (game 0x14132F870, confidence probable, read in part): +0x148 counts the days out and
// drops by the days passed. fidelity: exact on the one injured player of probe 39 (tests/game/injury_countdown_test.cpp).
#pragma once

namespace pes::team {

inline int injury_countdown(int days_out, int days_passed) {
  return days_out > days_passed ? days_out - days_passed : 0;
}

// FUN_14150F7D0 (game, read 2026-12-02 from the disassembly, probable), general mode as the fatigue roll calls it (flag 1, kind 4):
// the injury type for `days` out, a pick from a band's list with one Below(list size) when the list holds two or more:
// < 7 -> 0 (no draw); 7..13 {2, 4}; 14..20 {2, 4, 6, 5}; 21..60 {6, 5, 7}; 61..149 {6, 7}; 150..200 {6, 8}; >= 201 {6, 9}.
// The caller posts the type to the manager's message table (EditData +0x1819548, not modelled: news is S1d); the player record
// keeps only the days. The other mode (kind 3, flag 0: 4 below 14 days, else 5, no draw) has no caller here.
template <class Rng>
int injury_type(int days, Rng& rng) {
  static constexpr int k7[] = {2, 4}, k14[] = {2, 4, 6, 5}, k21[] = {6, 5, 7}, k61[] = {6, 7}, k150[] = {6, 8}, k201[] = {6, 9};
  auto pick = [&](const int* l, unsigned n) { return l[rng.below(n)]; };
  if (days < 7) return 0;
  if (days < 14) return pick(k7, 2);
  if (days < 21) return pick(k14, 4);
  if (days < 61) return pick(k21, 3);
  if (days < 150) return pick(k61, 2);
  if (days < 201) return pick(k150, 2);
  return pick(k201, 2);
}

}  // namespace pes::team
