#include "screens/policy_view.h"

#include <iterator>
#include <optional>

namespace pes::screens {
namespace {

constexpr size_t kRows = 4;
const std::string kPopup = "main/window/popupMain";
constexpr std::array<uint32_t, kRows> kNames{1901253, 1900794, 1901256, 1900791}, kExplained{17891594, 17891595, 17891597, 17891596};   // texts of the game
constexpr uint32_t kOpen = 1901254, kRefused = 1901255;

ui::Library& opened(ui::Library& lib) {
  lib.open("common/menu/general/playerDialog.bin");
  return lib;
}

std::string row_part(size_t i) { return kPopup + "/p_list/c_list_" + std::to_string(i); }

}  // namespace

PolicyView::PolicyView(ui::Library& lib, Content content, uint32_t now) : lib_(lib), c_(content), scene_(opened(lib), "playerDialog") {
  scene_.part(kPopup + "/headline/text_headline").text_colour = ui::kDialogTitle;
  const ui::Box room = scene_.boxes(0).at(row_part(0) + "/list_selector");
  ui::selector_room(scene_, row_part(0) + "/list_selector", room.x1 - room.x0);
  for (size_t i = 0; i < kRows; ++i) scene_.part(row_part(i) + "/list_item").text = std::string(lib_.text(kNames[i]).value_or(""));
  show(now);
}

void PolicyView::show(uint32_t now) {
  const auto look = [&](const std::string& part, bool here) {
    ui::Part& p = scene_.part(part);
    const std::string label = here ? "cursorOver" : "cursorOut";
    if (p.label != label) p.label = label, p.since = now;
  };
  const auto colour = [](bool here) { return here ? std::optional(ui::kFocusedText) : std::nullopt; };
  scene_.part(kPopup + "/playerReport").text = std::string(lib_.text(kExplained[focus_]).value_or(""));
  for (size_t i = 0; i < kRows; ++i) {
    look(row_part(i) + "/plate", i == focus_);
    scene_.part(row_part(i) + "/list_item").text_colour = colour(i == focus_);
    if (i == 0) continue;
    scene_.part(row_part(i) + "/list_checkbox").picture = c_.boxes[i - 1] ? "cmnCheckbox-1" : "cmnCheckbox-0";
    scene_.part(row_part(i)).alpha = c_.refuse ? std::optional(ui::kUnavailable) : std::nullopt;
  }
  const std::string word = row_part(0) + "/list_selector/main/";
  scene_.part(word + "text").text = std::string(lib_.text(c_.refuse ? kRefused : kOpen).value_or(""));
  scene_.part(word + "text").text_colour = colour(focus_ == 0);
  for (const std::string arrow : {"arrow_0", "arrow_1"}) {
    scene_.part(word + arrow).visible = focus_ == 0;
    for (const char* inner : {"", "/flip/state/arrow"}) look(word + arrow + (*inner ? "/" + arrow + inner : inner), focus_ == 0);
  }
}

void PolicyView::move(ui::Step step, uint32_t now) {
  using ui::Direction;
  if (step.direction == Direction::left || step.direction == Direction::right) {
    if (focus_ == 0) c_.refuse = !c_.refuse;
  } else if (!c_.refuse) {   // else only the first row can be reached
    const bool down = step.direction == Direction::down;
    if (!step.fresh && (down ? focus_ + 1 == kRows : focus_ == 0)) return;
    focus_ = (focus_ + (down ? 1 : kRows - 1)) % kRows;
  }
  show(now);
}

void PolicyView::take(uint32_t now) {
  if (focus_ == 0) return;
  c_.boxes[focus_ - 1] = !c_.boxes[focus_ - 1];
  show(now);
}

std::vector<ui::ButtonHint> PolicyView::hints() const {
  std::vector<ui::ButtonHint> all = ui::dialog_hints(lib_);
  if (focus_ == 0) all.erase(all.begin());
  return all;
}

ui::DrawList PolicyView::draw(uint32_t now, ui::SceneReport* report) const {
  ui::DrawList out{ui::veil()}, own = scene_.draw(now, report);
  out.insert(out.end(), std::make_move_iterator(own.begin()), std::make_move_iterator(own.end()));
  return out;
}

}  // namespace pes::screens
