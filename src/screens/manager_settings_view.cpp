#include "screens/manager_settings_view.h"

#include <utility>

namespace pes::screens {
namespace {

constexpr float kWidth = 846, kLine = 45;
constexpr size_t kPlaces = 17;
constexpr uint32_t kTitle = 1901171, kOk = 7077913;
constexpr std::array<uint32_t, ManagerSettingsView::button> kNames{1901116, 2293760, 3342473};
constexpr std::array<const char*, ManagerSettingsView::button> kParts{"textInput", "selectorJump", "selector"}, kLabels{"c_textInput", "c_jump", "c_selector"};
const std::string kRows = "main/window/p_menu", kButton = "main/window/okGroup/p_ok/c_ok";

std::string at(size_t row) { return kRows + "/c_menu_" + std::to_string(row); }

ui::Library& opened(ui::Library& lib) {
  lib.open("common/menu/mode/editSettingList.bin");
  lib.open(lib.language() + "/menu/system/cmnIcon.bin");
  return lib;
}

}  // namespace

ManagerSettingsView::ManagerSettingsView(ui::Library& lib, Values values, Row focus, uint32_t now) : values_(std::move(values)), focus_(focus), scene_(opened(lib), "editSettingList") {
  const auto text = [&](uint32_t number) { return std::string(lib.text(number).value_or("")); };
  scene_.part("main/window/info").label = "info_none";
  ui::headline(scene_, "main/window/headline", text(kTitle), kWidth);
  scene_.part(kRows).label = "setNumChoicesAuto_" + std::to_string(size_t(button));
  scene_.part("main/window/okGroup").move.second = kLine * float(button - 1);   // the layout has it under one row
  scene_.part("main/window/okGroup/p_ok").label = "btn_on";
  scene_.part(kButton + "/text").text = text(kOk);
  for (size_t i = button; i < kPlaces; ++i) scene_.part(at(i)).visible = false;
  for (size_t i = 0; i < button; ++i) {
    scene_.part(at(i)).label = kLabels[i];
    scene_.part(at(i) + "/setName").text = text(kNames[i]);
    scene_.part(at(i) + "/plate/plate_slice_/plate_slice_4").label = i % 2 ? "color_1" : "color_0";
  }
  const auto boxes = scene_.boxes(0);
  const auto width = [&](Row row) { const ui::Box& b = boxes.at(at(row) + "/" + kParts[row]); return b.x1 - b.x0; };
  ui::typed_room(scene_, at(name) + "/textInput", width(name));
  ui::jump_room(scene_, at(country) + "/selectorJump", width(country));
  ui::selector_room(scene_, at(attire) + "/selector", width(attire));
  show(now);
}

void ManagerSettingsView::values(Values values, uint32_t now) {
  values_ = std::move(values);
  show(now);
}

bool ManagerSettingsView::move(ui::Step step, uint32_t now) {
  ui::ListFocus list{.focus = focus_};
  if (!list.move(step, rows, rows)) return false;
  focus_ = Row(list.focus);
  show(now);
  return true;
}

void ManagerSettingsView::show(uint32_t now) {
  static constexpr std::array<const char*, button> kWords{"/textInput/main/word/textWord", "/selectorJump/main/text", "/selector/main/text"};
  for (size_t i = 0; i < button; ++i) {
    const bool here = focus_ == i;
    ui::look(scene_, at(i) + "/plate", here, now);
    scene_.part(at(i) + "/setName").text_colour = ui::look_colour(here);
    scene_.part(at(i) + kWords[i]).text = values_[i];
    scene_.part(at(i) + kWords[i]).text_colour = ui::look_colour(here);
  }
  const std::string sign = at(name) + "/textInput/main/word/iconTextInput";
  scene_.part(sign).visible = focus_ == name;
  ui::look(scene_, sign, focus_ == name, now);
  ui::look_jump(scene_, at(country) + "/selectorJump", focus_ == country, now);
  ui::look_arrows(scene_, at(attire) + "/selector", focus_ == attire, now);
  ui::look(scene_, kButton + "/plate", focus_ == button, now);
  scene_.part(kButton + "/text").text_colour = ui::look_colour(focus_ == button);
}

}  // namespace pes::screens
