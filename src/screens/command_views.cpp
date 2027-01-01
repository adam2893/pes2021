#include "screens/command_views.h"

#include <string>
#include <vector>

namespace pes::screens {
namespace {

using menu::PadSet;
constexpr uint32_t kTitle = 327680, kAttack = 327699, kDefence = 327700, kMovement = 327744, kStick = 6750223, kCross = 6750257, kOk = 7077913;
constexpr uint32_t kSets[]{327751, 327752, 327728};
constexpr float kPageWidth = 1710;

ui::Library& opened(ui::Library& lib, const char* package) {
  lib.open("common/menu/" + std::string(package) + ".bin");
  return lib;
}
std::string text(ui::Library& lib, uint32_t number) { return ui::pad_text(lib.text(number).value_or("")); }

}  // namespace

CommandTypeView::CommandTypeView(ui::Library& lib, size_t focus, uint32_t now) : focus_(focus), scene_(opened(lib, "mode/keyConfigType"), "keyConfigType") {
  static constexpr struct { uint32_t name, about, shoot, dash; const char* lines; } kTypes[]{{327751, 18415717, 327753, 327755, "type_pes"}, {327752, 18415718, 327754, 327756, "type_another"}};   // 0x142672B40
  for (size_t i = 0; i < 2; ++i) {
    const std::string c = "main/window/page/choice_" + std::to_string(i);
    scene_.part(c + "/item").text = text(lib, kTypes[i].name);
    for (int line = 0; line < 6; ++line) scene_.part(c + "/menu_description/description_" + std::to_string(line)).text = line ? "" : text(lib, kTypes[i].about);
    scene_.part(c + "/buttonAssignText").label = kTypes[i].lines;
    scene_.part(c + "/buttonAssignText/button_shoot").text = text(lib, kTypes[i].shoot);
    scene_.part(c + "/buttonAssignText/button_dash").text = text(lib, kTypes[i].dash);
  }
  show(now);
}

bool CommandTypeView::move(ui::Step step, uint32_t now) {
  const bool side = step.direction == ui::Direction::left || step.direction == ui::Direction::right;
  const size_t to = step.direction == ui::Direction::right ? 1 : 0;
  if (!side || (to == focus_ && !step.fresh)) return false;
  focus_ = 1 - focus_;   // two places: the end is followed by the beginning
  show(now);
  return true;
}

void CommandTypeView::show(uint32_t now) {
  for (size_t i = 0; i < 2; ++i) {
    const std::string c = "main/window/page/choice_" + std::to_string(i);
    ui::look(scene_, c, i == focus_, now);
    scene_.part(c + "/item").text_colour = ui::look_colour(i == focus_);
    scene_.part(c + "/menu_description/description_0").text_colour = ui::look_colour(i == focus_);
  }
}

namespace {
const std::string kSetRows = "main/window/pageSwitch/p_keyConfig/p_keyConfig", kListRows = "main/window/pageSwitch/p_custom/p_custom", kOkButton = "main/window/p_ok/p_ok/c_ok";
std::string set_row(size_t i) { return kSetRows + "/C_keyConfig_" + std::to_string(i); }
std::string list_row(size_t i) { return kListRows + "/c_custom_" + std::to_string(i); }
}

CommandsView::CommandsView(ui::Library& lib, bool with_ok, PadSet set, bool cross, const menu::PadCommands& own, uint32_t now)
    : with_ok_(with_ok), cross_(cross), set_(set), own_(own), focus_(with_ok ? ok : movement), scene_(opened(lib, "mode/keyConfig"), "keyConfig") {
  scene_.part("main/window").label = with_ok ? "btn_on" : "btn_off";
  ui::choice_plates(scene_, kSetRows, 4, 1, "C_keyConfig_");
  ui::choice_plates(scene_, kListRows, int(menu::kPadButtons), 2, "c_custom_");
  const auto boxes = scene_.boxes(now);
  if (const auto at = boxes.find(set_row(0) + "/selector"); at != boxes.end()) ui::selector_room(scene_, set_row(0) + "/selector", at->second.x1 - at->second.x0);
  scene_.part(set_row(0) + "/item").text = text(lib, kMovement);
  for (size_t i = 0; i < std::size(kSets); ++i) scene_.part(set_row(i + 1) + "/item").text = text(lib, kSets[i]);
  scene_.part(kOkButton + "/text").text = text(lib, kOk);
  show(now);
}

void CommandsView::values(PadSet set, bool cross, const menu::PadCommands& own, uint32_t now) {
  set_ = set;
  cross_ = cross;
  own_ = own;
  show(now);
}

bool CommandsView::move(ui::Step step, uint32_t now) {
  std::vector<ui::Box> places;
  const auto boxes = scene_.boxes(now);
  if (list_) for (size_t i = 0; i < menu::kPadButtons; ++i) places.push_back(boxes.at(list_row(i) + "/plate"));
  else for (size_t i = 0; i < 4; ++i) places.push_back(boxes.at(set_row(i) + "/plate"));
  if (!list_ && with_ok_) places.push_back(boxes.at(kOkButton + "/plate"));
  if (!list_ && (step.direction == ui::Direction::left || step.direction == ui::Direction::right)) return false;
  const auto to = ui::next_choice(places, focus_, step, true);
  if (!to) return false;
  focus_ = *to;
  show(now);
  return true;
}

void CommandsView::open_list(bool open, uint32_t now) {
  list_ = open;
  focus_ = open ? 0 : size_t(custom);
  taken_.reset();
  show(now);
}

void CommandsView::turn(uint32_t now) {
  defending_ = !defending_;
  show(now);
}

void CommandsView::take(std::optional<size_t> place, uint32_t now) {
  taken_ = place;
  show(now);
}

void CommandsView::show(uint32_t now) {
  ui::Library& lib = scene_.library();
  scene_.part("main/window/pageSwitch").label = list_ ? "switch_custom" : "switch_keyConfig";
  ui::headline(scene_, "main/window/headline", text(lib, !list_ ? kTitle : defending_ ? kDefence : kAttack), kPageWidth);
  if (list_) ui::page_switch(scene_, "main/window/headline", kPageWidth, defending_ ? 2 : 1, 2);
  scene_.part("main/window/headline/lr").visible = list_;

  // The picture names what the set with the focus does, and the ticked one when the focus is elsewhere (0x140AC1DA0).
  const PadSet shown = list_ ? PadSet::custom : focus_ >= standard && focus_ <= custom ? PadSet(focus_ - standard) : set_;
  const menu::PadCommands& c = menu::pad_set(shown, own_);
  const auto order = menu::pad_picture_order();
  for (size_t i = 0; i < order.size(); ++i) {
    const std::string at = "main/window/controller/buttonName_" + std::to_string(i);
    const uint8_t with = c.attack[size_t(order[i])], without = c.defence[size_t(order[i])];
    const bool one = c.shared(order[i]);
    scene_.part(at).label = one ? "buttonName_single" : "buttonName_double";
    scene_.part(at + "/buttonDouble/control_name_0").text = text(lib, menu::pad_command_text(false, with));
    scene_.part(at + "/buttonDouble/control_name_1").text = text(lib, menu::pad_command_text(true, without));
    scene_.part(at + "/buttonSingle/control_name_2").text = text(lib, menu::pad_command_text(true, without));
  }
  if (list_) show_list(now); else show_sets(now);
}

void CommandsView::show_sets(uint32_t now) {
  ui::Library& lib = scene_.library();
  for (size_t i = 0; i < 4; ++i) {
    ui::look(scene_, set_row(i) + "/plate", i == focus_, now);
    scene_.part(set_row(i) + "/item").text_colour = ui::look_colour(i == focus_);
    if (i) scene_.part(set_row(i) + "/checkbox").picture = size_t(set_) + 1 == i ? "cmnCheckbox-1" : "cmnCheckbox-0";
  }
  scene_.part(set_row(0) + "/selector/main/text").text = text(lib, cross_ ? kCross : kStick);
  ui::look_arrows(scene_, set_row(0) + "/selector", focus_ == movement, now);
  ui::look(scene_, kOkButton + "/plate", focus_ == ok, now);
  scene_.part(kOkButton + "/text").text_colour = ui::look_colour(focus_ == ok);
}

void CommandsView::show_list(uint32_t now) {
  ui::Library& lib = scene_.library();
  const auto order = menu::pad_list_order();
  for (size_t i = 0; i < order.size(); ++i) {
    const std::string r = list_row(i);
    ui::look(scene_, r + "/plate", i == focus_, now);
    scene_.part(r).alpha = taken_ == i ? std::optional(ui::kUnavailable) : std::nullopt;
    scene_.part(r + "/key").text = text(lib, menu::pad_button_text(order[i]));
    scene_.part(r + "/operation").text = text(lib, menu::pad_command_text(defending_, (defending_ ? own_.defence : own_.attack)[size_t(order[i])]));
    scene_.part(r + "/operation").text_colour = ui::look_colour(i == focus_);
  }
}

}  // namespace pes::screens
