// ML quick-sim of one CPU-vs-CPU match, every generator draw in the game's order: squads (CPU auto-lineup, bench
// keys, substitutions), outcome and score, knockout rules, extra time, goal events and the post-match draws.
// Ports Team_AutoSelectLineup (mode 3), MatchSim_BuildSquads, MatchSim_SimCpuMatch, MatchSim_PickGoalEventPlayer and
// the MatchSim_PostMatch draw loop (addresses in db/seeds), as modelled by src/tools/analysis/matchday36.py.
// fidelity: exact on 47 of 47 probe 36 CPU matches (generator state after each match; tests/game/match_day_test.cpp).
// Not ported: matches with the user's club (other path), penalty shootouts' call sites (logic in match_sim.h),
// the redraw rule for regulations with penalties beyond probe 36.
#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <vector>

#include "competition/league_order.h"
#include "competition/match_sim.h"
#include "team/rating.h"

namespace pes::match {

struct SimPlayer {
  std::array<int32_t, pes::team::kGetters> g{};  // Player_GetField ids 0..0x28
  int cond = 2;           // +0x147 & 7, condition level
  int stamina = 100;      // +0x146 & 0x7F
  // +0x148 byte == 0 (Lineup_PlayerAvailable). shortcut: in Master League the game also drops a player suspended (+0xF0 discipline
  // entry of the match's competition, bits 27-29) for a real match; the host has no discipline state, add it with the discipline subsystem.
  bool available = true;
  bool post_draw = true;  // +0x14A bit 0 clear: MatchSim_PostMatch draws for this player
  int captain_score = 40;  // Lineup_CaptainScore (captain_score below)
  // Lineup_LinkValue (0x14152EFE0), ML (kind 9) branch: a player of the user club's squad (UserClub_SquadHoldsPlayer, side 0) whose team
  // slot 0 is the user club is "tied" (in a national team's lineup: a user player on call-up); his F is computed (0x14152F430), not 99, and
  // is always 1: (1 + tactic sum + tactic matches) * 0.5 to 1.0, with both tactic arrays cleared by LineupContext_Construct (0x140F1AAF0) and
  // filled by no line-up caller; 5 of 5 tied players of probe 40 dump 4 under emulation. A player of the manager's national team is tied
  // as well (side 1), for his club's line-up too.
  bool user_tied = false;
  int flag(int raw_pos) const;  // playable flag for a raw position code (table 0x142978F90)
};

// Lineup_CaptainScore (0x1415099A0) of a valid record: the low byte of int(float(15 * f(0x5C) + 5 * f(0x5E) - int(float(f(0x27) + 1) *
// -0.05f) + 4 * min(f(0x30), 7)) + float(age - 25) * 1.5f) plus 30, then 40 when that byte is below 40, else at most 99. f is
// Player_GetField; age is field 0x2D. Single precision, as the game (constants 0x1425A2678 and 0x14259BDDC). Emulation oracle: equal on
// all 17,289 records of probe 64 A (private-reference/oracle/scratch/cap_score.py).
int captain_score(int age, int f27, int f30, int f5c, int f5e);

struct SimTeam {
  std::vector<SimPlayer> roster;   // team +0x14C order
  std::array<uint8_t, 11> pos{};   // formation +0x40: raw position code per slot
  std::array<uint8_t, 11> slots{}; // formation +0x220: roster index per starting slot (used when not CPU)
  bool cpu = true;                 // team +0x41D == 0xFF: lineup picked by Team_AutoSelectLineup
  size_t post_count = 0;           // team +0x424 bits 16..22 (roster count the post-match loop walks)
  bool user_match = false;         // today's user-club match (FUN_1415042F0) or the page of his game plan: Lineup_SearchVariants builds all 16 variants, the bench has rules of its own
};

// Team_AutoSelectLineup's context mode (+4): 3, the full rebuild (CPU matches, the setup's rebuilds, Team_Squad_AddPlayer); 1, the repair
// Team_Squad_RemovePlayer asks for. The mode selects the candidate score weight (0x14297E3E0), the stamina scaling (mode 3 only) and the
// variant weights and tie rule (0x14297E438, Lineup_VariantBetter).
inline constexpr int kLineupRepair = 1;
inline constexpr int kLineupByAbility = 2;
inline constexpr int kLineupRebuild = 3;  // the game plan calls it "No Preference"
inline constexpr int kLineupByForm = 4;

// Modes 2, 3 and 4 are also what the manager may set for his club ("Auto-Select Lineup" of the game plan).
// Team_AutoSelectLineup, mode 3: roster index per starting slot (-1 = empty).
std::array<int, 11> auto_lineup(const SimTeam& team, const pes::team::RatingTables& t);
// All 40 slots of a mode 3 rebuild (roster index per slot, -1 = empty): the XI, then the bench Lineup_AssignB builds (see the .cpp).
// `mode` is the context mode (+4): 3 for the rebuilds; 2 for the user club in Master League (ComAgent_ClubPlan_CollectStarters, D080).
std::array<int, 40> auto_lineup_slots(const SimTeam& team, const pes::team::RatingTables& t, int cap,  // cap: lineup context +8
                                      int mode = kLineupRebuild);
// The XI with the starters `keep` holds (roster index per slot, -1 = open) locked in their slots; only the open slots are picked.
std::array<int, 11> auto_lineup(const SimTeam& team, const pes::team::RatingTables& t, const std::array<int, 11>& keep,
                                int mode = kLineupRebuild);
// Team_AutoSelectLineup mode 1 on the current map (roster index per slot, -1 = empty), all 40 slots (read 2026-11-23, probe 63 oracle):
// an XI entry that is not an available roster player is cleared; when no slot below the roster count holds a bad entry the map is returned
// with only those XI clears. Otherwise the cleared XI slots are picked by the mode 1 search with the others locked, then Lineup_AssignB
// takes the old bench entries (slots 11-39, available unused players) in order, fills up to the roster count in its rounds, sorts only the
// entries added after the old bench (when they start below `cap`), and appends the unavailable players not placed. Team_Squad_RemovePlayer
// calls it only with more than 10 players left; cap 0x17 (Lineup_Context_Init).
std::array<int, 40> repair_lineup_slots(const SimTeam& team, const pes::team::RatingTables& t, const std::array<int, 40>& map, int cap);

// Lineup_FinaliseA (0x141500A60), the captain step every Team_AutoSelectLineup ends with (both modes, also when the repair fills nothing):
// the current captain (roster index, formation +0x251) stays when he is available and in the XI (`slots` 0-10); otherwise the available XI
// player with the highest captain_score takes it (the first maximum in slot order), and with no available XI player the first XI entry.
// Returns the roster index, or -1 when that first entry is empty.
int lineup_captain(const SimTeam& team, const std::array<int, 40>& slots, int captain);

// Lineup_FinaliseB (0x141500D30), the step after it: a set-piece taker in the XI stays, also when he is not available, but role 2 is chosen anew when it
// has the player of role 1. Otherwise the available XI player with the highest score takes the role (the first maximum; for roles 1 to 5 a goalkeeper's
// slot counts 1), and with no available one the first XI entry. Roster indices, -1 = none. `score(role, roster index)`: team::taker_score.
std::array<int, 6> lineup_takers(const SimTeam& team, const std::array<int, 40>& slots, std::array<int, 6> takers, const std::function<int(int, int)>& score);

// The two mode-dependent steps of the lineup search, for unit tests: the candidate list order of one position (Lineup_ScoreCandidates
// and its sort) and Lineup_VariantBetter (true when `b` replaces the best so far, `a`).
namespace detail {
struct VariantTotals { int S = 0, avail = 0, reg = 0, flag = 0, cond = 0, F = 0; };
bool variant_better(const VariantTotals& a, const VariantTotals& b, int mode);
std::vector<int> candidate_order(const SimTeam& team, int pos, const pes::team::RatingTables& t, int mode);
}  // namespace detail

// What the sim writes for one lineup entry of the match record (+0x24, 16 bytes each) besides the player and the 90 minutes.
struct EntryStats {
  uint8_t goals = 0, assists = 0;  // +8, +9: MatchSim_PickGoalEventPlayer
  uint8_t rating = 0;              // +0xC bits 7..13, x 10: MatchSim_SideEventsB
  uint8_t role = 0;                // +0xC bits 14..17: the registered position's group (0x141331640)
  bool operator==(const EntryStats&) const = default;
};

struct MatchGoalsOut {
  pes::competition::MatchOutcome outcome = pes::competition::kDraw;
  pes::competition::MatchGoals goals;
  std::array<int, 11> start_home{}, start_away{};  // starters per slot before substitutions (-1 = empty): for CPU
                                                   // sides the auto-lineup, which the game writes to the formation
  std::vector<int> xi_home, xi_away;  // final XI (substitutes in their slots), roster indices in slot order: the
                                      // 11 lineup entries the game writes to the match record (+0x24, 16 bytes each)
  std::vector<EntryStats> stats_home, stats_away;  // parallel to xi_home and xi_away
  std::vector<int> rolls_home, rolls_away;  // MatchSim_PostMatchDraw's Below(99) per roster player (ml::after_match_morale); -1: no roll (on loan)
};

// One CPU match. rules.first_* hold the first-leg goals when rules.leg == 1.
MatchGoalsOut sim_cpu_match(const SimTeam& home, const SimTeam& away, const pes::competition::TieRules& rules,
                            const pes::team::RatingTables& t, pes::competition::Xorshift128& rng, bool et_away_goals = false);

}  // namespace pes::match
