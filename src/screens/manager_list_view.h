// "Choose Your Appearance": the managers a new career offers, four on the page (layout managerPresetSelect). Beside the list the original shows the manager
// himself, a figure in three dimensions (graphics milestone).
// Evidence: FINDINGS 2026-12-31 (the start of a career).
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "ui/focus.h"
#include "ui/scene.h"
#include "ui/shared_parts.h"

namespace pes::screens {

class ManagerListView {
 public:
  struct Row { std::string name, picture; };   // the portrait's file
  ManagerListView(ui::Library& lib, std::vector<Row> rows, size_t focus, uint32_t now);

  bool move(ui::Step step, uint32_t now);
  size_t focus() const { return at_.focus; }
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr, bool covered = false) const { return covered ? ui::draw_covered(scene_, now, report) : scene_.draw(now, report); }

 private:
  void show(uint32_t now);

  std::vector<Row> rows_;
  ui::ListFocus at_;
  ui::Scene scene_;
};

}  // namespace pes::screens
