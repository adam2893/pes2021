// The page on which the controllers choose their side (layout sideSelect). Evidence: FINDINGS 2027-01-02 (matches outside the career).
#pragma once
#include <array>
#include <string>

#include "menu/side_choice.h"
#include "ui/scene.h"

namespace pes::screens {

class SideChoiceView {
 public:
  using Names = std::array<std::string, menu::SideChoice::kPads>;   // of the chosen personal presets
  SideChoiceView(ui::Library& lib, const menu::SideChoice& sides, const Names& names, uint32_t now);
  void show(const menu::SideChoice& sides, const Names& names, uint32_t now);
  ui::DrawList draw(uint32_t now, ui::SceneReport* report, bool covered) const;

 private:
  ui::Scene scene_;
};

}  // namespace pes::screens
