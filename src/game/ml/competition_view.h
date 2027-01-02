// The competitions of a career as the original's pages list them: by category, in the original's order, each with its teams and with what can be
// looked at. Read only, like ml/career_view.h.
// Evidence: FINDINGS 2026-12-29 (the competitions). Not there: the category of national friendlies (the original takes it from the calendar), and
// what the pages for a year with an international cup leave out.
#pragma once
#include <cstdint>
#include <vector>

#include "ml/ml_day.h"
#include "ml/ml_tables.h"

namespace pes::ml::view {

// The categories that have a competition: 1 the clubs' international ones, else the number of a country (RegWords::area).
std::vector<int> competition_categories(const World& w);
// What a category is called: a text of the game, or the name of a country (its number in the game's files). Both 0: neither.
struct CategoryName { uint32_t text = 0; int country = 0; };
CategoryName category_name(int category);

struct ListedCompetition {
  int competition = 0;   // the regulation that stands for it
  bool whole = false;    // the competition with all its parts, under its own name; else this one part
  bool operator==(const ListedCompetition&) const = default;
};
std::vector<ListedCompetition> competitions_of(const World& w, int category);
std::vector<ListedCompetition> category_preview(const World& w, int category);   // the same in the order the page of categories shows: that of the game's table
std::vector<ListedCompetition> own_competitions(const World& w);   // of the manager's club; empty without one
// The competition a game of the modes League and Cup bears in its menu and its save: the cup, the KONAMI League, or the league of the manager's club
// (which also plays in cups, and may have gone up or down).
int game_competition(const World& w);
// Where the figures of a match are counted (0x140B0BE00): with its league, and the league that a split round belongs to; those of a cup with the whole competition.
std::vector<ListedCompetition> counted_in(const World& w, int regulation);
void sort_competitions(const World& w, std::vector<ListedCompetition>& list);   // as the pages list them (0x140EAE260)
std::vector<uint32_t> competition_teams(const World& w, const ListedCompetition& c);

enum class CompetitionPage : uint8_t { win_loss = 0, rankings = 1, group_stage = 2, fixtures = 6, goals = 7, assists = 8, regulations = 9, titles = 10, team = 11, players = 12 };
struct CompetitionEntry {
  CompetitionPage page;
  uint32_t text = 0;       // of the game
  bool available = false;  // the original shows it grey otherwise
};
std::vector<CompetitionEntry> competition_entries(const World& w, const MlTables& t, const ListedCompetition& c);
// What the page a league is chosen on tells about it (0x140C6CCB0): the cups its clubs can play in, by one of their regulations, in the order of the table, and
// the two divisions it is one of (-1, -1: there is only one).
struct LeagueInfo {
  std::vector<int> cups;
  int upper = -1, lower = -1;
  bool operator==(const LeagueInfo&) const = default;
};
inline constexpr size_t kLeagueCups = 6;   // more are not told
LeagueInfo league_info(const World& w, int league);
// The leagues a new manager may take a club to that plays in none (0x140C6A540 before a career): of each country of its part of the world the league of the
// clubs' first division. Empty for a club that has a league.
std::vector<int> leagues_to_join(const World& w, uint32_t club);
int scored_in(const World& w, const ListedCompetition& c);    // the regulation whose scorers "Goal Ranking" shows
int awarded_in(const World& w, const MlTables& t, const ListedCompetition& c);   // the one that holds the season's awards; -1: none has them
int ranking_of(const World& w, const ListedCompetition& c);   // the regulation whose table "Rankings" shows; -1: none

}  // namespace pes::ml::view
