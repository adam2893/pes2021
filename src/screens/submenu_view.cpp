#include "screens/submenu_view.h"

#include <utility>

namespace pes::screens {
namespace {

constexpr size_t kPlaces = 17;
constexpr float kWidth = 846;
const std::string kPage = "main/window/page";

ui::Library& opened(ui::Library& lib, bool boxes) {
  lib.open(boxes ? "common/menu/mode/languageSelect.bin" : "common/menu/system/cmnPartsComposite.bin");
  return lib;
}

}  // namespace

SubmenuView::SubmenuView(ui::Library& lib, std::string title, std::vector<std::string> rows, std::optional<size_t> ticked, size_t focus, uint32_t now, std::optional<size_t> marked)
    : rows_(std::move(rows)), ticked_(ticked), marked_(marked), at_{focus}, scene_(opened(lib, ticked.has_value()), ticked ? "languageSelect" : "cmnSubmenu") {
  ui::headline(scene_, "main/window/headline", std::move(title), kWidth);
  ui::choice_plates(scene_, kPage, int(kPlaces), 1);
  show(now);
}

bool SubmenuView::move(ui::Step step, uint32_t now) {
  if (!at_.move(step, rows_.size(), kPlaces)) return false;
  show(now);
  return true;
}

void SubmenuView::show(uint32_t now) {
  at_.show(kPlaces);
  const char* name = ticked_ ? "/text" : "/item";
  for (size_t i = 0; i < kPlaces; ++i) {
    const std::string c = kPage + "/choice_" + std::to_string(i);
    const size_t row = at_.first + i;
    scene_.part(c).visible = row < rows_.size();
    if (row >= rows_.size()) continue;
    const bool here = row == at_.focus;
    ui::look(scene_, c + "/plate", here, now);
    scene_.part(c + name).text = rows_[row];
    scene_.part(c + name).text_colour = ui::look_colour(here);
    if (ticked_) scene_.part(c + "/checkbox").picture = row == *ticked_ ? "cmnCheckbox-1" : "cmnCheckbox-0";
    else scene_.part(c).label = row == marked_ ? "newIcon_on" : "newIcon_off";
  }
  ui::scroll_bar(scene_, kPage + "/scroll", rows_.size(), kPlaces, at_.first);
}

}  // namespace pes::screens
