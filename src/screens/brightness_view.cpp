#include "screens/brightness_view.h"

#include <string>

#include "menu/system_settings.h"

namespace pes::screens {
namespace {

constexpr float kPageWidth = 1422;
constexpr uint32_t kOkText = 7077913;
const std::string kRows = "main/window/p_menu", kButton = "main/window/p_ok/c_ok", kHelp = "main/window/helpBox/helpBox/main";

ui::Library& opened(ui::Library& lib) {
  lib.open("common/menu/mode/brightnessSetting.bin");
  return lib;
}

}  // namespace

BrightnessView::BrightnessView(ui::Library& lib, bool with_ok, std::array<int, 2> values, uint32_t now)
    : with_ok_(with_ok), values_(values), focus_(with_ok ? 2 : 0), scene_(opened(lib), "brightnessSetting") {
  const auto text = [&lib](uint32_t n) { return std::string(lib.text(n).value_or("")); };
  const menu::SettingPageInfo& page = menu::info(menu::SettingPage::brightness);
  scene_.part("main/window").label = with_ok ? "btn_on" : "btn_off";
  scene_.part("main/window/bg_black").visible = false;
  scene_.part("main/window/p_ok").visible = with_ok;
  scene_.part("main/window/p_ok").label = scene_.part(kButton).label = with_ok ? "okBtn_on" : "okBtn_off";
  scene_.part("main/window/p_ok/choiceGroup_btn").visible = false;
  scene_.part(kButton + "/text").text = text(kOkText);
  ui::headline(scene_, "main/window/headline", text(page.title), kPageWidth);
  ui::Part& help = scene_.part(kHelp + "/text");
  help.text = text(page.help);
  help.widen = (kPageWidth - 72) / 1070;   // the box is 1142 x 225 with a text of 1070
  help.move.second = 22;
  scene_.part(kHelp + "/plate").widen = kPageWidth / 1142;
  scene_.part(kHelp + "/plate").stretch = 222.f / 225;   // this layout makes the box 1.4 % higher; its plate stays 225, in whole units of the box
  for (size_t i = 0; i < values_.size(); ++i) scene_.part(kRows + "/c_menu_" + std::to_string(i) + "/slider").bar = ui::Part::Bar{.adjusts = true};
  const auto boxes = scene_.boxes(now);
  for (size_t i = 0; i < values_.size(); ++i) {
    const std::string c = kRows + "/c_menu_" + std::to_string(i);
    if (const auto at = boxes.find(c + "/slider"); at != boxes.end()) ui::slider_room(scene_, c + "/slider", at->second.x1 - at->second.x0, true);
    scene_.part(c + "/setName").text = text(page.rows[i].name.text);
  }
  ui::choice_plates(scene_, kRows, 2, 1, "c_menu_");
  show(now);
}

void BrightnessView::values(std::array<int, 2> values, uint32_t now) {
  values_ = values;
  show(now);
}

bool BrightnessView::move(ui::Step step, uint32_t now) {
  ui::ListFocus at{.focus = focus_};
  const size_t all = values_.size() + (with_ok_ ? 1 : 0);
  if (!at.move(step, all, all)) return false;
  focus_ = at.focus;
  show(now);
  return true;
}

void BrightnessView::show(uint32_t now) {
  for (size_t i = 0; i < values_.size(); ++i) {
    const std::string c = kRows + "/c_menu_" + std::to_string(i);
    const bool here = i == focus_;
    ui::look(scene_, c + "/plate", here, now);
    scene_.part(c + "/setName").text_colour = ui::look_colour(here);
    scene_.part(c + "/slider/main/text").text = std::to_string(values_[i]);
    scene_.part(c + "/slider/main/text").text_colour = ui::look_colour(here);
    scene_.part(c + "/slider").bar = ui::Part::Bar{.value = double(values_[i]), .most = double(kMost), .grip = here, .beside = ui::kSliderNumber, .adjusts = true};
    ui::look_arrows(scene_, c + "/slider", here, now);
  }
  ui::look(scene_, kButton + "/plate", focus_ == values_.size(), now);
  scene_.part(kButton + "/text").text_colour = ui::look_colour(focus_ == values_.size());
}

}  // namespace pes::screens
