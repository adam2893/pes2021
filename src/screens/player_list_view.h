// The original's list of players with one value each (layout playerListBaseCompare): several lists of values that the triggers turn through, and below them
// the player the others are compared with. What stands beside it about one player is player_panel_view.h.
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

// The word in the coloured box, by its position from the goal to the front: GK, CB, LB, RB, DMF, CMF, LMF, RMF, AMF, LWF, RWF, SS, CF. None: "---".
void position_icon(ui::Scene& s, const std::string& part, std::optional<int> position);

class PlayerListView {
 public:
  static constexpr size_t kRows = 14;                    // on a page
  struct Value {
    enum class Kind : uint8_t { rating, middle, right, blocks, absent };
    Kind kind = Kind::middle;
    std::string text;                                    // absent: how long; "" = he is there
    std::optional<int> lit;                              // blocks: how many of the ten; none: not known, nothing is drawn
  };
  struct Row { std::string name; int position = 0; std::vector<Value> values; };   // a value for each list
  // Times are pictures at 60 a second. Opens the page's package; the shared ones (cmn...) must be open.
  PlayerListView(ui::Library& lib, std::vector<std::string> titles, uint32_t now);

  void rows(std::vector<Row> rows, uint32_t now);        // the focus goes to the first
  void compare(std::optional<Row> row);
  bool move(ui::Step step, uint32_t now);                // whether another row has the focus
  void turn(int by);                                     // to another list; from the last to the first
  size_t focus() const { return at_.focus; }
  ui::Box panel() const;                                 // where the page beside it begins
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr, bool covered = false) const { return covered ? ui::draw_covered(scene_, now, report) : scene_.draw(now, report); }

 private:
  void show(uint32_t now);
  void show_row(const std::string& part, const Row* row, bool here);
  std::vector<std::string> titles_;
  std::vector<Row> rows_;
  std::optional<Row> other_;
  size_t page_ = 0;
  ui::ListFocus at_;
  ui::Scene scene_;
};

}  // namespace pes::screens
