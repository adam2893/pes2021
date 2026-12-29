#include "screens/sort_dialog_view.h"

#include <algorithm>
#include <utility>

#include "ui/shared_parts.h"

namespace pes::screens {
namespace {

const std::string kMain = "main/window/popupMain", kButton = kMain + "/pageGroup_btn/p_btn/c_btn";
constexpr size_t kMostRows = 12;

ui::Library& opened(ui::Library& lib) {
  lib.open("common/menu/general/sortDialog.bin");
  return lib;
}

std::string row_part(size_t i) { return kMain + "/p_list/c_list_" + std::to_string(i); }

// cmnSelector as its script lays it out for the room it gets: an arrow at each end, the word in the middle.
void lay_out_selector(ui::Scene& s, const std::string& part, float width) {
  constexpr float kWidth = 400, kText = 328, kArrow = 36;
  s.part(part + "/main/arrow_1").move.first = width - kWidth;
  s.part(part + "/main/arrow_1/arrow_1/flip").label = "flip_right";
  s.part(part + "/main/arrow_0/arrow_0/flip").label = "flip_left";
  s.part(part + "/main/text").widen = (width - 2 * kArrow) / kText;
}

}  // namespace

SortDialogView::SortDialogView(ui::Library& lib, std::string title, std::vector<Row> rows, uint32_t now) : rows_(std::move(rows)), scene_(opened(lib), "sortDialog") {
  const std::string many = "numChoices_" + std::to_string(std::clamp<size_t>(rows_.size(), 1, kMostRows));
  for (const std::string& p : {std::string("main/window"), kMain}) scene_.part(p).label = many;
  scene_.part(kMain + "/headline/text_headline").text = std::move(title);
  scene_.part(kMain + "/headline/text_headline").text_colour = ui::kDialogTitle;
  const auto boxes = scene_.boxes(0);
  for (size_t i = 0; i < kMostRows; ++i) {
    scene_.part(row_part(i)).visible = i < rows_.size();
    if (i >= rows_.size()) continue;
    scene_.part(row_part(i) + "/text_item").text = rows_[i].name;
    scene_.part(row_part(i) + "/plate/plate_slice_").label = i % 2 ? "color_1" : "color_0";
    const ui::Box& room = boxes.at(row_part(i) + "/selector");
    lay_out_selector(scene_, row_part(i) + "/selector", room.x1 - room.x0);
  }
  show(now);
}

void SortDialogView::show(uint32_t now) {
  const auto look = [&](const std::string& part, bool here) {
    ui::Part& p = scene_.part(part);
    const std::string label = here ? "cursorOver" : "cursorOut";
    if (p.label != label) p.label = label, p.since = now;
  };
  const auto colour = [](bool here) { return here ? std::optional(ui::kFocusedText) : std::nullopt; };
  for (size_t i = 0; i < rows_.size(); ++i) {
    const std::string c = row_part(i), word = c + "/selector/main/text";
    const bool here = i == focus_;
    look(c + "/plate", here);
    for (const std::string arrow : {"arrow_0", "arrow_1"})
      for (const char* inner : {"", "/flip/state/arrow"}) look(c + "/selector/main/" + arrow + (*inner ? "/" + arrow + inner : inner), here);
    scene_.part(word).text = rows_[i].words[rows_[i].at];
    scene_.part(word).text_colour = scene_.part(c + "/text_item").text_colour = colour(here);
  }
  look(kButton + "/plate", on_button());
  scene_.part(kButton + "/c_btn_text_ok").text_colour = colour(on_button());
}

void SortDialogView::move(ui::Step step, uint32_t now) {
  using ui::Direction;
  const size_t places = rows_.size() + 1;
  if (step.direction == Direction::up || step.direction == Direction::down) {
    const bool down = step.direction == Direction::down;
    if (!step.fresh && (down ? focus_ + 1 == places : focus_ == 0)) return;
    focus_ = (focus_ + (down ? 1 : places - 1)) % places;
  } else {
    if (on_button()) return;
    Row& r = rows_[focus_];
    r.at = (r.at + (step.direction == Direction::right ? 1 : r.words.size() - 1)) % r.words.size();
  }
  show(now);
}

ui::DrawList SortDialogView::draw(uint32_t now, ui::SceneReport* report) const {
  ui::DrawList out{ui::veil()};
  ui::DrawList own = scene_.draw(now, report);
  out.insert(out.end(), std::make_move_iterator(own.begin()), std::make_move_iterator(own.end()));
  return out;
}

}  // namespace pes::screens
