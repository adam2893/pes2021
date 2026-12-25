// The user's youth list at the season switch: which of its players stay, which are released, and which retirees are signed
// into it (game: YouthManager_PostPlayerLeaves 0x140FABF10, called from Retirement_YouthPath 0x140FD1A30 before the retirees are
// placed; read 2026-11-15, not relocated code). fidelity: exact on probe 48 for the 20 picks, their order and the release
// of 11 (tests/game/regen_test.cpp); the star pick was read 2026-12-26 (S1e package G).
#pragma once
#include <cstdint>
#include <functional>
#include <utility>
#include <vector>
#include "competition/league_order.h"
#include "team/development.h"

namespace pes::team {

// One player as the intake sees him: rating = position rating at the registered position, condition level 2
// (Player_GetPositionRating raw 0xD, level 2) of his abilities at that moment (after the season development).
struct IntakePlayer {
  uint32_t id = 0;
  int rating = 0;
  int cls = 0;               // player class field (Player_GetField 0x30), at most 7
  bool user_loan = false;    // +0x160 is the user club's handle (a retiree on loan from, or last at, the user club)
  bool same_region = false;  // +0x144 equals the user club's +0x418
  bool flag19 = false;       // +0x148 bit 19
};

struct YouthIntake {
  std::vector<uint32_t> keep;     // youth players that stay, best rating first
  std::vector<uint32_t> release;  // youth players that leave (the game then replaces them like any retiree)
  std::vector<uint32_t> pick;     // retirees signed into the youth list after the star, in the order the game resets them
};

// youth: players in state 3 (the youth list) that do not retire (age under 20); retired: players in state 4 at that moment (the
// flagged retirees, and state-3 players of age 20 or more), in record order; user_rating: Team_GetRatingValue type 6 of the user club
// (top 11 average); rank_byte: the club's byte in the club ranking. The list holds at most 40: it keeps the best max(20, 40 - |D|) youth
// players (D = retirees on loan from the user club, or class under 6, bit 19 clear and the user's region or a rating within
// user_rating - 5 .. + 1), then takes every (|D| / free)-th retiree of D (best rating first) for the free slots, then the worst-rated of
// the rest. The star pick comes before all of it: when a class 6 or 7 retiree outside D exists and Below(100) <= 2 * rank_byte + 2, those
// are shuffled and the first one is signed at once: sign_star(id) signs him and returns the rating of the new player, with which he stays
// in the sort of the rest (where he takes a place a second time, as in the original).
YouthIntake youth_intake(std::vector<IntakePlayer> youth, std::vector<IntakePlayer> retired, int user_rating,
                         int rank_byte, competition::Xorshift128& rng, const std::function<int(uint32_t id)>& sign_star);

// The Player_GetField ids of the potential table a new youth-list entry draws (one Below(10000) each, in this order): the 25 of
// the season development (the goalkeeper ones only when gk_skills, i.e. field 0xD is not 0), then fields 0x20, 0x28 and 0x29.
// The entry stores each draw at its id (probe 48: 20 of 20 entries equal the logged draws).
std::vector<int> youth_potential_ids(const SeasonDevTables& t, bool gk_skills);

}  // namespace pes::team
