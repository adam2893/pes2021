#include "screens/scouting_view.h"

#include <algorithm>
#include <utility>

#include "screens/emblems.h"
#include "screens/player_parts.h"

namespace pes::screens {
namespace {

const std::string kLists = "main/window/windowMain", kBeside = "main/window/windowSub", kPlayers = kBeside + "/p_player";
const std::string kLeft = "main/window/windowLeft", kRight = "main/window/windowRight";
constexpr float kListWidth = 1134, kBesideWidth = 558, kHalf = 846, kEmblem = 141;
// Texts of the game.
constexpr uint32_t kOrdersTitle = 2031720, kFocusTitle = 1901199, kBudgetTitle = 3342464, kFoundTitle = 1901168, kNothing = 1901118, kOthers = 36765717;
constexpr uint32_t kScouting = 1901117, kExplained = 18219606, kAreaTitle = 2490431;
constexpr std::array<uint32_t, ScoutOrderView::kRows> kRowNames{1901117, 6619184, 1901198, 2490431, 1901199, 3342464};

ui::Library& opened(ui::Library& lib, const char* layout) {
  lib.open(std::string("common/menu/general/") + layout + ".bin");
  lib.open(lib.language() + "/menu/system/cmnIcon.bin");
  return lib;
}
std::string text(ui::Library& lib, uint32_t n) { return std::string(lib.text(n).value_or("")); }

void icon(ui::Scene& s, const std::string& part, const ScoutedPosition& p) {
  static constexpr std::array<const char*, 4> kParts{"position_GK", "position_DF", "position_MF", "position_FW"};
  if (const int* position = std::get_if<int>(&p)) position_icon(s, part, *position);
  else if (const TeamPart* of = std::get_if<TeamPart>(&p)) s.part(part).label = kParts[size_t(*of)];
}

void look(ui::Scene& s, const std::string& part, bool here, uint32_t now) {
  ui::Part& p = s.part(part);
  const std::string label = here ? "cursorOver" : "cursorOut";
  if (p.label != label) p.label = label, p.since = now;
}

auto colour(bool here) { return here ? std::optional(ui::kFocusedText) : std::nullopt; }

}  // namespace

ScoutListView::ScoutListView(ui::Library& lib, uint32_t now) : lib_(lib), scene_(opened(lib, "scoutSettingList"), "scoutSettingList") {
  ui::headline(scene_, kLists + "/headline_left", text(lib, kOrdersTitle), kListWidth);
  ui::headline(scene_, kBeside + "/headline_right", text(lib, kFoundTitle), kBesideWidth);
  scene_.part(kLists + "/p_list/listHeader/characteristic_item").text = text(lib, kFocusTitle);
  scene_.part(kLists + "/p_list/listHeader/marketValue_item").text = text(lib, kBudgetTitle);
  ui::choice_plates(scene_, kLists + "/p_list", int(kOrders), 1, "c_list_");
  show(now);
}

void ScoutListView::orders(std::array<Order, kOrders> orders, uint32_t now) {
  orders_ = std::move(orders);
  show(now);
}

bool ScoutListView::move(ui::Step step, uint32_t now) {
  ui::ListFocus at{.focus = focus_};
  if (!at.move(step, kOrders, kOrders)) return false;
  focus_ = at.focus;
  show(now);
  return true;
}

void ScoutListView::show(uint32_t now) {
  for (size_t i = 0; i < kOrders; ++i) {
    const std::string c = kLists + "/p_list/c_list_" + std::to_string(i), order = c + "/scoutSet_0/";
    const Order& o = orders_[i];
    const bool here = i == focus_;
    look(scene_, c + "/plate", here, now);
    scene_.part(c).label = o.active ? "scoutSet_on" : "scoutSet_off";
    scene_.part(order + "newIcon").visible = o.news;
    const auto write = [&](const std::string& part, const std::string& words) {
      ui::Part& t = scene_.part(part);
      t.text = words;
      t.text_colour = colour(here);
    };
    write(c + "/scoutSet_1/scoutSetOff", text(lib_, kNothing));
    const std::string* words = std::get_if<std::string>(&o.position);
    scene_.part(order + "positionValue").label = words ? "position_off" : "position_on";
    scene_.part(order + "positionValue/iconPosition").visible = !words;
    write(order + "positionValue/position_value", words ? *words : "");
    icon(scene_, order + "positionValue/iconPosition", o.position);
    write(order + "area_value", o.area);
    write(order + "characteristic_value", o.focus);
    write(order + "marketValue_value", o.budget);
  }

  const Order& o = orders_[focus_];
  // The original writes no names once there are 15 and more, a case we have not seen: here the first 14 stay beside the number of the others.
  const bool over = o.found.size() >= kFound;
  const char* label = !o.message.empty() ? "player_none" : over ? "player_existsOver" : "player_exists";
  scene_.part(kPlayers).label = scene_.part(kPlayers + "/players").label = label;
  scene_.part(kPlayers + "/playerNone").text = o.message;
  const size_t shown = !o.message.empty() ? 0 : over ? kFound - 1 : o.found.size();
  for (size_t i = 0; i < kFound; ++i) {
    const std::string p = kPlayers + "/players/d_player_" + std::to_string(i);
    scene_.part(p).visible = i < shown;
    if (i >= shown) continue;
    scene_.part(p + "/outsidePlayerName_value").text = o.found[i].name;
    scene_.part(p + "/outsidePlayerOvarall_value").text = o.found[i].rating;
    position_icon(scene_, p + "/outsidePlayerOvarall_iconPosition", o.found[i].position);
  }
  std::string others = text(lib_, kOthers);
  if (const size_t at = others.find("%d"); at != std::string::npos) others.replace(at, 2, std::to_string(o.found.size() - shown));
  scene_.part(kPlayers + "/players/numOver").text = over ? others : "";
}

ScoutOrderView::ScoutOrderView(ui::Library& lib, Content content, Map map, uint32_t now) : lib_(lib), scene_(opened(lib, "scoutSetting"), "scoutSetting") {
  ui::headline(scene_, kLeft + "/headline_left", text(lib, kScouting), kHalf);
  ui::headline(scene_, kRight + "/headline_right", text(lib, kAreaTitle), kHalf);
  const std::string box = kLeft + "/helpBox/main";   // 1142 x 225 with a text of 1070, as large as its place, 846 x 270
  scene_.part(box + "/plate").widen = kHalf / 1142;
  scene_.part(box + "/plate").stretch = 270.0f / 225;
  ui::Part& help = scene_.part(box + "/text");
  help.text = text(lib, kExplained);
  help.widen = (kHalf - 72) / 1070;
  help.move.second = 22;
  ui::choice_plates(scene_, kLeft + "/p_list", int(kRows), 1, "c_list_");
  const ui::Box room = scene_.boxes(0).at(kLeft + "/p_list/c_list_0/selector");
  for (size_t i = 0; i < kRows; ++i) {
    const std::string c = kLeft + "/p_list/c_list_" + std::to_string(i);
    scene_.part(c + "/item").text = text(lib, kRowNames[i]);
    ui::selector_room(scene_, c + "/selector", room.x1 - room.x0);
  }
  set(std::move(content), std::move(map), now);
}

void ScoutOrderView::set(Content content, Map map, uint32_t now) {
  c_ = std::move(content);
  map_ = std::move(map);
  show(now);
}

std::optional<ScoutOrderView::Row> ScoutOrderView::move(ui::Step step, uint32_t now) {
  using ui::Direction;
  std::optional<Row> changed;
  if (step.direction == Direction::left || step.direction == Direction::right) {
    Choices& c = c_[focus_];
    if (c.of.size() < 2) return {};
    c.at = (c.at + (step.direction == Direction::right ? 1 : c.of.size() - 1)) % c.of.size();
    changed = Row(focus_);
  } else {
    const size_t by = step.direction == Direction::down ? 1 : kRows - 1;
    size_t to = focus_;
    do to = (to + by) % kRows; while (!c_[to].open && to != focus_);
    if (!step.fresh && (by == 1 ? to < focus_ : to > focus_)) return {};
    focus_ = to;
  }
  show(now);
  return changed;
}

void ScoutOrderView::show(uint32_t now) {
  for (size_t i = 0; i < kRows; ++i) {
    const std::string c = kLeft + "/p_list/c_list_" + std::to_string(i), word = c + "/selector/main/";
    const Choices& row = c_[i];
    const bool here = i == focus_;
    look(scene_, c + "/plate", here, now);
    scene_.part(c).alpha = row.open ? std::nullopt : std::optional(ui::kUnavailable);
    scene_.part(c + "/item").text_colour = colour(here);
    const ScoutedPosition none;
    const ScoutedPosition& at = row.at < row.of.size() ? row.of[row.at] : none;
    const std::string* words = std::get_if<std::string>(&at);
    scene_.part(c).label = words ? "positionIcon_off" : "positionIcon_on";
    icon(scene_, c + "/iconPosition", at);
    scene_.part(word + "text").text = words ? *words : "";
    scene_.part(word + "text").text_colour = colour(here);
    for (const std::string arrow : {"arrow_0", "arrow_1"}) {
      scene_.part(word + arrow).visible = here;
      for (const std::string& inner : {arrow, arrow + "/" + arrow + "/flip/state/arrow"}) look(scene_, word + inner, here, now);
    }
  }
  scene_.part(kRight + "/loaderTex").picture = map_.picture;
  for (size_t i = 0; i < 2; ++i) {
    const std::string e = kRight + "/loaderSwf_emblems/d_emblemCompe_" + std::to_string(i);
    const bool there = i < map_.competitions.size();
    scene_.part(e).label = there ? "emblem_on" : "emblem_off";
    scene_.part(e + "/emblemCompe").visible = there;
    if (there) scene_.part(e + "/emblemCompe").file = competition_emblem(lib_, map_.competitions[i], kEmblem);
  }
}

}  // namespace pes::screens
