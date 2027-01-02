// The menu before a match: both teams with their elevens, and a row of buttons (layout matchMenu). The players in 3D at its sides are missing
// (placeholder PH-G1 of the graphics, docs/s1b-obligations.md section 10). Evidence: FINDINGS 2027-01-02 (matches outside the career).
#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "ui/focus.h"
#include "ui/scene.h"

namespace pes::screens {

class MatchMenuView {
 public:
  struct Side { uint32_t team = 0; std::string name; std::array<std::string, 11> players; bool coach = false; };
  struct Content { std::array<Side, 2> sides; std::optional<uint32_t> competition; };   // its picture stands between the teams

  // `closed`: a button that cannot be taken; it is dimmed. The focus stands on it all the same, as seen in the original.
  MatchMenuView(ui::Library& lib, std::vector<std::string> buttons, size_t focus, uint32_t now, std::optional<size_t> closed = std::nullopt);
  void content(const Content& c);
  bool move(ui::Step step, uint32_t now);   // left and right; the row has two ends
  size_t focus() const { return focus_; }
  ui::DrawList draw(uint32_t now, ui::SceneReport* report, bool covered) const;

 private:
  void show(uint32_t now);

  ui::Scene scene_;
  size_t buttons_, focus_, first_ = 0;      // first_: of the five that are seen whole
};

}  // namespace pes::screens
