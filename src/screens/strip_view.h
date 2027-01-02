// The page "Strip" of a match's menu (layout matchMenuUniform): for each side which of its strips it wears. The original shows a footballer in each of them;
// the place is empty here until there are figures. Evidence: FINDINGS 2027-01-02 (matches outside the career).
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

#include "menu/strips.h"
#include "ui/focus.h"
#include "ui/scene.h"

namespace pes::screens {

class StripView {
 public:
  struct Side { menu::Strip::Rgb colour{}; size_t number = 1, of = 1; };
  using Sides = std::array<Side, 2>;               // home, away
  StripView(ui::Library& lib, const std::string& title, const std::array<std::string, 2>& names, const Sides& sides, uint32_t now);

  void sides(const Sides& sides, uint32_t now);
  bool move(ui::Step step, uint32_t now);          // up and down
  size_t focus() const { return focus_; }
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr) const { return scene_.draw(now, report); }

 private:
  ui::Scene scene_;
  Sides sides_;
  size_t focus_ = 0;
};

}  // namespace pes::screens
