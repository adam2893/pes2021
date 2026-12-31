#include "screens/lineup_type_view.h"

#include <array>
#include <string>

namespace pes::screens {
namespace {

constexpr uint32_t kTitle = 1704253, kHelp = 14745695;   // the title: the layout's own m_mainTextID
constexpr std::array<uint32_t, LineupTypeView::choices> kNames{1704254, 1704252}, kDescriptions{18284978, 18284979};
const std::string kPage = "main/window/page";

std::string place(size_t i) { return kPage + "/choice_" + std::to_string(i); }

ui::Library& opened(ui::Library& lib) {
  lib.open("common/menu/general/modeStartType.bin");
  for (size_t i = 0; i < LineupTypeView::choices; ++i) lib.open("common/menu/general/modeStartType_tex/modeStartTypeMl_" + std::to_string(i) + ".bin");
  return lib;
}

}  // namespace

LineupTypeView::LineupTypeView(ui::Library& lib, uint32_t now) : scene_(opened(lib), "modeStartType") {
  const auto text = [&](uint32_t number) { return std::string(lib.text(number).value_or("")); };
  scene_.part("main/window/headline/title").text = text(kTitle);
  scene_.part("main/window/helpBox/help_text").text = text(kHelp);
  for (size_t i = 0; i < choices; ++i) {
    scene_.part(place(i) + "/item").text = text(kNames[i]);
    scene_.part(place(i) + "/descriptionMultiline0/description_0").text = text(kDescriptions[i]);
    scene_.part(place(i) + "/image").picture = "modeStartTypeMl-" + std::to_string(i);
  }
  ui::choice_plates(scene_, kPage, int(choices), int(choices));
  show(now);
}

bool LineupTypeView::move(ui::Step step, uint32_t now) {
  const Choice to = step.direction == ui::Direction::right ? original : step.direction == ui::Direction::left ? clubs : focus_;
  if (to == focus_) return false;
  focus_ = to;
  show(now);
  return true;
}

void LineupTypeView::show(uint32_t now) {
  for (size_t i = 0; i < choices; ++i) {
    const bool here = i == focus_;
    for (const std::string& part : {place(i), place(i) + "/plate"}) ui::look(scene_, part, here, now);
    for (const char* words : {"/item", "/descriptionMultiline0/description_0"}) scene_.part(place(i) + words).text_colour = ui::look_colour(here);
  }
}

}  // namespace pes::screens
