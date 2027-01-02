// The main menu of the modes League and Cup: the competition's badge, the date, the entries or those of the open one, and at the right the next match.
// It draws the state of menu::CareerMenu and changes it. Evidence: FINDINGS 2027-01-02 (the modes League and Cup).
#pragma once
#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "menu/career_menu.h"
#include "ui/focus.h"
#include "ui/scene.h"
#include "ui/shared_parts.h"

namespace pes::screens {

struct ModeMenuContent {
  uint32_t competition = 0;          // by its emblem's number
  std::string date;
  std::string title, name;           // competition and round, and the two teams; or what stands there instead
  std::array<uint32_t, 2> teams{};   // by their emblems' numbers; the first alone is shown large when there is no match
  bool match = false;
};

class ModeMenuView {
 public:
  // Opens the menu's packages; the shared ones (cmn...) must be open. Throws std::runtime_error if something is missing.
  ModeMenuView(ui::Library& lib, menu::CareerMenu& menu, const ModeMenuContent& content, uint32_t now);

  bool move(ui::Step step, uint32_t now);                          // whether the focus went elsewhere
  std::optional<menu::CareerMenu::Taken> confirm(uint32_t now);    // as menu::CareerMenu
  bool back(uint32_t now);
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr) const;
  const std::shared_ptr<const ui::Scene>& backdrop() const { return backdrop_; }   // where this menu has a background of its own; null: that of the competition

 private:
  void show(uint32_t now);

  ui::Library& lib_;
  menu::CareerMenu& menu_;
  ui::Scene scene_, next_;
  std::shared_ptr<const ui::Scene> backdrop_;
};

}  // namespace pes::screens
