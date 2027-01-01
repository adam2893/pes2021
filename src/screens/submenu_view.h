// A plain list of names to choose from: the original's submenus (layout cmnSubmenu) and its languages, where each has a box and one of them a tick
// (layout languageSelect). Evidence: FINDINGS 2026-12-31 (the main menu's settings).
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

class SubmenuView {
 public:
  // `ticked`: the row with the tick, for a list with boxes. `marked`: the row with the mark for something new, for one without. `closed`: the rows that cannot
  // be taken; they are dimmed and the focus passes them by.
  SubmenuView(ui::Library& lib, std::string title, std::vector<std::string> rows, std::optional<size_t> ticked, size_t focus, uint32_t now,
              std::optional<size_t> marked = std::nullopt, std::vector<bool> closed = {}, const char* mark = "newIcon_on");

  bool move(ui::Step step, uint32_t now);
  size_t focus() const { return at_.focus; }
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr, bool covered = false) const { return covered ? ui::draw_covered(scene_, now, report) : scene_.draw(now, report); }

 private:
  void show(uint32_t now);
  bool closed(size_t row) const { return row < closed_.size() && closed_[row]; }

  const char* mark_;   // the layout's name for the dot
  std::vector<std::string> rows_;
  std::optional<size_t> ticked_, marked_;
  std::vector<bool> closed_;
  ui::ListFocus at_;
  ui::Scene scene_;
};

}  // namespace pes::screens
