#include "screens/player_search_view.h"

#include <algorithm>
#include <utility>

#include "screens/player_parts.h"

namespace pes::screens {
namespace {

ui::Library& opened(ui::Library& lib, const char* layout, const char* group = "general") {
  lib.open(std::string("common/menu/") + group + "/" + layout + ".bin");
  lib.open(lib.language() + "/menu/system/cmnIcon.bin");
  return lib;
}
std::string text(ui::Library& lib, uint32_t n) { return std::string(lib.text(n).value_or("")); }

// The parts of the three layouts that show such a list.
struct ListLayout {
  const char *package, *group;
  size_t places;
  std::string head, list, row, name, box, method, method_name, method_word, beside, help;
};
const ListLayout& layout_of(ConditionListView::Kind kind) {
  using Kind = ConditionListView::Kind;
  static const std::string l = "main/window/windowLeft", r = "main/window/windowRight";
  static const ListLayout kSet{"editSettingList", "mode", 17, "main/window/headline", "main/window/p_menu", "c_menu_", "/setName", "/checkbox", "", "", "",
                               "main/window/info/helpBox/headline_helpBox", "main/window/info/helpBox/helpBox/main/text"};
  static const ListLayout kSkill{"skillSelect", "general", 16, l + "/headline", l + "/p_left", "c_left_", "/skillNameText", "/checkbox",
                                 l + "/p_searchSettings/c_searchSettings", "/text", "/selector", r + "/headline_right", r + "/p_right/helpBox/main/text"};
  static const ListLayout kPosition{"positionSelect", "general", 13, l + "/headline_left", l + "/p_position", "c_position_", "/positionName", "/checkbox",
                                    l + "/p_searchOption/c_searchOption", "/searchOption_item", "/searchOption_value", r + "/headline_right", ""};
  return kind == Kind::positions ? kPosition : kind == Kind::ticks_with_method ? kSkill : kSet;
}
constexpr uint32_t kDescription = 1507497, kMethod = 3342438, kPlayArea = 655414;
constexpr float kHalf = 846;
const std::string kPitch = "main/window/windowRight/p_grand";

}  // namespace

ConditionListView::ConditionListView(ui::Library& lib, Kind kind, std::string title, std::vector<Row> rows, std::string method, std::optional<size_t> focus, uint32_t now)
    : kind_(kind), scene_(opened(lib, layout_of(kind).package, layout_of(kind).group), layout_of(kind).package) {
  const ListLayout& l = layout_of(kind);
  on_method_ = has_method() && !focus;
  at_.focus = focus.value_or(0);
  ui::headline(scene_, l.head, std::move(title), kHalf);
  ui::headline(scene_, l.beside, text(lib, kind == Kind::positions ? kPlayArea : kDescription), kHalf);
  scene_.part("fullHDChecker").visible = false;
  if (has_method()) {
    const ui::Box room = scene_.boxes(0).at(l.method + l.method_word);
    ui::selector_room(scene_, l.method + l.method_word, room.x1 - room.x0);
    scene_.part(l.method + l.method_name).text = text(lib, kMethod);
  }
  if (kind == Kind::positions) {
    lib.open("common/menu/parts/pitchFigure.bin");
    lib.open("common/menu/general/positionSelectPlayer.bin");
    scene_.part("main/window/windowLeft").label = "switch_search";
    scene_.part("main/window/windowRight/p_trainingInfo").visible = false;
    for (int i = 0; i < 13; ++i) scene_.part(kPitch + "/positionSelectPlayer/p_grand/d_positionPoint_" + std::to_string(i) + "/ballSelect").label = "playerColor_off";
  }
  if (l.package == std::string_view("editSettingList")) {
    scene_.part("main/window/info").label = "info_helpBox";
    scene_.part("main/window/okGroup").visible = false;
    scene_.part(l.list).label = "setNumChoicesAuto_17";
  }
  if (kind == Kind::values) {
    const auto boxes = scene_.boxes(0);
    const ui::Box jump = boxes.at(l.list + "/c_menu_0/selectorJump"), choice = boxes.at(l.list + "/c_menu_0/selector");
    for (size_t i = 0; i < l.places; ++i) {
      ui::jump_room(scene_, l.list + "/" + l.row + std::to_string(i) + "/selectorJump", jump.x1 - jump.x0);
      ui::selector_room(scene_, l.list + "/" + l.row + std::to_string(i) + "/selector", choice.x1 - choice.x0);
    }
  }
  if (!l.help.empty()) {   // the box of 1142 x 225 with a text of 1070, as large as its place, 846 x 765
    const std::string box = l.help.substr(0, l.help.rfind('/'));
    scene_.part(box + "/plate").widen = kHalf / 1142;
    scene_.part(box + "/plate").stretch = 765.0f / 225;
    scene_.part(l.help).widen = (kHalf - 72.5f) / 1070;   // of the width the original gives it only the whole pixels below 774 count
    scene_.part(l.help).move.second = 22;
  }
  this->rows(std::move(rows), std::move(method), now);
}

void ConditionListView::rows(std::vector<Row> rows, std::string method, uint32_t now) {
  rows_ = std::move(rows);
  method_ = std::move(method);
  show(now);
}

bool ConditionListView::move(ui::Step step, uint32_t now) {
  if (step.direction != ui::Direction::up && step.direction != ui::Direction::down) return false;
  const bool down = step.direction == ui::Direction::down;
  const size_t last = rows_.size() - 1, places = layout_of(kind_).places;
  if (on_method_) {
    if (!down && !step.fresh) return false;
    at_.focus = down ? at_.first : std::min(at_.first + places - 1, last);
    on_method_ = false;
  } else if (at_.focus == (down ? last : 0)) {
    if (!has_method() || (down && !step.fresh)) return false;
    on_method_ = true;
  } else {
    at_.focus += down ? 1 : size_t(-1);
  }
  show(now);
  return true;
}

void ConditionListView::show(uint32_t now) {
  const ListLayout& l = layout_of(kind_);
  at_.show(l.places);
  if (has_method()) {
    ui::look(scene_, l.method + "/plate", on_method_, now);
    ui::look_arrows(scene_, l.method + l.method_word, on_method_, now);
    scene_.part(l.method + l.method_word + "/main/text").text = method_;
    scene_.part(l.method + l.method_word + "/main/text").text_colour = scene_.part(l.method + l.method_name).text_colour = ui::look_colour(on_method_);
  }
  if (kind_ != Kind::positions) ui::scroll_bar(scene_, l.list + "/scroll", rows_.size(), l.places, at_.first);
  for (size_t i = 0; i < l.places; ++i) {
    const std::string c = l.list + "/" + l.row + std::to_string(i);
    const size_t row = at_.first + i;
    scene_.part(c).visible = row < rows_.size();
    if (row >= rows_.size()) continue;
    const Row& r = rows_[row];
    const bool here = !on_method_ && row == at_.focus;
    ui::look(scene_, c + "/plate", here, now);
    scene_.part(c + "/plate/plate_slice_/plate_slice_4").label = row % 2 ? "color_1" : "color_0";
    scene_.part(c + l.name).text = r.name;
    scene_.part(c + l.name).text_colour = ui::look_colour(here);
    scene_.part(c).alpha = r.open ? std::nullopt : std::optional(ui::kUnavailable);
    if (kind_ == Kind::ticks_with_method) scene_.part(c + "/cmnIconTacticalConcept").visible = false;
    if (kind_ == Kind::values) {
      scene_.part(c).label = r.choice ? "c_selector" : "c_jump";
      const std::string value = c + (r.choice ? "/selector" : "/selectorJump");
      if (r.choice) ui::look_arrows(scene_, value, here, now);
      else ui::look_jump(scene_, value, here, now);
      scene_.part(value + "/main/text").text = r.value;
      scene_.part(value + "/main/text").text_colour = ui::look_colour(here);
    } else {
      if (kind_ == Kind::ticks) scene_.part(c).label = "c_checkBox";
      scene_.part(c + l.box).picture = r.ticked ? "cmnCheckbox-1" : "cmnCheckbox-0";
    }
    if (kind_ == Kind::positions) {
      scene_.part(c).label = "switch_search";
      position_icon(scene_, c + "/iconPosition", r.position);
      scene_.part(c + "/selector").visible = false;
      static constexpr const char* kPanels[] = {"GK", "CB", "LSB", "RSB", "DMF", "CMF", "LMF", "RMF", "OMF", "LWF", "RWF", "ST", "CF"};
      scene_.part(kPitch + "/pitchFigure/main/panel_" + kPanels[r.position]).label = r.ticked ? "playLevel_2" : "playLevel_0";
    }
  }
  if (!l.help.empty()) scene_.part(l.help).text = on_method_ ? " " : rows_[at_.focus].help;
}

}  // namespace pes::screens
