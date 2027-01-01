#include "screens/settings_view.h"

#include <algorithm>
#include <optional>
#include <utility>

namespace pes::screens {
namespace {

constexpr float kPageWidth = 1422, kLine = 45;
constexpr size_t kPlaces = 15;
constexpr int kBlocks = 15;   // a bar of more steps than that is one piece with a grip
const std::string kRowsPart = "main/window/p_menu", kOk = "main/window/p_ok/c_ok", kHelp = "main/window/helpBox";

ui::Library& opened(ui::Library& lib) {
  lib.open("common/menu/system/settingList.bin");
  lib.open(lib.language() + "/menu/system/cmnIcon.bin");
  return lib;
}

}  // namespace

SettingsView::SettingsView(ui::Library& lib, const Words& words, std::vector<Row> rows, uint32_t now) : button_(!words.button.empty()), scene_(opened(lib), "settingList") {
  scene_.part("fullHDChecker").visible = false;
  scene_.part("main/window").label = "helpBox_text";
  scene_.part(kHelp).label = "numHelpBoxLines_" + std::to_string(words.help_lines);
  scene_.part("main/window/p_ok").label = scene_.part(kOk).label = button_ ? "okBtn_on" : "okBtn_off";
  scene_.part("main/window/p_ok").visible = button_;
  scene_.part(kOk + "/text").text = words.button;
  scene_.part(kRowsPart).label = "numChoices_" + std::to_string(std::min(rows.size(), kPlaces));
  ui::headline(scene_, "main/window/headline", words.title, kPageWidth);
  const auto boxes = scene_.boxes(0);
  if (words.help_lines) {   // the box of 1142 x 225 with a text of 1070, as large as its place; the rows begin under it
    const float height = kLine * float(words.help_lines);
    scene_.part(kHelp + "/helpBox/main/plate").widen = kPageWidth / 1142;
    scene_.part(kHelp + "/helpBox/main/plate").stretch = height / 225;
    ui::Part& help = scene_.part(kHelp + "/helpBox/main/text");
    help.text = words.help;
    help.widen = (kPageWidth - 72) / 1070;
    help.move.second = 22;
    scene_.part(kRowsPart).move.second = height;
  }
  if (button_) {   // the button follows the last row
    const float place = scene_.boxes(0).at(kOk).y0, rows_at = boxes.at(kRowsPart + "/c_menu_0").y0 + kLine * float(words.help_lines);
    scene_.part("main/window/p_ok").move.second += rows_at + kLine * float(std::min(rows.size(), kPlaces)) - place;
  }
  for (size_t i = rows.size(); i < kPlaces; ++i) scene_.part(kRowsPart + "/c_menu_" + std::to_string(i)).visible = false;
  for (size_t i = 0; i < std::min(rows.size(), kPlaces); ++i) {
    const std::string c = kRowsPart + "/c_menu_" + std::to_string(i);
    if (const auto at = boxes.find(c + "/selector"); at != boxes.end()) ui::selector_room(scene_, c + "/selector", at->second.x1 - at->second.x0);
    if (const auto at = boxes.find(c + "/slider"); at != boxes.end() && rows[i].kind == Row::Kind::bar) {
      scene_.part(c + "/slider").bar = ui::Part::Bar{.adjusts = true};   // its arrows and its number are there only then
      ui::slider_room(scene_, c + "/slider", at->second.x1 - at->second.x0, true);
    }
    scene_.part(c + "/jump/jumpArrow").movie = "cmnJump";
    const std::string typed = c + "/textInput_0";
    if (const auto at = boxes.find(typed); at != boxes.end()) ui::typed_room(scene_, typed, at->second.x1 - at->second.x0);
  }
  this->rows(std::move(rows), now);
}

void SettingsView::rows(std::vector<Row> rows, uint32_t now) {
  rows_ = std::move(rows);
  show(now);
}

void SettingsView::help(std::string text) { scene_.part(kHelp + "/helpBox/main/text").text = std::move(text); }

void SettingsView::focus(size_t row, uint32_t now) {
  focus_ = row;
  show(now);
}

bool SettingsView::move(ui::Step step, uint32_t now) {
  const size_t all = rows_.size() + (button_ ? 1 : 0);
  ui::ListFocus at{.focus = focus_, .first = first_};
  do {
    if (!at.move(step, all, rows_.size() > kPlaces ? kPlaces : all)) return false;
  } while (at.focus < rows_.size() && rows_[at.focus].locked);   // passed over
  focus_ = at.focus;
  show(now);
  return true;
}

void SettingsView::show(uint32_t now) {
  static constexpr const char* kKinds[] = {"c_textInput", "c_jump", "c_selector", "c_slider"};
  if (focus_ < rows_.size()) {
    ui::ListFocus at{.focus = focus_, .first = first_};
    at.show(kPlaces);
    first_ = at.first;
  }
  ui::scroll_bar(scene_, kRowsPart + "/scroll", rows_.size(), kPlaces, first_);
  for (size_t i = first_; i < std::min(first_ + kPlaces, rows_.size()); ++i) {
    const std::string c = kRowsPart + "/c_menu_" + std::to_string(i - first_);
    const Row& r = rows_[i];
    const bool here = i == focus_;
    scene_.part(c).label = kKinds[size_t(r.kind)];
    scene_.part(c + "/plate_0/plate_slice_/plate_slice_4").label = i % 2 ? "color_1" : "color_0";
    scene_.part(c).alpha = r.locked ? std::optional(ui::kUnavailable) : std::nullopt;
    ui::look(scene_, c + "/plate_0", here, now);
    ui::Part& name = scene_.part(c + "/setName");
    name.text = r.name;
    name.text_colour = ui::look_colour(here);
    ui::Part& value = scene_.part(c + (r.kind == Row::Kind::typed ? "/textInput_0/main/word/textWord" : r.kind == Row::Kind::page ? "/jump/jump" : r.kind == Row::Kind::bar ? "/slider/main/text" : "/selector/main/text"));
    value.text = r.value;
    value.text_colour = ui::look_colour(here);
    const bool blocks = r.most <= kBlocks && !r.locked;   // the volumes; the values of a camera are bars of one piece, and never to be changed
    if (r.kind == Row::Kind::bar)
      scene_.part(c + "/slider").bar = ui::Part::Bar{.value = double(r.at), .most = double(r.most), .grip = here && !blocks, .beside = ui::kSliderNumber, .stepped = blocks, .adjusts = true};
    scene_.part(c + "/jump/jumpArrow").visible = here;
    scene_.part(c + "/textInput_0/main/word/iconTextInput").visible = here;
    ui::look(scene_, c + "/textInput_0/main/word/iconTextInput", here, now);
    ui::look(scene_, c + "/jump", here, now);
    ui::look(scene_, c + "/jump/jumpArrow/flip/state/arrow", here, now);
    ui::look_arrows(scene_, c + (r.kind == Row::Kind::bar ? "/slider" : "/selector"), here && !r.locked, now);
  }
  ui::look(scene_, kOk + "/plate", focus_ == rows_.size(), now);
  scene_.part(kOk + "/text").text_colour = ui::look_colour(focus_ == rows_.size());
}

}  // namespace pes::screens
