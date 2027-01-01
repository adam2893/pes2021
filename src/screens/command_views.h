// "Command Configuration": the two kinds to begin with side by side, and the page with the picture of the controller, the sets and the list in which the
// user makes one. Evidence: FINDINGS 2027-01-01 (command configuration).
#pragma once
#include <cstddef>
#include <cstdint>
#include <optional>

#include "menu/pad_commands.h"
#include "ui/focus.h"
#include "ui/library.h"
#include "ui/scene.h"
#include "ui/shared_parts.h"

namespace pes::screens {

class CommandTypeView {
 public:
  CommandTypeView(ui::Library& lib, size_t focus, uint32_t now);

  bool move(ui::Step step, uint32_t now);
  size_t focus() const { return focus_; }   // 0 standard, 1 alternate
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr, bool covered = false) const { return covered ? ui::draw_covered(scene_, now, report) : scene_.draw(now, report); }

 private:
  void show(uint32_t now);

  size_t focus_;
  ui::Scene scene_;
};

class CommandsView {
 public:
  enum Row : size_t { movement, standard, alternate, custom, ok };
  CommandsView(ui::Library& lib, bool with_ok, menu::PadSet set, bool cross, const menu::PadCommands& own, uint32_t now);   // with_ok: the focus begins there

  void values(menu::PadSet set, bool cross, const menu::PadCommands& own, uint32_t now);
  bool move(ui::Step step, uint32_t now);
  size_t focus() const { return focus_; }   // of the sets: a Row; of the list: a place of it

  // The list in which the user makes a set, with the ball (0) and without (1).
  void open_list(bool open, uint32_t now);
  bool list_open() const { return list_; }
  void turn(uint32_t now);
  bool defending() const { return defending_; }
  void take(std::optional<size_t> place, uint32_t now);   // the place that waits for another one
  std::optional<size_t> taken() const { return taken_; }
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr, bool covered = false) const { return covered ? ui::draw_covered(scene_, now, report) : scene_.draw(now, report); }

 private:
  void show(uint32_t now);
  void show_sets(uint32_t now);
  void show_list(uint32_t now);

  bool with_ok_, list_ = false, defending_ = false, cross_ = false;
  menu::PadSet set_ = menu::PadSet::standard;
  menu::PadCommands own_;
  size_t focus_ = 0;
  std::optional<size_t> taken_;
  ui::Scene scene_;
};

}  // namespace pes::screens
