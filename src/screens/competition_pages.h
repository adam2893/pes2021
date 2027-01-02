// The original's pages about a competition as pictures: the matches of one round with their results, and the table. Both only show; the table can
// be moved through when it is longer than the page.
// Evidence: FINDINGS 2026-12-29 (a round's results and the table).
#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "screens/long_lists.h"
#include "ui/scene.h"
#include "ui/shared_parts.h"

namespace pes::screens {

// The head of such a page: the competition's emblem (its number) and a name, instead of the game's own.
ui::PageHead competition_head(ui::Library& lib, uint32_t competition, std::string name);   // with the background of some competitions
ui::Scene team_header(ui::Library& lib, uint32_t team, std::string name);

class ResultsView {
 public:
  struct Match {
    uint32_t home = 0, away = 0;                  // teams by their emblems' numbers
    std::string home_name, away_name;
    using Pair = std::array<std::string, 2>;
    std::optional<Pair> goals;                    // of a match that is over, extra time included; of two legs together
    bool extra_time = false;
    std::optional<Pair> penalties;
    std::array<bool, 2> own{};                    // a team of the manager
    bool two_legs = false;
    std::vector<Pair> legs;                       // of two legs those that are over
    int ahead = -1;                               // the team that goes on by away goals or penalties after two legs
  };
  static constexpr size_t kMost = 8;              // matches on one page
  static constexpr size_t kMostTurned = 4;        // and on one of several that are turned
  struct Turned { size_t page = 1, pages = 1; };
  // At most kMost matches. asian: the page in the look of the AFC Champions League, which marks no team of the manager.
  ResultsView(ui::Library& lib, std::string title, const std::vector<Match>& matches, std::optional<Turned> turned = {}, bool asian = false);
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr) const { return scene_.draw(now, report); }

 private:
  ui::Scene scene_;
};

class RankingView : public LongList {
 public:
  struct Row {
    std::string place;
    uint32_t team = 0;
    std::string name;
    std::array<std::string, 7> numbers;           // points, won, drawn, lost, goals for, goals against, difference
    bool own = false;
  };
  RankingView(ui::Library& lib, std::vector<Row> rows, size_t first = 0);
};

// The small table of a group: of two to ten teams.
class GroupView {
 public:
  static constexpr size_t kLeast = 2, kMost = 10;
  // The Asian champions' cup has a layout of its own for its groups, of four teams and without the page's usual head.
  static bool asian(uint32_t competition, size_t teams);
  static GroupView asian(ui::Library& lib, std::string title, const std::vector<RankingView::Row>& rows, size_t page, size_t pages);
  GroupView(ui::Library& lib, std::string title, const std::vector<RankingView::Row>& rows, size_t page = 1, size_t pages = 1);
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr) const { return scene_.draw(now, report); }

 private:
  explicit GroupView(ui::Scene scene) : scene_(std::move(scene)) {}
  ui::Scene scene_;
};

}  // namespace pes::screens
