// The original's pages about a competition as pictures: the matches of one round with their results, and the table. Both only show; the table can
// be moved through when it is longer than the page.
// Evidence: FINDINGS 2026-12-29 (a round's results and the table).
#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "ui/focus.h"
#include "ui/scene.h"

namespace pes::screens {

// The head of such a page: the competition's emblem (its number) and a name, instead of the game's own.
ui::Scene competition_header(ui::Library& lib, uint32_t competition, std::string name);
ui::Scene team_header(ui::Library& lib, uint32_t team, std::string name);

class ResultsView {
 public:
  struct Match {
    uint32_t home = 0, away = 0;                  // teams by their emblems' numbers
    std::string home_name, away_name;
    using Pair = std::array<std::string, 2>;
    std::optional<Pair> goals;                    // of a match that is over, extra time included
    bool extra_time = false;
    std::optional<Pair> penalties;
    std::array<bool, 2> own{};                    // a team of the manager
  };
  static constexpr size_t kMost = 8;              // matches on one page
  static constexpr size_t kMostTurned = 4;        // and on one of several that are turned
  struct Turned { size_t page = 1, pages = 1; };
  ResultsView(ui::Library& lib, std::string title, const std::vector<Match>& matches, std::optional<Turned> turned = {});   // at most kMost
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr) const { return scene_.draw(now, report); }

 private:
  ui::Scene scene_;
};

class RankingView {
 public:
  struct Row {
    std::string place;
    uint32_t team = 0;
    std::string name;
    std::array<std::string, 7> numbers;           // points, won, drawn, lost, goals for, goals against, difference
    bool own = false;
  };
  RankingView(ui::Library& lib, std::vector<Row> rows, size_t first = 0);
  bool move(ui::Step step);                       // up and down through a long table; false: nothing moved
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr) const { return scene_.draw(now, report); }

 private:
  void show();
  ui::Library& lib_;
  std::vector<Row> rows_;
  size_t first_;
  ui::Scene scene_;
};

}  // namespace pes::screens
