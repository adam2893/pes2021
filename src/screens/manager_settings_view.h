// "Manager Settings" of a new career: the manager's name, his country and what he wears at a match (layout editSettingList). Beside it the original shows
// the man himself, a figure in three dimensions (graphics milestone).
// Evidence: FINDINGS 2026-12-31 (the start of a career).
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

#include "ui/focus.h"
#include "ui/scene.h"
#include "ui/shared_parts.h"

namespace pes::screens {

class ManagerSettingsView {
 public:
  enum Row : size_t { name, country, attire, button, rows };   // a text to type, a page to open, a word to change with left and right, "OK"
  using Values = std::array<std::string, button>;
  ManagerSettingsView(ui::Library& lib, Values values, Row focus, uint32_t now);

  void values(Values values, uint32_t now);
  bool move(ui::Step step, uint32_t now);   // up and down; left and right are the caller's
  Row focus() const { return focus_; }
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr, bool covered = false) const { return covered ? ui::draw_covered(scene_, now, report) : scene_.draw(now, report); }

 private:
  void show(uint32_t now);

  Values values_;
  Row focus_;
  ui::Scene scene_;
};

}  // namespace pes::screens
