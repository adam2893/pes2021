// What the pages of "Management Career" show of the manager's record (ml/manager_history.h): titles by competition, a season with its competitions and
// players, the diary of a favourite player, and the offers of a post (ml/manager_offers.h). Read only.
// Evidence: FINDINGS 2026-12-31 (Management Career; Manager Offers).
#pragma once
#include <cstdint>
#include <optional>
#include <vector>

#include "ml/manager_history.h"
#include "ml/ml_day.h"
#include "ml/ml_tables.h"

namespace pes::ml::view {

// The season a day of a club belongs to: two calendar years from July on, or one, as its country plays.
struct SeasonYears { int first = 0; bool two = false; };
SeasonYears season_years(const World& w, const CompetitionTables& t, uint32_t club, uint32_t date);

// "Past Glories": the titles of one competition, in the order the page lists the competitions.
struct Glory {
  int competition = -1;
  int named_after = -1;                 // the play-off of a split season stands under the name of its first or second phase
  std::vector<SeasonYears> seasons;     // the oldest first
  bool fresh = false;                   // one of them he has not seen here
};
std::vector<Glory> past_glories(const World& w, const CompetitionTables& t);

// "Results and Squad List": one season.
struct SeasonResult {
  int competition = -1;
  int named_after = -1;
  int wins = 0;              // more than one: how often running he has won it, shown instead of the place
  uint32_t place = 0;        // text of the game; 0: not known, a dash
};
struct SeasonPlayer {
  uint32_t player = 0;
  uint32_t text = 0;         // what the season was for him, a text of the game; 0: nothing
  bool of_league = false;    // the text names the club's league
};
struct SeasonRecord {
  SeasonYears years;
  uint32_t club = 0;
  int in_a_row = 0;
  int league = -1;           // the club's
  std::vector<SeasonResult> results;    // league, cup, super cup, promotion play-off; the page has room for three
  std::vector<SeasonPlayer> squad;
};
SeasonRecord season_record(const World& w, const MlTables& t, size_t season);   // an index of ManagerHistory::seasons

// A favourite player's page: his diary.
struct DiaryLine {
  uint32_t text = 0;                    // of the game
  uint32_t date = 0;
  std::optional<SeasonYears> season;    // shown instead of the day
  enum class Names : uint8_t { nothing, club, competition, role } names = Names::nothing;   // what the text names first
  uint32_t club = 0;
  int competition = -1;
  int number = 0, rank = 0;             // the role; goals or assists and the rank among a league's
};
std::vector<DiaryLine> diary_lines(const World& w, const MlTables& t, uint32_t player);
// "Manager Offers": who wants the manager, clubs or nations. The club he has asked himself stands first; then the offers in the order they came.
enum class Outlook : uint8_t { none, promoted, relegated };   // what its finished league means for a club
Outlook league_outlook(const World& w, const CompetitionTables& t, int league, uint32_t club);
struct OfferLine {
  uint32_t team = 0;
  uint32_t status = 0;                  // a text of the game
  bool asked = false;                   // no offer yet: he can neither accept nor decline
  bool chosen = false;
  bool own = false;                     // his present team
  uint32_t until = 0;                   // the last day of the choice; 0 with `asked`
  int league = -1;                      // of a club
  Outlook outlook = Outlook::none;
  uint32_t area = 0;                    // of a nation: its part of the world, a text of the game
};
std::vector<OfferLine> offer_lines(const World& w, const CompetitionTables& t, bool national);

std::vector<uint32_t> favourite_players(const World& w);   // the registered ones, in the order of the page

}  // namespace pes::ml::view
