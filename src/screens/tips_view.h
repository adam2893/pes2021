// What stands on the screen while the original loads a match: a tip (layout loadingBg) and a turning ring. Evidence: FINDINGS 2027-01-02 (matches outside the career).
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "ui/scene.h"

namespace pes::screens {

class TipsView {
 public:
  TipsView(ui::Library& lib, const std::string& title, const std::string& text, uint32_t now);
  ui::DrawList draw(uint32_t now) const;

 private:
  struct Square { ui::PlateImage plate; bool turns; };
  ui::Scene tip_;
  std::vector<Square> ring_;   // what stands still, then the arc
};

}  // namespace pes::screens
