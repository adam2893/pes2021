// What the pages about the manager's club show of its players: who is called up, absent, comes or goes ("Player Status"), and what each has done ("Player
// Results"). Read from the Windows binary (FINDINGS
// 2026-12-31, the club's pages); nothing here changes the career. All lists are empty while the manager has no club.
#pragma once
#include <cstdint>
#include <optional>
#include <vector>

#include "ml/competition_view.h"
#include "ml/ml_tables.h"

namespace pes::ml::view {

struct CalledUp { uint32_t player, nation; };
std::vector<CalledUp> called_up(const World& w);        // the squad's players who are in a national team (0x141521970)

// The injured of the squad (0x1415209B0). The original adds who is banned from the next match; the career has no cards, hence no bans.
std::vector<uint32_t> absent_players(const World& w);

struct Movement {
  enum class Kind : uint8_t { none, released, retires, borrowed, joined, lent };   // none: listed, but without words
  uint32_t player;
  Kind kind;
  uint32_t team = 0xFFFFFFFFu;                          // borrowed: from; lent: to
};
// Who has come this season since the manager took over, who goes, and who is agreed (0x140B36B90, 0x140B37680). A player can stand in it twice, as in the original.
std::vector<Movement> movements(const World& w, const MlTables& t);

// "Player Results": what each of the squad has done this season, in all and by competition (0x140B0BE00).
struct PlayerResults {
  struct Row {
    uint32_t player;
    int matches = 0, goals = 0, assists = 0, rated = 0, ratings = 0;   // ratings: the sum of the rated matches, each times 10
    int yellow = 0, red = 0;                                          // always 0: the career's matches have no cards
  };
  std::optional<ListedCompetition> competition;                       // nothing: all together
  std::vector<Row> rows;                                              // in the order of the line-up, forty at most
};
// First all together, unless there is one competition only. A competition whose matches are still to come has its place, with zeros.
std::vector<PlayerResults> player_results(const World& w, const MlTables& t);

}  // namespace pes::ml::view
