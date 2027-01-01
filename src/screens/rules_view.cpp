#include "screens/rules_view.h"

#include <algorithm>
#include <utility>

#include "ui/shared_parts.h"

namespace pes::screens {
namespace {

constexpr float kLeftWidth = 558, kRightWidth = 1134;
constexpr size_t kPlaces = 8;
constexpr uint32_t kRegulations = 42008621, kDetails = 1639005, kYellow = 64880851, kRed = 64880852;   // texts of the game
const std::string kLeft = "main/window/listSelect", kRight = "main/window/listInfo";

ui::Library& with(ui::Library& lib) {
  lib.open("common/menu/general/compeRegulation.bin");
  return lib;
}
std::string text(ui::Library& lib, uint32_t n) { return std::string(lib.text(n).value_or("")); }

}  // namespace

RulesView::RulesView(ui::Library& lib, std::vector<Topic> topics, uint32_t now) : topics_(std::move(topics)), scene_(with(lib), "compeRegulation") {
  ui::headline(scene_, kLeft + "/headline_left", text(lib, kRegulations), kLeftWidth);
  ui::headline(scene_, kRight + "/headline_right", text(lib, kDetails), kRightWidth);
  scene_.part(kLeft + "/plate").label = "numChoices_" + std::to_string(std::clamp<size_t>(topics_.size(), 1, kPlaces));
  ui::choice_plates(scene_, kLeft + "/page", int(kPlaces), 1, "choice_");
  scene_.part(kRight + "/d_card/title_yellowCard").text = text(lib, kYellow);
  scene_.part(kRight + "/d_card/title_redCard").text = text(lib, kRed);
  show(now);
}

bool RulesView::move(ui::Step step, uint32_t now) {
  if (!at_.move(step, topics_.size(), kPlaces)) return false;
  show(now);
  return true;
}

void RulesView::show(uint32_t now) {
  for (size_t i = 0; i < kPlaces; ++i) {
    const std::string c = kLeft + "/page/choice_" + std::to_string(i);
    const size_t row = at_.first + i;
    const bool there = row < topics_.size(), here = there && row == at_.focus;
    scene_.part(c).visible = there;
    ui::choice_plate(scene_, c, here, now);
    if (!there) continue;
    scene_.part(c + "/text").text = topics_[row].title;
    scene_.part(c + "/text").text_colour = ui::look_colour(here);
  }
  if (topics_.empty()) return;
  const Topic& topic = topics_[at_.focus];
  scene_.part(kRight).label = topic.cards ? "switch_card" : "switch_description";
  if (topic.cards) {
    scene_.part(kRight + "/d_card/text_yellowCard").text = topic.yellow;
    scene_.part(kRight + "/d_card/text_redCard").text = topic.red;
  } else {
    scene_.part(kRight + "/d_description/title_description").text = topic.title;
    scene_.part(kRight + "/d_description/text_description").text = topic.text;
  }
}

}  // namespace pes::screens
