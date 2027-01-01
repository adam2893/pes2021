// The knockout rounds of a competition as the original's pages show them: a tree of all its clubs, or a page for each round; and the qualifying ties before a
// group stage. Read only, like ml/career_view.h.
// Evidence: FINDINGS 2026-12-31 (the pages of the knockout rounds).
#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <vector>

#include "ml/career_view.h"
#include "ml/competition_view.h"
#include "ml/ml_day.h"

namespace pes::ml::view {

// Pages of up to eight ties.
struct RoundsView {
  struct Page { TextLine title; std::vector<TieView> ties; };
  std::vector<Page> pages;                                  // empty: none
  size_t opens = 0;                                         // the page that is shown first
};
RoundsView playoff_rounds(const World& w, const ListedCompetition& c);    // the qualifying ties (0x140AF89D0)
RoundsView knockout_rounds(const World& w, const ListedCompetition& c);   // a page or more for each round (0x140CAAD90)

// Whether the original draws the knockout rounds as a tree (0x140AF9810); else knockout_rounds is what it shows.
bool shown_as_tree(const World& w, const ListedCompetition& c);
struct TreeView {
  static constexpr size_t kPlaces = 32;
  struct Tie {
    int column = 0;                                         // of the tree, 0 the outermost; the final of a tree for more than eight clubs is in 4
    size_t team = 0;                                        // one of its clubs, by its place in `teams`: the winner once it is decided
    TieView tie;
    bool winner_out = false;                                // it has lost a later one
  };
  int competition = -1;
  std::vector<uint32_t> teams;                              // from the top of the left side to the bottom of the right one; kNoTeam: not known yet
  std::vector<Tie> ties;
  std::optional<TieView> final, third;                      // once their teams are known
  bool third_place_match = false;
  // With more clubs than places in the tree it begins with the second round, and the first one stands on pages before it.
  std::vector<std::vector<TieView>> first_round;
  size_t opens = 0;                                         // the page that is shown first; first_round.size(): the tree
};
TreeView tree_view(const World& w, const ListedCompetition& c);

}  // namespace pes::ml::view
