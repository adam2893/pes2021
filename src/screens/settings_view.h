// The original's general page of settings (layout settingList): rows with a name and a value that is typed, opens a page, is changed with left and right,
// or a bar, with a text over them and a button under them where a page has one. More than fifteen rows scroll. Used by the advanced search, the club's money
// and the system settings.
// Evidence: FINDINGS 2026-12-30 (advanced search; the club's money).
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "ui/focus.h"
#include "ui/scene.h"
#include "ui/shared_parts.h"

namespace pes::screens {

class SettingsView {
 public:
  struct Row {
    enum class Kind : uint8_t { typed, page, choice, bar };   // a text to type, a page or dialog of its own, a word or a bar to change with left and right
    std::string name, value;
    Kind kind = Kind::page;
    bool locked = false;     // shown, but it cannot be changed now: dimmed
    int at = 0, most = 1;    // of a bar; `value` is the number beside it
  };
  struct Words {
    std::string title;
    std::string help;     // empty: no text over the rows
    std::string button;   // empty: no button under them
    int help_lines = 0;   // the height of the text's box, as the layout counts it
  };
  SettingsView(ui::Library& lib, const Words& words, std::vector<Row> rows, uint32_t now);

  void rows(std::vector<Row> rows, uint32_t now);   // as many as before
  void help(std::string text);                      // another text in the box over the rows
  bool move(ui::Step step, uint32_t now);           // up and down; left and right are the caller's
  void focus(size_t row, uint32_t now);
  size_t focus() const { return focus_; }           // the number of rows: the button
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr, bool covered = false) const { return covered ? ui::draw_covered(scene_, now, report) : scene_.draw(now, report); }

 private:
  void show(uint32_t now);

  std::vector<Row> rows_;
  bool button_;
  size_t focus_ = 0, first_ = 0;   // first_: the row at the top
  ui::Scene scene_;
};

}  // namespace pes::screens
