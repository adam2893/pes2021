#include "screens/club_pages_view.h"

#include <algorithm>
#include <utility>

#include "screens/player_parts.h"
#include "ui/shared_parts.h"

namespace pes::screens {
namespace {

constexpr uint32_t kEditNumbers = 2097165;   // texts of the game
constexpr float kNumbersWidth = 1710;
const std::string kPage = "main/window/page", kMenu = "main/window/p_menu", kHead = "main/window/headline";
constexpr size_t kColumns = 3, kRows = 17;   // of the numbers

ui::Library& with(ui::Library& lib, const std::string& package) {
  lib.open("common/menu/" + package + ".bin");
  lib.open(lib.language() + "/menu/system/cmnIcon.bin");
  return lib;
}
std::string text(ui::Library& lib, uint32_t n) { return std::string(lib.text(n).value_or("")); }

constexpr uint32_t kStatusTitles[] = {7078056, 18088924, 1704602}, kStatusEmpty[] = {18154325, 18154326, 18154327};
constexpr size_t kStatusRows = 5, kResultRows = 16;
constexpr float kResultsWidth = 1422;
// The rows of "Club Performance"; heading or entry.
struct MenuRow { uint32_t text; bool heading; };
constexpr MenuRow kPerformance[] = {{4915221, true}, {1704492, false}, {33357976, false}, {1704583, true}, {1704554, false}, {1704555, false}, {1638418, false},
                                    {1704499, true}, {1704556, false}, {1704557, false}, {1638418, false}};
constexpr uint32_t kOutline = 7078205, kPerformanceHelp = 14745700;
constexpr size_t kMenuPlaces = 17, kOpenEntries = 2, kFirstEntry = 1;   // the two that can be chosen follow each other
constexpr float kHalfWidth = 846;
const char* const kStatusLabels[] = {"list_appearanceNum", "list_unavailable", "list_registration"};
const char* const kStatusWords[] = {"/text_nationalTeam/nationalTeam", "/text_periodUnavailable/periodUnavailable", "/text_negotiationStatus/negotiationStatus"};

}  // namespace

ShirtNumbersView::ShirtNumbersView(ui::Library& lib, std::map<uint16_t, Holder> holders, uint32_t now)
    : holders_(std::move(holders)), scene_(with(lib, "mode/editUniformNumberSet"), "editUniformNumberSet") {
  ui::headline(scene_, kHead, text(lib, kEditNumbers), kNumbersWidth);
  show(now);
}

void ShirtNumbersView::holders(std::map<uint16_t, Holder> holders, uint32_t now) {
  holders_ = std::move(holders);
  show(now);
}

bool ShirtNumbersView::move(ui::Step step, uint32_t now) {
  const size_t column = focus_ % kColumns, last = total() - 1;
  size_t to = focus_;
  switch (step.direction) {
    case ui::Direction::up: if (focus_ >= kColumns) to -= kColumns; break;
    case ui::Direction::down: if (focus_ / kColumns < last / kColumns) to = std::min(focus_ + kColumns, last); break;
    // From an edge to the other one; the hundredth stands alone in its row, and what is beside it is in the row above.
    case ui::Direction::left: if (column > 0) --to; else if (step.fresh) to = focus_ + 2 <= last ? focus_ + 2 : focus_ - 1; break;
    case ui::Direction::right: if (column + 1 < kColumns && focus_ < last) ++to; else if (step.fresh) to = focus_ - 2; break;
  }
  if (to == focus_) return false;
  focus_ = to;
  show(now);
  return true;
}

void ShirtNumbersView::turn(int pages, uint32_t now) {
  page_ = size_t(int(page_) + pages + int(kPages)) % kPages;
  focus_ = std::min(focus_, total() - 1);
  show(now);
}

void ShirtNumbersView::pick(uint16_t number, uint32_t now) {
  picked_ = number;
  show(now);
}

void ShirtNumbersView::show(uint32_t now) {
  const size_t row = focus_ / kColumns, rows = (total() + kColumns - 1) / kColumns;
  first_ = std::min({std::max(first_, row + 1 < kRows ? 0 : row + 1 - kRows), row, rows - kRows});
  ui::page_switch(scene_, kHead, kNumbersWidth, page_ + 1, kPages);
  ui::choice_plates(scene_, kPage, int(kRows * kColumns), int(kColumns), "choice_", first_ * kColumns);
  for (size_t i = 0; i < kRows * kColumns; ++i) {
    const std::string c = kPage + "/choice_" + std::to_string(i);
    const size_t at = first_ * kColumns + i;
    scene_.part(c).visible = at < total();
    if (at >= total()) continue;
    const auto number = uint16_t(page_ * kOnPage + at + 1);
    const auto holder = holders_.find(number);
    const bool here = at == focus_;
    scene_.part(c).label = holder != holders_.end() ? "player_on" : "player_off";
    scene_.part(c + "/lockIcon").visible = false;
    scene_.part(c).alpha = number == picked_ ? std::optional(ui::kUnavailable) : std::nullopt;
    ui::look(scene_, c + "/plate", here, now);
    scene_.part(c + "/uniformNumber").text = std::to_string(number);
    for (const char* words : {"/uniformNumber", "/playerName", "/hyphen"}) scene_.part(c + words).text_colour = ui::look_colour(here);
    if (holder == holders_.end()) continue;
    position_icon(scene_, c + "/iconPosition", holder->second.position);
    scene_.part(c + "/playerName").text = holder->second.name;
  }
  ui::scroll_bar(scene_, kPage + "/scroll", rows, kRows, first_);
}

PlayerStatusView::PlayerStatusView(ui::Library& lib, Kind kind, std::vector<Row> rows)
    : kind_(kind), rows_(std::move(rows)), scene_((lib.open("common/menu/parts/cmnIconAbsenceLarge.bin"), lib.open(lib.language() + "/menu/parts/cmnIconPositionGmPlanPitch.bin"),
                                                   with(lib, "general/playerState")), "playerState") {
  ui::headline(scene_, kHead, text(lib, kStatusTitles[size_t(kind)]), kNumbersWidth);
  ui::page_switch(scene_, kHead, kNumbersWidth, size_t(kind) + 1, kPages);
  if (rows_.empty()) scene_.part(kPage + "/emptyMessage/text_infoEmpty").text = text(lib, kStatusEmpty[size_t(kind)]);
  show();
}

void PlayerStatusView::roll(int rows) {
  const int last = int((rows_.size() + 1) / 2) - int(kStatusRows);
  first_ = size_t(std::clamp(int(first_) + rows, 0, std::max(last, 0)));
  show();
}

void PlayerStatusView::show() {
  const size_t lines = (rows_.size() + 1) / 2;
  scene_.part(kPage).label = rows_.empty() ? "numLines_empty" : "numLines_" + std::to_string(std::min(lines, kStatusRows));
  if (rows_.empty()) return;
  for (size_t i = 0; i < 2 * kStatusRows; ++i) {
    const std::string c = kPage + "/choice_set/choice_" + std::to_string(i);
    const size_t at = 2 * first_ + i;
    scene_.part(c).visible = at < rows_.size();
    if (at >= rows_.size()) continue;
    const Row& r = rows_[at];
    scene_.part(c).label = kStatusLabels[size_t(kind_)];
    scene_.part(c + "/playerImage").file = r.picture;
    scene_.part(c + "/playerName").text = r.name;
    position_icon(scene_, c + "/IconPositionGmPlanPitch", r.position);
    scene_.part(c + "/IconPositionGmPlanPitch/overall").text = std::to_string(r.rating);
    scene_.part(c + kStatusWords[size_t(kind_)]).text = r.words;
    if (kind_ == Kind::absent) scene_.part(c + "/iconAbsenceL/main").label = "injury";
    if (kind_ != Kind::movements) continue;
    scene_.part(c + "/iconNegotiationL").visible = r.arrow != Arrow::none;
    scene_.part(c + "/iconNegotiationL").label = r.arrow == Arrow::in ? "nagotiationIcon_in" : "nagotiationIcon_out";
  }
  ui::scroll_bar(scene_, kPage + "/scroll", lines, kStatusRows, first_);
}

PlayerResultsView::PlayerResultsView(ui::Library& lib, std::vector<Page> pages)
    : pages_(std::move(pages)), scene_([&]() -> ui::Library& {
        for (const char* icon : {"NumMatches", "NumGoal", "NumAssist", "AverageRating"}) lib.open("common/menu/parts/cmnIcon" + std::string(icon) + ".bin");
        return with(lib, "general/playerRecord");
      }(), "playerRecord") {
  scene_.part(kPage + "/listHeader").label = "scene_offlineMyTeam";
  scene_.part(kPage + "/listHeader/title_yellowCard").label = "penaltyCard_y1";
  scene_.part(kPage + "/listHeader/title_redCard").label = "penaltyCard_r1";
  show();
}

void PlayerResultsView::turn(int pages) {
  if (pages_.size() < 2) return;
  page_ = size_t(int(page_) + pages + int(pages_.size())) % pages_.size();
  show();
}

void PlayerResultsView::roll(int rows) {
  first_ = size_t(std::clamp(int(first_) + rows, 0, std::max(int(pages_[page_].rows.size()) - int(kResultRows), 0)));
  show();
}

void PlayerResultsView::show() {
  const Page& page = pages_[page_];
  ui::headline(scene_, kHead, page.title, kResultsWidth);
  if (pages_.size() > 1) ui::page_switch(scene_, kHead, kResultsWidth, page_ + 1, pages_.size());
  ui::choice_plates(scene_, kPage, int(kResultRows), 1, "choice_", first_);
  static constexpr std::array kValues{"num_games", "num_goals", "num_assist", "num_rating", "num_yellowCard", "num_redCard"};
  for (size_t i = 0; i < kResultRows; ++i) {
    const std::string c = kPage + "/choice_" + std::to_string(i);
    scene_.part(c).visible = first_ + i < page.rows.size();
    if (first_ + i >= page.rows.size()) continue;
    const Row& r = page.rows[first_ + i];
    scene_.part(c).label = "scene_offlineMyTeam";
    scene_.part(c + "/iconUserHighlight").visible = false;
    position_icon(scene_, c + "/iconPosition", r.position);
    scene_.part(c + "/playerName").text = r.name;
    for (size_t v = 0; v < kValues.size(); ++v) scene_.part(c + "/" + kValues[v]).text = r.values[v];
  }
  ui::scroll_bar(scene_, kPage + "/scroll", page.rows.size(), kResultRows, first_);
}

ClubPerformanceView::ClubPerformanceView(ui::Library& lib, uint32_t now) : scene_(with(lib, "mode/editSettingList"), "editSettingList") {
  const std::string info = "main/window/info", box = info + "/helpBox/helpBox/main";
  ui::headline(scene_, kHead, text(lib, kPerformance[3].text), kHalfWidth);
  ui::headline(scene_, info + "/helpBox/headline_helpBox", text(lib, kOutline), kHalfWidth);
  scene_.part("fullHDChecker").visible = false;
  scene_.part(info).label = "info_helpBox";
  scene_.part("main/window/okGroup").visible = false;
  // The box as on the pages of the player search (player_search_view.cpp).
  scene_.part(box + "/plate").widen = kHalfWidth / 1142;
  scene_.part(box + "/plate").stretch = 765.0f / 225;
  scene_.part(box + "/text").widen = (kHalfWidth - 72.5f) / 1070;
  scene_.part(box + "/text").move.second = 22;
  scene_.part(box + "/text").text = text(lib, kPerformanceHelp);
  for (size_t i = 0; i < kMenuPlaces; ++i) {
    const std::string c = kMenu + "/c_menu_" + std::to_string(i);
    scene_.part(c).visible = i < std::size(kPerformance);
    if (i >= std::size(kPerformance)) continue;
    const auto& [words, heading] = kPerformance[i];
    scene_.part(c).label = heading ? "c_subHeader" : "c_text";
    scene_.part(c + (heading ? "/listHeader/listHeader" : "/setName")).text = text(lib, words);
    scene_.part(c + "/plate/plate_slice_/plate_slice_4").label = i % 2 ? "color_1" : "color_0";
    if (!heading && i >= kFirstEntry + kOpenEntries) scene_.part(c).alpha = ui::kUnavailable;
  }
  show(now);
}

bool ClubPerformanceView::move(ui::Step step, uint32_t now) {
  if (!at_.move(step, kOpenEntries, kOpenEntries)) return false;
  show(now);
  return true;
}

void ClubPerformanceView::show(uint32_t now) {
  for (size_t i = 0; i < kOpenEntries; ++i) {
    const std::string c = kMenu + "/c_menu_" + std::to_string(kFirstEntry + i);
    ui::look(scene_, c + "/plate", i == at_.focus, now);
    scene_.part(c + "/setName").text_colour = ui::look_colour(i == at_.focus);
  }
}

}  // namespace pes::screens
