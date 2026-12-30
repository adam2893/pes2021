// The original's window "Team Role Effect" over a screen (layout teamRoleInfo): the name of a role and what it does, by headings. The veil over the screen
// below is part of it. Not there yet: how it comes in and goes out.
// Evidence: FINDINGS 2026-12-30 (the player's menu, second part).
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "ui/focus.h"
#include "ui/scene.h"

namespace pes::screens {

struct RoleEffects {
  struct Group { std::string title; std::vector<std::string> effects; };   // each a text of one or more lines
  std::string role;
  std::vector<Group> groups;
};

class RoleView {
 public:
  // Opens the window's package; the shared ones (cmn...) must be open.
  RoleView(ui::Library& lib, const RoleEffects& content);

  bool move(ui::Step step);   // up and down, when there are more lines than places
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr) const;

 private:
  struct Line { std::string text; bool heading = false; };
  void show();

  std::vector<Line> lines_;
  size_t first_ = 0;
  ui::Scene scene_;
};

}  // namespace pes::screens
