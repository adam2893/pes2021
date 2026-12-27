// CPU clubs' contract renewals on the Master League season steps: ComAgent_RenewContracts (0x140F283B0, from
// ComAgent_DailyWork 0x140F2E190 on the days that hold calendar event 3 (1 July) or 6 (1 January)).
// fidelity: exact for the rule, the visiting order, the draws and the contract years given the club tier of each player. The tier comes from the
// plan the club's agent keeps between squad changes. With the agents' search on it is that plan (scout/club_plan.h agent_club_plan): built from a
// captured squad, 5,029 of 5,153, 3,062 of 3,176, 5,013 of 5,161 and 4,061 of 4,229 outcomes equal the game's (tests/game/renewal_test.cpp); the rest are
// plans older than the capture. With the search off it is club_plan_tiers.
// Needs TransferTables::renew and DevelopmentTables::rating; without them the callers keep their fitted model.
#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <vector>

#include "competition/league_order.h"
#include "ml/ml_day.h"

namespace pes::ml {

// The runtime threshold table at 0x1436FCCE0 (filled once, from the calendar events 3, 5 and 6): the most days between
// today and a contract's end for which a club renews, by club tier * 3 + age class. Entries the game never writes are 0.
std::array<int32_t, 24> renew_thresholds(uint32_t event3, uint32_t event5, uint32_t event6);

// The search-off model's tier of each squad slot, kept as it was for its references. It is not the game's rule: it compares a reserve with the
// squad's average where the plan compares him with the weakest starter he could replace, and renews 3 to 9 % too many (same captures: 4,517, 2,590,
// 4,528 and 3,484 equal). 1 = starts and is 5 or more above the squad's average, 2 = starts, 3 = bench within 5 of the average, 4 = within 10,
// 5/6 = under 20 and weaker than that (6 up to a rating of 64), 7 = the rest; 0 for an empty slot.
std::vector<uint8_t> club_plan_tiers(const World& w, const MlTables& t, size_t team, int* squad_average = nullptr, int age_step = 0);

struct RenewReport {
  size_t renewed = 0;       // contracts set from the table
  size_t loan_bumped = 0;   // loaned players whose contract was lengthened by a year (loan runs past it)
  size_t draws = 0;         // Below(3) draws taken (renewals whose table value is 6)
  size_t free_signed = 0;   // state-1 free players given a contract (event 3 only)
  std::vector<uint32_t> order;  // renewed players in the order the game visits them
};

// `today` is the date the step runs on (1 July, or 1 January); `summer` runs the free-player block (event 3).
// `wage_rating[i]` is the rating the wage rule reads for record i (the abilities before the season's development; 0 = current).
// Draws: one Below(3) per renewal whose table value is 6.
// `age_step` is added to every age (the 1 January step ages the players before the agents run: the world still holds the old ages).
// `tier_of`, when set, replaces the plan's tier of the squad slot (team index, slot): the tier is the one part of the rule that depends
// on the club plan the game caches between squad changes (see club_plan_tiers), which a captured world cannot reproduce.
using RenewTierFn = std::function<int(size_t team, size_t slot, uint32_t player)>;
RenewReport renew_contracts(World& w, const MlTables& t, uint32_t today, bool summer, const std::vector<uint8_t>& wage_rating,
                            pes::competition::Xorshift128& rng, const RenewTierFn& tier_of = nullptr, int age_step = 0);

}  // namespace pes::ml
