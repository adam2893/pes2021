// "Choose Lineup Type", the first page of a new career (layout modeStartType): with the players of the clubs, or with the original eleven of Master League.
// Evidence: FINDINGS 2026-12-28 (the first screens) and 2026-12-31 (the start of a career).
#pragma once
#include <cstddef>
#include <cstdint>

#include "ui/focus.h"
#include "ui/scene.h"
#include "ui/shared_parts.h"

namespace pes::screens {

class LineupTypeView {
 public:
  enum Choice : size_t { clubs, original, choices };
  LineupTypeView(ui::Library& lib, uint32_t now);

  bool move(ui::Step step, uint32_t now);
  Choice focus() const { return focus_; }
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr, bool covered = false) const { return covered ? ui::draw_covered(scene_, now, report) : scene_.draw(now, report); }

 private:
  void show(uint32_t now);

  Choice focus_ = clubs;
  ui::Scene scene_;
};

}  // namespace pes::screens
