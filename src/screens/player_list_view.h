// The original's list of players with one value each: several lists of values that the triggers turn through, and below them the player the others are
// compared with (layout playerListBaseCompare), only more rows (playerListBase), or more rows whose value opens something (playerListBaseTraining). What stands beside it about one player is player_panel_view.h.
// Evidence: FINDINGS 2026-12-29 (the squad list).
#pragma once
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "ui/focus.h"
#include "ui/scene.h"
#include "ui/shared_parts.h"

namespace pes::screens {

class PlayerListView {
 public:
  struct Value {
    enum class Kind : uint8_t { rating, middle, right, blocks, absent };
    Kind kind = Kind::middle;
    std::string text;                                    // absent: how long; "" = he is there
    std::optional<int> lit;                              // blocks: how many of the ten; none: not known, nothing is drawn
  };
  struct Row {
    std::string name;
    int position = 0;
    std::vector<Value> values;                           // one for each list
    std::optional<bool> ticked;                          // with a box for a tick
    bool unavailable = false;                            // cannot be ticked now
    bool nobody = false;                                 // the choice of no player: only the layout's own words
  };
  // Times are pictures at 60 a second. Opens the page's package; the shared ones (cmn...) must be open.
  enum class Layout : uint8_t { plain, comparing, training };   // comparing: with the row of the compared player and the count; the rows of a page go with it
  PlayerListView(ui::Library& lib, std::vector<std::string> titles, Layout layout, uint32_t now);

  void rows(std::vector<Row> rows, uint32_t now, size_t focus = 0);
  void compare(std::optional<Row> row);
  bool move(ui::Step step, uint32_t now);                // whether another row has the focus
  void turn(int by);                                     // to another list; from the last to the first
  size_t focus() const { return at_.focus; }
  ui::Box panel() const;                                 // where the page beside it begins
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr, bool covered = false) const { return covered ? ui::draw_covered(scene_, now, report) : scene_.draw(now, report); }

 private:
  void show(uint32_t now);
  void show_row(const std::string& part, const Row* row, bool here, uint32_t now);
  bool comparing() const { return layout_ == Layout::comparing; }
  Layout layout_;
  size_t page_rows_;
  std::vector<std::string> titles_;
  std::vector<Row> rows_;
  std::optional<Row> other_;
  size_t page_ = 0;
  ui::ListFocus at_;
  ui::Scene scene_;
};

}  // namespace pes::screens
