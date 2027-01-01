#include "screens/manager_list_view.h"

#include <utility>

namespace pes::screens {
namespace {

constexpr size_t kPlaces = 4;
constexpr uint32_t kTitle = 3342557;
constexpr float kWidth = 846;
const std::string kPage = "main/window/page";

ui::Library& with_packages(ui::Library& lib) {
  for (const char* p : {"general/managerPresetSelect", "parts/thumbnailNumber"}) lib.open("common/menu/" + std::string(p) + ".bin");
  return lib;
}

}  // namespace

ManagerListView::ManagerListView(ui::Library& lib, std::vector<Row> rows, size_t focus, uint32_t now) : rows_(std::move(rows)), at_{focus}, scene_(with_packages(lib), "managerPresetSelect") {
  ui::headline(scene_, "main/window/headline", std::string(lib.text(kTitle).value_or("")), kWidth);
  ui::choice_plates(scene_, kPage, int(kPlaces), 1);
  at_.show(kPlaces);
  show(now);
}

void ManagerListView::show(uint32_t now) {
  for (size_t i = 0; i < kPlaces; ++i) {
    const std::string c = kPage + "/choice_" + std::to_string(i);
    const size_t row = at_.first + i;
    scene_.part(c).visible = row < rows_.size();
    if (row >= rows_.size()) continue;
    const bool here = row == at_.focus;
    scene_.part(c + "/loaderTex").file = rows_[row].picture;
    scene_.part(c + "/loaderSwf_num/main/thumbailNumber").text = std::to_string(row + 1);
    scene_.part(c + "/text").text = rows_[row].name;
    scene_.part(c + "/text").text_colour = here ? std::optional(ui::kFocusedText) : std::nullopt;
    if (ui::Part& plate = scene_.part(c + "/plate"); plate.label != (here ? "cursorOver" : "cursorOut")) plate.label = here ? "cursorOver" : "cursorOut", plate.since = now;
  }
  ui::scroll_bar(scene_, kPage + "/scroll", rows_.size(), kPlaces, at_.first);
}

bool ManagerListView::move(ui::Step step, uint32_t now) {
  if (!at_.move(step, rows_.size(), kPlaces)) return false;
  show(now);
  return true;
}

}  // namespace pes::screens
