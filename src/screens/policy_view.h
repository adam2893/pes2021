// The original's window "Transfer Policy" over a screen (layout playerDialog): whether clubs may make offers for a player at all, and three boxes that
// count only while they may. The veil over the screen below is part of it. Not there yet: how it comes in and goes out.
// Evidence: FINDINGS 2026-12-30 (the player's menu, second part).
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "ui/focus.h"
#include "ui/scene.h"
#include "ui/shared_parts.h"

namespace pes::screens {

class PolicyView {
 public:
  struct Content {
    bool refuse = false;
    std::array<bool, 3> boxes{};               // as the original has them from above: transfer list, only good offers, loan list
  };
  // Times are pictures at 60 a second. Opens the window's package; the shared ones (cmn...) must be open.
  PolicyView(ui::Library& lib, Content content, uint32_t now);

  const Content& content() const { return c_; }
  void move(ui::Step step, uint32_t now);      // up and down to another row, left and right change the first one
  void take(uint32_t now);                     // ticks the box in focus, or not any more
  std::vector<ui::ButtonHint> hints() const;   // confirm only on a box
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr) const;

 private:
  void show(uint32_t now);

  ui::Library& lib_;
  Content c_;
  size_t focus_ = 0;
  ui::Scene scene_;
};

}  // namespace pes::screens
