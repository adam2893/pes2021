#include "screens/option_views.h"

#include <algorithm>
#include <string>
#include <utility>

#include "screens/emblems.h"
#include "ui/shared_parts.h"

namespace pes::screens {
namespace {

constexpr float kPageWidth = 1422, kHalfWidth = 846;
const std::string kPage = "main/window/page", kHeadline = "main/window/headline";

ui::Library& opened(ui::Library& lib, const char* package) {
  lib.open("common/menu/" + std::string(package) + ".bin");
  return lib;
}

std::string text(ui::Library& lib, uint32_t number) { return std::string(lib.text(number).value_or("")); }
void show_text(ui::Scene& s, const std::string& part, const std::string& words, bool here) {
  s.part(part).text = words;
  s.part(part).text_colour = ui::look_colour(here);
}
const char* box(bool ticked) { return ticked ? "cmnCheckbox-1" : "cmnCheckbox-0"; }

// The box with an explanation (cmnHelpBox: 1142 x 225, its text 1070 wide) in a room of another size.
void help_box(ui::Scene& s, const std::string& at, std::string words, float width, float height) {
  s.part(at + "/plate").widen = width / 1142;
  s.part(at + "/plate").stretch = height / 225;
  ui::Part& help = s.part(at + "/text");
  help.text = std::move(words);
  help.widen = (width - 72) / 1070;
  help.move.second = 22;
}

}  // namespace

// --- personal presets

namespace { constexpr uint32_t kSelectPreset = 4521993; }

PresetListView::PresetListView(ui::Library& lib, std::vector<std::string> names, size_t ticked, uint32_t now) : focus_(ticked), scene_(opened(lib, "general/personalDataSelect"), "personalDataSelect") {
  ui::headline(scene_, kHeadline, text(lib, kSelectPreset), kPageWidth);
  ui::choice_plates(scene_, kPage, int(kPlaces), 2);
  this->names(std::move(names), ticked, now);
}

void PresetListView::names(std::vector<std::string> names, size_t ticked, uint32_t now) {
  names_ = std::move(names);
  names_.resize(kPlaces);
  ticked_ = ticked;
  show(now);
}

void PresetListView::taken(std::vector<bool> taken, uint32_t now) {
  taken_ = std::move(taken);
  taken_.resize(kPlaces);
  show(now);
}

bool PresetListView::move(ui::Step step, uint32_t now) {
  std::vector<ui::Box> places;
  const auto boxes = scene_.boxes(now);
  for (size_t i = 0; i < kPlaces; ++i) places.push_back(boxes.at(kPage + "/choice_" + std::to_string(i) + "/plate"));
  const auto to = ui::next_choice(places, focus_, step, true);
  if (!to) return false;
  focus_ = *to;
  show(now);
  return true;
}

void PresetListView::show(uint32_t now) {
  for (size_t i = 0; i < kPlaces; ++i) {
    const std::string c = kPage + "/choice_" + std::to_string(i);
    ui::look(scene_, c + "/plate", i == focus_, now);
    scene_.part(c).label = taken_.empty() ? "mainPersonalDataVisible_on" : "mainPersonalDataVisible_off";
    scene_.part(c).alpha = !taken_.empty() && taken_[i] ? std::optional(ui::kUnavailable) : std::nullopt;
    scene_.part(c + "/dataNumber").visible = false;   // filled in other modes only
    show_text(scene_, c + "/dataName", names_[i], i == focus_);
    scene_.part(c + "/checkbox").picture = box(i == ticked_);
  }
}

// --- soundtrack

namespace {
constexpr size_t kTracks = 12;
constexpr uint32_t kTrackTitle = 3276828, kArtist = 3276831, kOnlyTicked = 18350338;
}

TrackListView::TrackListView(ui::Library& lib, std::string title, size_t page, size_t pages, std::vector<Row> rows, uint32_t now) : scene_(opened(lib, "general/playListEditor"), "playListEditor") {
  ui::headline(scene_, kHeadline, std::move(title), kPageWidth);
  ui::page_switch(scene_, kHeadline, kPageWidth, page, pages);
  help_box(scene_, "main/window/helpBox/main", text(lib, kOnlyTicked), kPageWidth, 180);
  scene_.part(kPage + "/listHeader").label = "checkBox_on";
  scene_.part(kPage + "/listHeader/text_0").text = text(lib, kTrackTitle);
  scene_.part(kPage + "/listHeader/text_1").text = text(lib, kArtist);
  this->rows(std::move(rows), now);
}

void TrackListView::rows(std::vector<Row> rows, uint32_t now) {
  rows_ = std::move(rows);
  show(now);
}

void TrackListView::to_first(uint32_t now) {
  at_ = {};
  show(now);
}

bool TrackListView::move(ui::Step step, uint32_t now) {
  if (!at_.move(step, rows_.size(), kTracks)) return false;
  show(now);
  return true;
}

void TrackListView::show(uint32_t now) {
  ui::choice_plates(scene_, kPage, int(kTracks), 1, "choice_", at_.first);
  for (size_t i = 0; i < kTracks; ++i) {
    const std::string c = kPage + "/choice_" + std::to_string(i);
    const size_t row = at_.first + i;
    scene_.part(c).visible = row < rows_.size();
    if (row >= rows_.size()) continue;
    const bool here = row == at_.focus;
    ui::look(scene_, c + "/plate", here, now);
    show_text(scene_, c + "/music", rows_[row].title, here);
    show_text(scene_, c + "/artist", rows_[row].artist, here);
    scene_.part(c + "/checkbox").picture = box(rows_[row].ticked);
  }
  ui::scroll_bar(scene_, kPage + "/scroll", rows_.size(), kTracks, at_.first);
}

// --- record against the computer

namespace { constexpr size_t kRecordPlaces = 17; }

RecordView::RecordView(ui::Library& lib, std::string title, std::vector<Row> rows) : rows_(std::move(rows)), scene_(opened(lib, "mode/comMatchResult"), "comMatchResult") {
  ui::headline(scene_, kHeadline, std::move(title), kPageWidth);
  show();
}

bool RecordView::move(ui::Step step) {
  const size_t last = rows_.size() > kRecordPlaces ? rows_.size() - kRecordPlaces : 0, before = first_;
  if (step.direction == ui::Direction::down && first_ < last) ++first_;
  if (step.direction == ui::Direction::up && first_ > 0) --first_;
  if (first_ == before) return false;
  show();
  return true;
}

void RecordView::show() {
  ui::choice_plates(scene_, kPage, int(kRecordPlaces), 1, "choice_", first_);
  for (size_t i = 0; i < kRecordPlaces; ++i) {
    const std::string c = kPage + "/choice_" + std::to_string(i);
    const size_t row = first_ + i;
    scene_.part(c).visible = row < rows_.size();
    if (row >= rows_.size()) continue;
    show_text(scene_, c + "/item", rows_[row].name, false);
    show_text(scene_, c + "/value", rows_[row].value, false);
  }
  ui::scroll_bar(scene_, kPage + "/scroll", rows_.size(), kRecordPlaces, first_);
}

// --- themes

namespace {
constexpr size_t kThemePlaces = 5;
constexpr uint32_t kThemeTitle = 19661448, kDescription = 1507497, kThemeHelp = 13500740;
constexpr float kEmblem = 113;
const std::string kLeft = "main/window/windowLeft", kRows = kLeft + "/p_left", kRight = "main/window/windowRight";
}

ThemeView::ThemeView(ui::Library& lib, std::vector<Row> rows, size_t ticked, uint32_t now)
    : lib_(lib), rows_(std::move(rows)), ticked_(ticked), at_{ticked}, scene_(opened(lib, "mode/themeSetting"), "themeSetting") {
  ui::headline(scene_, kLeft + "/headline", text(lib, kThemeTitle), kHalfWidth);
  ui::headline(scene_, kRight + "/headline_right", text(lib, kDescription), kHalfWidth);
  help_box(scene_, kRight + "/p_right/helpBox/main", text(lib, kThemeHelp), kHalfWidth, 675);
  show(now);
}

bool ThemeView::move(ui::Step step, uint32_t now) {
  if (!at_.move(step, rows_.size(), kThemePlaces)) return false;
  show(now);
  return true;
}

void ThemeView::tick(size_t row, uint32_t now) {
  ticked_ = row;
  show(now);
}

void ThemeView::show(uint32_t now) {
  at_.show(kThemePlaces);
  ui::choice_plates(scene_, kRows, int(kThemePlaces), 1, "c_left_", at_.first);
  for (size_t i = 0; i < kThemePlaces; ++i) {
    const std::string c = kRows + "/c_left_" + std::to_string(i);
    const size_t row = at_.first + i;
    scene_.part(c).visible = row < rows_.size();
    if (row >= rows_.size()) continue;
    const bool here = row == at_.focus;
    scene_.part(c).label = rows_[row].team ? "c_emblem" : "c_texture";
    if (rows_[row].team) scene_.part(c + "/emblem").file = team_emblem(lib_, *rows_[row].team, kEmblem, Ground::light);
    else scene_.part(c + "/loaderTex").file = "common/render/thumbnail/ui_empty/ui_empty.dds";
    ui::look(scene_, c + "/plate", here, now);
    show_text(scene_, c + "/text", rows_[row].name, here);
    scene_.part(c + "/checkbox").picture = box(row == ticked_);
  }
  ui::scroll_bar(scene_, kRows + "/scroll", rows_.size(), kThemePlaces, at_.first);
}

}  // namespace pes::screens
