#include "screens/player_list_view.h"

#include <algorithm>
#include <array>
#include <utility>

#include "screens/player_parts.h"

namespace pes::screens {
namespace {

constexpr float kWidth = 666;
const std::string kLeft = "main/window/windowLeft", kList = kLeft + "/p_list", kCompared = kLeft + "/compareGroup/p_compare/choice";

const char* name_of(PlayerListView::Layout l) {
  static constexpr const char* kNames[] = {"playerListBase", "playerListBaseCompare", "playerListBaseTraining"};
  return kNames[size_t(l)];
}
ui::Library& opened(ui::Library& lib, PlayerListView::Layout l) {
  lib.open(std::string("common/menu/general/") + name_of(l) + ".bin");
  lib.open(lib.language() + "/menu/system/cmnIcon.bin");
  return lib;
}

std::string choice(size_t i) { return kList + "/choice_" + std::to_string(i); }

}  // namespace

PlayerListView::PlayerListView(ui::Library& lib, std::vector<std::string> titles, Layout layout, uint32_t now)
    : layout_(layout), page_rows_(comparing() ? 14 : 17), titles_(std::move(titles)), scene_(opened(lib, layout), name_of(layout)) {
  scene_.part("main/window/loaderTex_model").visible = false;   // the player as a model: with the graphics of the match (register UI-P16)
  for (size_t i = 0; i < page_rows_ + (comparing() ? 1 : 0) && layout != Layout::training; ++i) {
    const std::string c = i < page_rows_ ? choice(i) : kCompared;
    scene_.part(c + "/parts_playerName").label = "checkBox_off";
    for (const char* unused : {"/parts_powerGauge", "/parts_iconNew", "/parts_iconRegisterd", "/parts_lockIcon", "/parts_playerName/checkbox"}) scene_.part(c + unused).visible = false;
  }
  show(now);
}

ui::Box PlayerListView::panel() const { return scene_.boxes(0).at("main/window/xywh_playerListInfo"); }

void PlayerListView::rows(std::vector<Row> rows, uint32_t now, size_t focus) {
  rows_ = std::move(rows);
  at_ = {.focus = rows_.empty() ? 0 : std::min(focus, rows_.size() - 1)};
  at_.show(page_rows_);
  show(now);
}

void PlayerListView::compare(std::optional<Row> row) {
  other_ = std::move(row);
  show_row(kCompared, other_ ? &*other_ : nullptr, false, 0);
}

void PlayerListView::show_row(const std::string& part, const Row* row, bool here, uint32_t now) {
  using Kind = Value::Kind;
  if (layout_ == Layout::training) {
    if (!row) return;
    position_icon(scene_, part + "/iconPosition", row->position);
    for (const auto& [where, words] : {std::pair{"/playerName", &row->name}, {"/trainingValue/trainingValue", &row->values.at(0).text}}) {
      scene_.part(part + where).text = *words;
      scene_.part(part + where).text_colour = ui::look_colour(here);
    }
    scene_.part(part).label = "c_text";
    ui::Part& jump = scene_.part(part + "/trainingValue/jump");
    jump.movie = "cmnJump", jump.visible = here;
    ui::look(scene_, part + "/trainingValue/jump/flip/state/arrow", here, now);
    return;
  }
  const bool nobody = row && row->nobody;
  scene_.part(part + "/parts_playerName").visible = !nobody;
  if (nobody) {
    scene_.part(part).label = "switch_text";
    scene_.part(part + "/noSetting").text_colour = here ? std::optional(ui::kFocusedText) : std::nullopt;
    return;
  }
  const std::string box = part + "/parts_playerName/checkbox";
  const bool ticks = row && row->ticked;
  scene_.part(part + "/parts_playerName").label = ticks ? "checkBox_on" : "checkBox_off";
  scene_.part(box).visible = ticks;
  if (ticks) scene_.part(box).picture = *row->ticked ? "cmnCheckbox-1" : "cmnCheckbox-0";
  scene_.part(part).alpha = row && row->unavailable ? std::optional(ui::kUnavailable) : std::nullopt;
  position_icon(scene_, part + "/parts_playerName/iconPosition", row ? std::optional(row->position) : std::nullopt);
  const auto colour = here ? std::optional(ui::kFocusedText) : std::nullopt;
  const auto write = [&](const char* where, const std::string& words) {
    ui::Part& t = scene_.part(part + where);
    t.text = words;
    t.text_colour = colour;
  };
  write("/parts_playerName/playerName", row ? row->name : "-");
  const Value value = row && page_ < row->values.size() ? row->values[page_] : Value{};
  static constexpr std::array<const char*, 5> kLabels{"switch_allOver", "switch_value", "switch_valueRight", "switch_slider", "switch_absence"};
  scene_.part(part).label = kLabels[size_t(value.kind)];
  switch (value.kind) {
    case Kind::rating: write("/parts_allOver/allOver", value.text); break;
    case Kind::middle: write("/parts_value/value", value.text); break;
    case Kind::right: write("/parts_valueRight/valueRight", value.text); break;
    case Kind::blocks: scene_.part(part + "/parts_slider/slider").bar = value.lit ? std::optional(ui::Part::Bar{double(*value.lit), 10}) : std::nullopt; break;
    case Kind::absent:
      write("/parts_absence/absence_value", value.text);
      scene_.part(part + "/parts_absence/iconAbsence").visible = !value.text.empty();
      scene_.part(part + "/parts_absence/iconAbsence").label = "injury_0";
      break;
  }
}

void PlayerListView::show(uint32_t now) {
  if (page_ < titles_.size()) ui::headline(scene_, kLeft + "/headline", titles_[page_], kWidth);
  if (titles_.size() > 1) ui::page_switch(scene_, kLeft + "/headline", kWidth, page_ + 1, titles_.size(), true);
  if (comparing())   // the count and the compared player stand below the last row
    for (const std::string& part : {kLeft, kList}) scene_.part(part).label = "setNumChoicesAuto_" + std::to_string(std::clamp<size_t>(rows_.size(), 1, page_rows_));
  ui::choice_plates(scene_, kList, int(page_rows_), 1, "choice_", at_.first);   // the shade goes with the player, not with the place
  for (size_t i = 0; i < page_rows_; ++i) {
    const std::string c = choice(i);
    const size_t row = at_.first + i;
    const bool there = row < rows_.size(), here = there && row == at_.focus;
    scene_.part(c).visible = there;
    const std::string label = here ? "cursorOver" : "cursorOut";
    if (auto& plate = scene_.part(c + "/plate"); plate.label != label) plate.label = label, plate.since = now;
    if (there) show_row(c, &rows_[row], here, now);
  }
  if (comparing()) scene_.part(kList + "/playerCount/playerCount").text = std::to_string(rows_.empty() ? 0 : at_.focus + 1) + "/" + std::to_string(rows_.size());
  ui::scroll_bar(scene_, kList + "/scroll", rows_.size(), page_rows_, at_.first);
  if (comparing()) show_row(kCompared, other_ ? &*other_ : nullptr, false, now);
}

bool PlayerListView::move(ui::Step step, uint32_t now) {
  if (!at_.move(step, rows_.size(), page_rows_)) return false;
  show(now);
  return true;
}

void PlayerListView::turn(int by) {
  if (titles_.empty() || !by) return;
  page_ = (page_ + (by > 0 ? 1 : titles_.size() - 1)) % titles_.size();
  show(0);
}

}  // namespace pes::screens
