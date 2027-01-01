#include "screens/list_dialog_view.h"

#include <algorithm>
#include <iterator>
#include <stdexcept>
#include <utility>

namespace pes::screens {
namespace {

constexpr size_t kMostRows = 14;

ui::Library& opened(ui::Library& lib) {
  lib.open("common/menu/system/cmnDialogListHeader.bin");
  return lib;
}

std::string row_part(size_t i) { return "main/window/popupMain/page/choice_" + std::to_string(i); }

bool is_choice(const ListDialog::Row& r) { return !r.heading && r.value.empty(); }

}  // namespace

ListDialogView::ListDialogView(ui::Library& lib, ListDialog dialog, uint32_t now) : lib_(lib), rows_(std::move(dialog.rows)), scene_(opened(lib), "cmnDialogListHeader") {
  const auto first = std::find_if(rows_.begin(), rows_.end(), [](const auto& r) { return is_choice(r); });
  const bool read_only = first == rows_.end() && std::any_of(rows_.begin(), rows_.end(), [](const auto& r) { return !r.value.empty(); });
  if ((first == rows_.end() && !read_only) || rows_.size() > kMostRows) throw std::invalid_argument("a menu without a choice or with more than fourteen rows");
  focus_ = size_t(first - rows_.begin());
  for (const char* p : {"main/window", "main/window/popupMain"}) scene_.part(p).label = "setNumChoicesAuto_" + std::to_string(rows_.size());
  scene_.part("main/window/popupMain/headline/headline").text = std::move(dialog.title);
  scene_.part("main/window/popupMain/headline/headline").text_colour = ui::kDialogTitle;
  for (size_t i = 0; i < kMostRows; ++i) {
    scene_.part(row_part(i)).visible = i < rows_.size();
    if (i >= rows_.size()) continue;
    scene_.part(row_part(i)).label = rows_[i].heading ? "c_listHeader" : is_choice(rows_[i]) ? "c_item" : "c_itemValue";
    scene_.part(row_part(i) + (rows_[i].heading ? "/listHeader" : "/list_item")).text = rows_[i].text;
    if (!is_choice(rows_[i])) scene_.part(row_part(i) + "/list_value").text = rows_[i].value;
  }
  show_focus(now);
}

void ListDialogView::show_focus(uint32_t now) {
  for (size_t i = 0; i < rows_.size(); ++i) {
    if (!is_choice(rows_[i])) continue;
    ui::Part& plate = scene_.part(row_part(i) + "/plate_1");
    const std::string label = i == focus_ ? "cursorOver" : "cursorOut";
    if (plate.label == label) continue;
    plate.label = label;
    plate.since = now;
    auto& colour = scene_.part(row_part(i) + "/list_item").text_colour;
    if (i == focus_) colour = ui::kFocusedText; else colour.reset();
  }
}

bool ListDialogView::move(ui::Step step, uint32_t now) {
  if (step.direction != ui::Direction::up && step.direction != ui::Direction::down) return false;
  if (focus_ == rows_.size()) return false;
  const size_t by = step.direction == ui::Direction::down ? 1 : rows_.size() - 1;
  size_t to = focus_;
  do to = (to + by) % rows_.size(); while (!is_choice(rows_[to]));
  const bool round = step.direction == ui::Direction::down ? to < focus_ : to > focus_;
  if (to == focus_ || (round && !step.fresh)) return false;   // only a press leads from one end to the other, not a button held
  focus_ = to;
  show_focus(now);
  return true;
}

ui::DrawList ListDialogView::draw(uint32_t now, ui::SceneReport* report, bool covered) const {
  if (covered) return ui::draw_covered(scene_, now, report);
  ui::DrawList out{ui::veil()}, own = scene_.draw(now, report);
  out.insert(out.end(), std::make_move_iterator(own.begin()), std::make_move_iterator(own.end()));
  return out;
}

}  // namespace pes::screens
