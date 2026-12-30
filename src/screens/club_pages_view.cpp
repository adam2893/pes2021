#include "screens/club_pages_view.h"

#include <algorithm>
#include <utility>

#include "screens/player_parts.h"
#include "ui/shared_parts.h"

namespace pes::screens {
namespace {

constexpr uint32_t kEditNumbers = 2097165;   // texts of the game
constexpr float kNumbersWidth = 1710;
const std::string kPage = "main/window/page", kHead = "main/window/headline";
constexpr size_t kColumns = 3, kRows = 17;   // of the numbers

ui::Library& with(ui::Library& lib, const std::string& package) {
  lib.open("common/menu/" + package + ".bin");
  lib.open(lib.language() + "/menu/system/cmnIcon.bin");
  return lib;
}
std::string text(ui::Library& lib, uint32_t n) { return std::string(lib.text(n).value_or("")); }

}  // namespace

ShirtNumbersView::ShirtNumbersView(ui::Library& lib, std::map<uint16_t, Holder> holders, uint32_t now)
    : holders_(std::move(holders)), scene_(with(lib, "mode/editUniformNumberSet"), "editUniformNumberSet") {
  ui::headline(scene_, kHead, text(lib, kEditNumbers), kNumbersWidth);
  show(now);
}

void ShirtNumbersView::holders(std::map<uint16_t, Holder> holders, uint32_t now) {
  holders_ = std::move(holders);
  show(now);
}

bool ShirtNumbersView::move(ui::Step step, uint32_t now) {
  const size_t column = focus_ % kColumns, last = total() - 1;
  size_t to = focus_;
  switch (step.direction) {
    case ui::Direction::up: if (focus_ >= kColumns) to -= kColumns; break;
    case ui::Direction::down: if (focus_ / kColumns < last / kColumns) to = std::min(focus_ + kColumns, last); break;
    // From an edge to the other one; the hundredth stands alone in its row, and what is beside it is in the row above.
    case ui::Direction::left: if (column > 0) --to; else if (step.fresh) to = focus_ + 2 <= last ? focus_ + 2 : focus_ - 1; break;
    case ui::Direction::right: if (column + 1 < kColumns && focus_ < last) ++to; else if (step.fresh) to = focus_ - 2; break;
  }
  if (to == focus_) return false;
  focus_ = to;
  show(now);
  return true;
}

void ShirtNumbersView::turn(int pages, uint32_t now) {
  page_ = size_t(int(page_) + pages + int(kPages)) % kPages;
  focus_ = std::min(focus_, total() - 1);
  show(now);
}

void ShirtNumbersView::pick(uint16_t number, uint32_t now) {
  picked_ = number;
  show(now);
}

void ShirtNumbersView::show(uint32_t now) {
  const size_t row = focus_ / kColumns, rows = (total() + kColumns - 1) / kColumns;
  first_ = std::min({std::max(first_, row + 1 < kRows ? 0 : row + 1 - kRows), row, rows - kRows});
  ui::page_switch(scene_, kHead, kNumbersWidth, page_ + 1, kPages);
  ui::choice_plates(scene_, kPage, int(kRows * kColumns), int(kColumns), "choice_", first_ * kColumns);
  for (size_t i = 0; i < kRows * kColumns; ++i) {
    const std::string c = kPage + "/choice_" + std::to_string(i);
    const size_t at = first_ * kColumns + i;
    scene_.part(c).visible = at < total();
    if (at >= total()) continue;
    const auto number = uint16_t(page_ * kOnPage + at + 1);
    const auto holder = holders_.find(number);
    const bool here = at == focus_;
    scene_.part(c).label = holder != holders_.end() ? "player_on" : "player_off";
    scene_.part(c + "/lockIcon").visible = false;
    scene_.part(c).alpha = number == picked_ ? std::optional(ui::kUnavailable) : std::nullopt;
    ui::look(scene_, c + "/plate", here, now);
    scene_.part(c + "/uniformNumber").text = std::to_string(number);
    for (const char* words : {"/uniformNumber", "/playerName", "/hyphen"}) scene_.part(c + words).text_colour = ui::look_colour(here);
    if (holder == holders_.end()) continue;
    position_icon(scene_, c + "/iconPosition", holder->second.position);
    scene_.part(c + "/playerName").text = holder->second.name;
  }
  ui::scroll_bar(scene_, kPage + "/scroll", rows, kRows, first_);
}

}  // namespace pes::screens
