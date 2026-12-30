// What the original's page of negotiations shows of a player beside the talks themselves (career_view.h TalkView) and his card (player_card.h).
// Read from the Windows binary (FINDINGS 2026-12-30, the list of negotiations).
#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <vector>

#include "ml/career_view.h"
#include "ml/ml_tables.h"

namespace pes::ml::view {

// The contract a player of the manager's club is under, as far as the career keeps it; nothing: it began before the career or he is not his.
struct HeldTerms {
  Day until;
  int64_t release_fee = 0;
  std::array<int64_t, 4> bonuses{};             // appearance, win, goal, clean sheet
};
std::optional<HeldTerms> held_terms(const World& w, uint32_t player);

// What the manager decided about offers for a player, or the player's club.
struct TransferPolicy { bool on_transfer_list = false, on_loan_list = false, open_to_high_offers = false, all_refused = false; };
TransferPolicy transfer_policy(const World& w, uint32_t player);

// Whether nobody talks yet about a renewal because it was put off or ruled out (0x140B505A0).
enum class RenewalPlan : uint8_t { open, on_hold, none };
RenewalPlan renewal_plan(const World& w, uint32_t player);

// A player of the manager's club in this season, without the matches of regulations 58 and 103.
struct SeasonFigures { int matches = 0, goals = 0, assists = 0; double grade = 0; };   // grade: the average, 0 without a graded match
SeasonFigures season_figures(const World& w, const MlTables& t, uint32_t player);

// Clubs that turned to the player lately (0x140F2B8F0): the first of an event's five leaves when the event's days are over.
std::vector<uint32_t> clubs_in_contact(const World& w, uint32_t player);

std::vector<uint32_t> youth_players(const World& w);                      // of the manager's club, by their numbers
std::vector<uint32_t> players_in_talks(const World& w, TalkKind kind);   // each once, in the order of the talks

}  // namespace pes::ml::view
