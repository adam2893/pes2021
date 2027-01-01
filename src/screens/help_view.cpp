#include "screens/help_view.h"

#include <iterator>
#include <string>

namespace pes::screens {
namespace {

constexpr size_t kPlaces = 13;        // of the list
constexpr float kLinePitch = 45;      // of the text's font
// The original counts the lines that fit into the mask's height, with 3 stage pixels to spare (0x140E42680): 627 pixels hold fourteen.
constexpr size_t kLines = 14;
constexpr uint32_t kConfirm = 0x6C0023, kReturn = 0x6C0029;
const std::string kList = "main/window/pageGroup_itemSelect/p_itemSelect", kText = "main/window/pageGroup_explanation/p_explanation";

ui::Library& opened(ui::Library& lib) {
  lib.open("common/menu/system/selectHelp.bin");
  return lib;
}

}  // namespace

HelpView::HelpView(ui::Library& lib, menu::HelpChapter chapter, bool single, uint32_t now)
    : lib_(lib), scene_(opened(lib), "selectHelp"), chapter_(chapter), single_(single), reads_(single) {
  scene_.part("main/window/headline/text").text = std::string(lib_.text(chapter_.title).value_or(""));
  ui::choice_plates(scene_, kList, int(kPlaces), 1, "c_itemSelect_");
  show(now);
}
HelpView::HelpView(ui::Library& lib, const menu::HelpChapter& chapter, uint32_t now) : HelpView(lib, chapter, false, now) {}
HelpView::HelpView(ui::Library& lib, const menu::HelpTopic& topic, uint32_t now) : HelpView(lib, {menu::page_help::kTitle, {&topic, 1}}, true, now) {}

bool HelpView::move(ui::Step step, uint32_t now) {
  if (!reads_) {
    if (!at_.move(step, chapter_.topics.size(), kPlaces)) return false;
  } else {
    const bool down = step.direction == ui::Direction::down;
    if (!(down ? line_ + kLines < lines_ : step.direction == ui::Direction::up && line_ > 0)) return false;
    line_ += down ? 1 : size_t(-1);
  }
  show(now);
  return true;
}

void HelpView::take(uint32_t now) {
  if (reads_) return;
  reads_ = true;
  line_ = 0;
  show(now);
}

void HelpView::turn(int by, uint32_t now) {   // 0x140E784A0, 0x140E78930; the list then stands on the topic that was read last
  if (!reads_ || single_ || by == 0) return;
  const size_t n = chapter_.topics.size();
  at_.focus = (at_.focus + (by > 0 ? 1 : n - 1)) % n;
  line_ = 0;
  show(now);
}

bool HelpView::back(uint32_t now) {
  if (single_ || !reads_) return false;
  reads_ = false;
  show(now);
  return true;
}

void HelpView::show(uint32_t now) {
  scene_.part("main/window").label = reads_ ? "switch_explanation" : "switch_itemSelect";
  if (reads_) show_text();
  else show_list(now);
}

void HelpView::show_list(uint32_t now) {
  at_.show(kPlaces);
  for (size_t i = 0; i < kPlaces; ++i) {
    const std::string c = kList + "/c_itemSelect_" + std::to_string(i);
    const size_t n = at_.first + i;
    scene_.part(c).visible = n < chapter_.topics.size();
    if (n >= chapter_.topics.size()) continue;
    ui::look(scene_, c + "/plate", n == at_.focus, now);
    scene_.part(c + "/newIcon").label = "newIcon_off";
    scene_.part(c + "/itemSelect_text").text = std::string(lib_.text(chapter_.topics[n].title).value_or(""));
    scene_.part(c + "/itemSelect_text").text_colour = ui::look_colour(n == at_.focus);
  }
  ui::scroll_bar(scene_, kList + "/scroll", chapter_.topics.size(), kPlaces, at_.first);
}

void HelpView::show_text() {
  const menu::HelpTopic& topic = chapter_.topics[at_.focus];
  const std::string body = kText + "/explanation_maskBox/explanation_text", text = ui::pad_text(lib_.text(topic.text).value_or(""));
  scene_.part(kText + "/subtitle").text = std::string(lib_.text(topic.title).value_or(""));
  for (const char* p : {"/text_L1", "/text_R1"}) scene_.part(kText + p).visible = !single_;
  scene_.part(body).text = text;
  const ui::Box room = scene_.boxes(0).at(body);
  ui::TextStyle style;
  style.wrap = true;
  lines_ = ui::wrapped_lines(text, room.x1 - room.x0, style, [&](int n) { return lib_.font(n); }).size();
  scene_.part(body).move.second = -kLinePitch * float(line_);
  ui::scroll_bar(scene_, kText + "/scroll", lines_, kLines, line_);
}

std::vector<ui::ButtonHint> HelpView::hints() const {
  std::vector<ui::ButtonHint> out;
  if (!reads_) out.push_back({ui::kConfirmButton, std::string(lib_.text(kConfirm).value_or(""))});
  out.push_back({ui::kReturnButton, std::string(lib_.text(kReturn).value_or(""))});
  return out;
}

ui::DrawList HelpView::draw(uint32_t now, ui::SceneReport* report, bool covered) const {
  if (covered) return ui::draw_covered(scene_, now, report);
  ui::DrawList out{ui::veil()}, own = scene_.draw(now, report);
  out.insert(out.end(), std::make_move_iterator(own.begin()), std::make_move_iterator(own.end()));
  return out;
}

}  // namespace pes::screens
