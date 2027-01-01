// The original's menu over a screen (layout cmnDialogListHeader): a title and up to fourteen rows, choices under headings. The veil over the screen below is
// part of it. Rows with a value on the right are only read. Not there yet: how it comes in and goes out.
// Evidence: FINDINGS 2026-12-30 (the menu of a player in the negotiations).
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "ui/focus.h"
#include "ui/scene.h"
#include "ui/shared_parts.h"

namespace pes::screens {

struct ListDialog {
  struct Row { std::string text; bool heading = false; std::string value = {}; };   // with a value it is no choice
  std::string title;
  std::vector<Row> rows;   // 1 to 14, at least one of them no heading; the choices before the values
};

class ListDialogView {
 public:
  // Times are pictures at 60 a second. Opens the dialog's package; the shared ones (cmn...) must be open. The first choice has the focus.
  // Throws std::invalid_argument for rows it cannot show.
  ListDialogView(ui::Library& lib, ListDialog dialog, uint32_t now);

  bool move(ui::Step step, uint32_t now);   // whether the focus went to another row
  size_t focus() const { return focus_; }   // a row's number, headings counted
  std::vector<ui::ButtonHint> hints() const { return ui::dialog_hints(lib_); }
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr, bool covered = false) const;   // covered: the veil is another's, over this one

 private:
  void show_focus(uint32_t now);

  ui::Library& lib_;
  std::vector<ListDialog::Row> rows_;
  size_t focus_ = 0;
  ui::Scene scene_;
};

}  // namespace pes::screens
