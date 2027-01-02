// The original's tree of a cup: its clubs on both sides (up to eight on one), the lines and results between them, and the final on a card.
// Evidence: FINDINGS 2026-12-31 (the pages of the knockout rounds).
#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "ui/scene.h"

namespace pes::screens {

class TournamentView {
 public:
  using Pair = std::array<std::string, 2>;
  struct Team { uint32_t emblem = 0; std::string name; bool own = false, known = true; };
  struct Tie {
    int column = 0;                       // 0 the outermost
    size_t team = 0;                      // one of its two teams, by its place in the list
    std::array<bool, 2> known{};          // the upper and the lower side
    int winner = -1;                      // -1: open
    bool winner_out = false;              // beaten later
    Pair goals;                           // once it is decided
  };
  struct Card { std::array<uint32_t, 2> emblems{}; std::optional<Pair> goals; int winner = -1; };
  struct Contents {
    std::string title;                    // empty: the layout's own
    std::vector<Team> teams;              // from the top of the left side to the bottom of the right one
    std::vector<Tie> ties;
    std::optional<Card> final, third;     // once their teams are known
    bool third_place_match = false;
    size_t page = 1, pages = 1;
  };
  static std::vector<int> places(size_t teams);   // of the 32 of the layout, where so many teams stand; empty: it has none for them
  TournamentView(ui::Library& lib, const Contents& c);   // throws std::invalid_argument if it does not fit
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr) const { return scene_.draw(now, report); }
  ui::Scene take() && { return std::move(scene_); }   // for a page that lets its teams be chosen (screens/draw_view.h)

 private:
  ui::Scene scene_;
};

}  // namespace pes::screens
