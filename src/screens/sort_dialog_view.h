// The original's dialog for the order of a list (layout sortDialog): rows of which each stands at one of several words, and a button below them. The veil over
// the screen below is part of it. Not there yet: how it comes in and goes out.
// Evidence: FINDINGS 2026-12-29 (the squad list).
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "ui/focus.h"
#include "ui/scene.h"

namespace pes::screens {

class SortDialogView {
 public:
  struct Row { std::string name; std::vector<std::string> words; size_t at = 0; };   // the word it stands at
  // Times are pictures at 60 a second. Opens the dialog's package; the shared ones (cmn...) must be open. rows: 1 to 12.
  SortDialogView(ui::Library& lib, std::string title, std::vector<Row> rows, uint32_t now);

  void move(ui::Step step, uint32_t now);          // up and down lead to another row, left and right to another word, from the last to the first
  bool on_button() const { return focus_ == rows_.size(); }
  size_t at(size_t row) const { return rows_[row].at; }
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr) const;

 private:
  void show(uint32_t now);
  std::vector<Row> rows_;
  size_t focus_ = 0;                               // a row or, behind the last, the button
  ui::Scene scene_;
};

}  // namespace pes::screens
