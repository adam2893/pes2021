// The original's long lists that only show: no row has the focus, up and down move the list by a row, left and right by a page.
// Evidence: FINDINGS 2026-12-31 (the pages of "Database"); captures of all of them.
#pragma once
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "ui/focus.h"
#include "ui/scene.h"

namespace pes::screens {

class LongList {
 public:
  bool move(ui::Step step);   // false: nothing moved
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr) const { return scene_.draw(now, report); }

 protected:
  using Fill = std::function<void(ui::Scene& scene, const std::string& choice, size_t entry)>;   // writes one entry into one place
  struct Places { size_t rows = 0, columns = 1; std::string name = "choice_"; };   // on one page, and what the layout calls them
  // `package`: the layout of the page. `total`: entries, which fill the places row by row; `first`: the row on top.
  LongList(ui::Library& lib, const std::string& package, size_t total, Places places, size_t first, Fill fill);
  ui::Scene& scene() { return scene_; }

 private:
  void show();
  size_t total_, rows_, first_;
  Places places_;
  Fill fill_;
  ui::Scene scene_;
};

// The mark of the manager's own team in a row.
void mark_own(ui::Scene& s, const std::string& part, bool own);

// "Club Ranking" and "National Team Ranking".
class TeamRankingView : public LongList {
 public:
  struct Row { std::string place; uint32_t team = 0; std::string name, group; bool own = false; };
  TeamRankingView(ui::Library& lib, std::string title, std::string column, std::vector<Row> rows, size_t first = 0);
  static size_t first_for(size_t row, size_t rows);   // the row on top when the page goes to `row`
};

// The players of a competition by goals or by assists.
// The matches of a national team to come.
class FixtureListView : public LongList {
 public:
  struct Row {
    std::string date, competition;
    uint32_t emblem = 0;            // of the competition; 0: none is shown (a friendly)
    uint32_t team = 0;
    std::string name;               // of the opponent; empty: not known yet
  };
  FixtureListView(ui::Library& lib, std::vector<Row> rows);
};

class ScorersView : public LongList {
 public:
  struct Row { std::string place; int position = 0; std::string name; uint32_t team = 0; std::string team_name, value; bool own = false; };
  ScorersView(ui::Library& lib, bool assists, std::vector<Row> rows);
};

// "Participating Players": the squad picked for a farewell match or for the match against the World Selection.
class EntryPlayersView : public LongList {
 public:
  struct Player { uint32_t id = 0; int position = 0; std::string rating, name, club; };
  EntryPlayersView(ui::Library& lib, std::string team, std::vector<Player> players);
};

// "Transfer Market News".
class TransferNewsView : public LongList {
 public:
  enum class Kind : uint8_t { transfer, loan, contract };
  struct Row {
    uint32_t country = 0;
    int position = 0;
    std::string name;
    std::optional<uint32_t> from;   // none: he had no club
    uint32_t to = 0;
    Kind kind = Kind::transfer;
    std::string rating, age, fee;
  };
  TransferNewsView(ui::Library& lib, bool by_price, std::vector<Row> rows);
};

}  // namespace pes::screens
