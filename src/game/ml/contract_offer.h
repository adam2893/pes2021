// The end date of a CPU club's contract offer: ComAgent_ContractLength (0x140F2BB30), called by the offer builder FUN_140F2A020 when the
// offer has no end yet (Date_Invalid). One implementation for every CPU offer: the creation club pass (scout/club_pass.cpp) and the switch
// regens kept at their club (FUN_140F302D0, called from Retirement_YouthPath 0x140FD1A30). Read 2026-11-28 (K9) and 2026-11-30 (D6).
#pragma once
#include <array>
#include <cstdint>
#include <optional>

#include "ml/ml_day.h"

namespace pes::ml {

constexpr std::array<std::array<uint8_t, 2>, 3> kContractYears = {{{1, 3}, {3, 5}, {1, 2}}};  // DAT_1427ED580: [min, max] years by age class

// Event 5 (the summer window's end) when Competition_Team_IccEligible gives the same answer for the buyer as for the manager's club
// (EditData_FindTeamByKind kind 3: World::manager_club), else event 8 (the winter window's end); its month and day (Date_FromMonthDay) in
// the year of the ML season holding `today` (Calendar_SeasonStartOf: World::season_month), a year on when that date is before `today`.
// Then min + Below(max - min + 1) years by the player's age class (23 or under, 24 to 29, 30 or over). nullopt, with no draw, when the
// event date or the season month is not held by the World.
std::optional<uint32_t> contract_offer_end(const World& w, const CompetitionTables& t, uint32_t player, uint32_t buyer, uint32_t today,
                                           pes::competition::Xorshift128& rng);

// The calendar event's month and day placed in the ML season holding `today` (Calendar_SeasonStartOf's year: World::season_month), the
// season-start year as contract_offer_end uses it; nullopt when the event or the season month is not held by the World. Shared by the
// CPU offers' end date (contract_offer_end) and the user renewal's (user_renewal.h).
std::optional<uint32_t> season_event_date(const World& w, int event, uint32_t today);

// MLSetup_PlayerWage (0x1415683B0, Finance_Player_WageValue) for `player` at club `buyer` (a handle; invalid = no club term).
int32_t setup_player_wage(const World& w, const DevelopmentTables& t, uint32_t player, uint32_t buyer);

}  // namespace pes::ml
