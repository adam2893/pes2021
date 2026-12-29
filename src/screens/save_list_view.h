// The original's list of saves (layout saveDataSelect), for loading and for saving: a picture, a number and up to four lines for each place, three
// places on the page. It knows no files and no career.
// Evidence: FINDINGS 2026-12-29 (the lists of saves).
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "ui/focus.h"
#include "ui/scene.h"
#include "ui/shared_parts.h"

namespace pes::screens {

struct SaveRow {
  enum class Picture : uint8_t { career, none, fresh, broken };   // none: nothing to load here; fresh: a place for a new save
  Picture picture = Picture::none;
  std::vector<std::string> lines;                                 // one to four
};

class SaveListView {
 public:
  // Times are pictures at 60 a second. Opens the list's packages; the shared ones (cmn...) must be open. At least three rows.
  SaveListView(ui::Library& lib, std::string title, std::vector<SaveRow> rows, size_t focus, uint32_t now);

  bool move(ui::Step step, uint32_t now);   // whether the focus went to another row
  size_t focus() const { return focus_; }
  std::vector<ui::ButtonHint> hints() const;
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr) const { return scene_.draw(now, report); }

 private:
  void show_rows();
  void show_focus(uint32_t now);

  ui::Library& lib_;
  std::vector<SaveRow> rows_;
  size_t focus_, first_ = 0;
  ui::Scene scene_;
};

}  // namespace pes::screens
