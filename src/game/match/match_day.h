// ML quick-sim of one CPU-vs-CPU match, every generator draw in the game's order: squads (CPU auto-lineup, bench
// keys, substitutions), outcome and score, knockout rules, extra time, goal events and the post-match draws.
// Ports Team_AutoSelectLineup (mode 3), MatchSim_BuildSquads, MatchSim_SimCpuMatch, MatchSim_PickGoalEventPlayer and
// the MatchSim_PostMatch draw loop (addresses in db/seeds), as modelled by src/tools/analysis/matchday36.py.
// fidelity: exact on 47 of 47 probe 36 CPU matches (generator state after each match; tests/game/match_day_test.cpp).
// Not ported: matches with the user's club (other path), penalty shootouts' call sites (logic in match_sim.h),
// the redraw rule for regulations with penalties beyond probe 36, everything the sim writes besides goals.
#pragma once
#include <array>
#include <cstdint>
#include <vector>

#include "competition/league_order.h"
#include "competition/match_sim.h"
#include "team/rating.h"

namespace pes::match {

struct SimPlayer {
  std::array<int32_t, pes::team::kGetters> g{};  // Player_GetField ids 0..0x28
  int cond = 2;           // +0x147 & 7, condition level
  int stamina = 100;      // +0x146 & 0x7F
  bool available = true;  // +0x148 byte == 0
  bool post_draw = true;  // +0x14A bit 0 clear: MatchSim_PostMatch draws for this player
  int flag(int raw_pos) const;  // playable flag for a raw position code (table 0x142978F90)
};

struct SimTeam {
  std::vector<SimPlayer> roster;   // team +0x14C order
  std::array<uint8_t, 11> pos{};   // formation +0x40: raw position code per slot
  std::array<uint8_t, 11> slots{}; // formation +0x220: roster index per starting slot (used when not CPU)
  bool cpu = true;                 // team +0x41D == 0xFF: lineup picked by Team_AutoSelectLineup
  size_t post_count = 0;           // team +0x424 bits 16..22 (roster count the post-match loop walks)
};

// Team_AutoSelectLineup, mode 3: roster index per starting slot (-1 = empty).
std::array<int, 11> auto_lineup(const SimTeam& team, const pes::team::RatingTables& t);
// All 40 slots of a mode 3 rebuild (roster index per slot, -1 = empty): the XI, then the bench Lineup_AssignB builds (see the .cpp).
std::array<int, 40> auto_lineup_slots(const SimTeam& team, const pes::team::RatingTables& t, int cap);  // cap: lineup context +8
// The same with the starters `keep` holds (roster index per slot, -1 = open) locked in their slots; only the open slots are picked.
std::array<int, 11> auto_lineup(const SimTeam& team, const pes::team::RatingTables& t, const std::array<int, 11>& keep);

struct MatchGoalsOut {
  pes::competition::MatchOutcome outcome = pes::competition::kDraw;
  pes::competition::MatchGoals goals;
  std::array<int, 11> start_home{}, start_away{};  // starters per slot before substitutions (-1 = empty): for CPU
                                                   // sides the auto-lineup, which the game writes to the formation
  std::vector<int> xi_home, xi_away;  // final XI (substitutes in their slots), roster indices in slot order: the
                                      // 11 lineup entries the game writes to the match record (+0x24, 16 bytes each)
};

// One CPU match. rules.first_* hold the first-leg goals when rules.leg == 1.
MatchGoalsOut sim_cpu_match(const SimTeam& home, const SimTeam& away, const pes::competition::TieRules& rules,
                            const pes::team::RatingTables& t, pes::competition::Xorshift128& rng);

}  // namespace pes::match
