#include "screens/save_list_view.h"

#include <utility>

namespace pes::screens {
namespace {

constexpr size_t kPlaces = 3, kMostLines = 4;
const std::string kPage = "main/window/page";

ui::Library& with_packages(ui::Library& lib) {
  for (const char* p : {"general/saveDataSelect", "parts/thumbnailNumber"}) lib.open("common/menu/" + std::string(p) + ".bin");
  return lib;
}

std::string place(size_t i) { return kPage + "/choice_" + std::to_string(i); }

const char* file_of(SaveRow::Picture p) {
  switch (p) {
    case SaveRow::Picture::career: return "ml";
    case SaveRow::Picture::fresh: return "new";
    case SaveRow::Picture::broken: return "broken";
    case SaveRow::Picture::none: break;
  }
  return "empty";
}

}  // namespace

SaveListView::SaveListView(ui::Library& lib, std::string title, std::vector<SaveRow> rows, size_t focus, uint32_t now)
    : lib_(with_packages(lib)), rows_(std::move(rows)), focus_(focus), scene_(lib, "saveDataSelect") {
  scene_.part("main/window/headline/title").text = std::move(title);
  scene_.part("main/window/plate").label = "numChoices_0";
  ui::choice_plates(scene_, kPage, int(kPlaces), 1);
  if (focus_ >= kPlaces) first_ = focus_ - kPlaces + 1;
  show_rows();
  show_focus(now);
}

void SaveListView::show_rows() {
  for (size_t i = 0; i < kPlaces; ++i) {
    const std::string c = place(i);
    const bool there = first_ + i < rows_.size();
    scene_.part(c).visible = there;
    if (!there) continue;
    const SaveRow& r = rows_[first_ + i];
    scene_.part(c + "/loaderTex").file = std::string("common/menu/saveicon/pes/saveicon_pes_") + file_of(r.picture) + ".png";
    scene_.part(c + "/loaderSwf_num/main/thumbailNumber").text = std::to_string(first_ + i + 1);
    scene_.part(c).label = r.lines.size() == 1 ? "1line" : std::to_string(r.lines.size()) + "lines";
    for (size_t k = 0; k < kMostLines; ++k) scene_.part(c + "/text_" + std::to_string(k)).text = k < r.lines.size() ? std::optional(r.lines[k]) : std::nullopt;
  }
  ui::scroll_bar(scene_, kPage + "/scroll", rows_.size(), kPlaces, first_);
}

void SaveListView::show_focus(uint32_t now) {
  for (size_t i = 0; i < kPlaces; ++i) {
    const bool here = first_ + i == focus_;
    const std::string plate = place(i) + "/plate", label = here ? "cursorOver" : "cursorOut";
    for (size_t k = 0; k < kMostLines; ++k) scene_.part(place(i) + "/text_" + std::to_string(k)).text_colour = here ? std::optional(ui::kFocusedText) : std::nullopt;
    if (scene_.part(plate).label == label) continue;
    scene_.part(plate).label = label;
    scene_.part(plate).since = now;
  }
}

bool SaveListView::move(ui::Step step, uint32_t now) {
  const bool down = step.direction == ui::Direction::down;
  if (!down && step.direction != ui::Direction::up) return false;
  if (down ? focus_ + 1 < rows_.size() : focus_ > 0) focus_ += down ? 1 : size_t(-1);
  else if (step.fresh) focus_ = down ? 0 : rows_.size() - 1;   // round, as in the original's other menus
  else return false;
  if (focus_ < first_) first_ = focus_;
  if (focus_ >= first_ + kPlaces) first_ = focus_ - kPlaces + 1;
  show_rows();
  show_focus(now);
  return true;
}

std::vector<ui::ButtonHint> SaveListView::hints() const {
  const auto text = [&](uint32_t n) { return std::string(lib_.text(n).value_or("")); };
  return {{ui::kConfirmButton, text(0x6C0023)}, {ui::kReturnButton, text(0x6C0029)}};
}

}  // namespace pes::screens
