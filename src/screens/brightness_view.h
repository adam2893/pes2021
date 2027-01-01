// "Brightness Settings": two bars, a scale of greys and a picture to judge them by. Evidence: FINDINGS 2027-01-01 (system settings).
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>

#include "ui/focus.h"
#include "ui/library.h"
#include "ui/scene.h"
#include "ui/shared_parts.h"

namespace pes::screens {

class BrightnessView {
 public:
  static constexpr int kMost = 100;
  BrightnessView(ui::Library& lib, bool with_ok, std::array<int, 2> values, uint32_t now);   // contrast, brightness; with_ok: the focus begins there

  void values(std::array<int, 2> values, uint32_t now);
  bool move(ui::Step step, uint32_t now);
  size_t focus() const { return focus_; }   // 2: the button
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr, bool covered = false) const { return covered ? ui::draw_covered(scene_, now, report) : scene_.draw(now, report); }

 private:
  void show(uint32_t now);

  bool with_ok_;
  std::array<int, 2> values_;
  size_t focus_;
  ui::Scene scene_;
};

}  // namespace pes::screens
