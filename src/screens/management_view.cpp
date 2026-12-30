#include "screens/management_view.h"

#include <algorithm>
#include <initializer_list>
#include <optional>
#include <stdexcept>
#include <utility>

#include "screens/emblems.h"
#include "screens/player_parts.h"

namespace pes::screens {
namespace {

constexpr uint32_t kGlories = 4915263, kTitle = 42074198, kWon = 42139686, kSeason = 1638418, kNothing = 13500685;
constexpr uint32_t kFavourites = 4915277, kCareer = 42008607;
constexpr int kNameFont = 21;   // set by the page (0x140B91040)
constexpr size_t kTitlePlaces = 5, kSquadPlaces = 10, kDiaryPlaces = 3;   // of the layouts
constexpr float kLeftWidth = 1134, kRightWidth = 558, kPageWidth = 1422, kTitleEmblem = 114, kRowEmblem = 39;
const std::string kGroup = "main/window/groupPast", kInfo = "main/window/groupInfo", kSquad = "main/window/p_player";

ui::Library& with(ui::Library& lib, const char* package) {
  lib.open("common/menu/general/" + std::string(package) + ".bin");
  return lib;
}
ui::Library& icons(ui::Library& lib) {   // of the positions
  lib.open(lib.language() + "/menu/system/cmnIcon.bin");
  return lib;
}
std::string text(ui::Library& lib, uint32_t n) { return std::string(lib.text(n).value_or("")); }

// A stadium at night, over the whole screen.
ui::Draw backdrop(ui::Library& lib) {
  lib.open("common/menu/general/playerHallOfFame_tex/playerHallOfFame_tex.bin");
  const auto plate = lib.plate(*lib.layout("playerHallOfFame")->package, "playerHallOfFame_tex");
  if (!plate) throw std::runtime_error("no picture playerHallOfFame_tex");
  ui::Draw d;
  d.node = "backdrop";
  d.image = plate->image;
  const auto at = [&](float x, float y) { return ui::Vertex{x * 1919.82f, y * 1079.98f, x ? plate->u1 : plate->u0, y ? plate->v1 : plate->v0, {255, 255, 255, 255}}; };
  d.vertices = {at(0, 0), at(1, 0), at(0, 1), at(0, 1), at(1, 0), at(1, 1)};
  return d;
}

}  // namespace

TitlesView::TitlesView(ui::Library& lib, std::vector<Row> rows, uint32_t now) : lib_(with(lib, "titleCollection")), rows_(std::move(rows)), scene_(lib, "titleCollection") {
  ui::headline(scene_, "main/window/headline_left", text(lib, kGlories), kLeftWidth);
  scene_.part(kGroup + "/listHeader_0").text = text(lib, kTitle);
  scene_.part(kGroup + "/listHeader_1").text = text(lib, kWon);
  scene_.part(kInfo + "/season_item").text = text(lib, kSeason);
  for (size_t i = 0; i < kTitlePlaces; ++i) scene_.part(kGroup + "/c_plate_" + std::to_string(i) + "/newIcon").visible = false;   // the marks of what is new: UI-P11
  show(now);
}

bool TitlesView::move(ui::Step step, uint32_t now) {
  if (!at_.move(step, rows_.size(), kTitlePlaces)) return false;
  show(now);
  return true;
}

void TitlesView::show(uint32_t now) {
  const bool none = rows_.empty();
  ui::choice_plates(scene_, kGroup, int(kTitlePlaces), 1, "c_plate_", at_.first, "plate_1");
  for (size_t i = 0; i < kTitlePlaces; ++i) {
    const std::string c = kGroup + "/c_plate_" + std::to_string(i);
    const size_t row = at_.first + i;
    const bool there = none ? i == 0 : row < rows_.size(), here = there && row == at_.focus;
    scene_.part(c).visible = there;
    ui::look(scene_, c + "/plate_1", here, now);
    if (!there) continue;
    scene_.part(c + "/item_compeName").text = none ? text(lib_, kNothing) : rows_[row].competition.name;
    scene_.part(c + "/value").text = none ? "" : rows_[row].count;
    for (const char* words : {"/item_compeName", "/value"}) scene_.part(c + words).text_colour = ui::look_colour(here);
    scene_.part(c + "/emblemCompe").visible = !none;
    if (!none) scene_.part(c + "/emblemCompe").file = competition_emblem(lib_, rows_[row].competition.competition, kTitleEmblem, Ground::light);
  }
  ui::scroll_bar(scene_, kGroup + "/scroll", rows_.size(), kTitlePlaces, at_.first);
  scene_.part("main/window/headline_right").visible = !none;
  scene_.part(kInfo).visible = !none;
  if (none) return;
  const Row& r = rows_[at_.focus];
  ui::headline(scene_, "main/window/headline_right", r.competition.name, kRightWidth);
  for (size_t i = 0; i < TitlesView::kSeasons; ++i)
    scene_.part(kInfo + "/seasons/d_info_" + std::to_string(i) + "/winningSeason_value").text = i < r.seasons.size() ? r.seasons[i] : "";
  ui::Part& more = scene_.part(kInfo + "/seasons/other");
  more.visible = !r.more.empty();
  more.text = r.more;
}

SeasonView::SeasonView(ui::Library& lib) : lib_(with(lib, "teamRecord")), scene_(icons(lib), "teamRecord") {
  ui::choice_plates(scene_, "main/window/p_result", int(kResults), 1, "c_result_");
}

void SeasonView::season(Season s, size_t number, size_t of) {
  season_ = std::move(s);
  at_ = {};
  ui::headline(scene_, "main/window/headline", season_.name, kPageWidth);
  if (of > 1) ui::page_switch(scene_, "main/window/headline", kPageWidth, number + 1, of);
  scene_.part("main/window/p_team/emblem").file = team_emblem(lib_, season_.emblem, kRowEmblem, Ground::light);
  scene_.part("main/window/p_team/teamName").text = season_.club;
  scene_.part("main/window/p_team/belongingPeriod").text = season_.seasons;
  for (size_t i = 0; i < kResults; ++i) {
    const std::string c = "main/window/p_result/c_result_" + std::to_string(i);
    const Result r = i < season_.results.size() ? season_.results[i] : Result{};
    scene_.part(c + "/emblemCompe").file = competition_emblem(lib_, r.competition.competition, kRowEmblem, Ground::light);
    scene_.part(c + "/compeName").text = r.competition.name;
    scene_.part(c + "/compeResult").text = r.words;
  }
  show();
}

bool SeasonView::move(ui::Step step) {   // the list has no focus of its own: it is turned row by row
  const size_t last = season_.players.size() > kSquadPlaces ? season_.players.size() - kSquadPlaces : 0;
  if (step.direction == ui::Direction::down ? at_.first >= last : step.direction != ui::Direction::up || at_.first == 0) return false;
  at_.first += step.direction == ui::Direction::down ? 1 : size_t(-1);
  show();
  return true;
}

void SeasonView::show() {
  ui::choice_plates(scene_, kSquad, int(kSquadPlaces), 1, "c_player_", at_.first);
  for (size_t i = 0; i < kSquadPlaces; ++i) {
    const std::string c = kSquad + "/c_player_" + std::to_string(i);
    const size_t row = at_.first + i;
    const bool there = row < season_.players.size();
    position_icon(scene_, c + "/iconPosition", there ? std::optional(season_.players[row].position) : std::nullopt);
    scene_.part(c + "/playerName").text = there ? season_.players[row].name : "";
    scene_.part(c + "/playerTopic").text = there ? season_.players[row].words : "";
  }
  ui::scroll_bar(scene_, kSquad + "/scroll", season_.players.size(), kSquadPlaces, at_.first);
}

FavouritePlayerView::FavouritePlayerView(ui::Library& lib) : backdrop_(backdrop(with(lib, "playerHallOfFame"))), header_(ui::header(lib)), scene_(lib, "playerHallOfFame") {
  scene_.part("main/window/headline/header").text = text(lib, kFavourites);
  scene_.part("main/window/pageGroup/page/listHeader_history").text = text(lib, kCareer);
  scene_.part("main/window/playerInfo/nickName").text = "";
}

void FavouritePlayerView::player(Player p, size_t number, size_t of) {
  player_ = std::move(p);
  at_ = {};
  scene_.part("main/window/headline/lRSwitch").visible = of > 1;
  if (of > 1) ui::page_buttons(scene_, "main/window/headline/lRSwitch", number + 1, of);
  scene_.part("main/window/playerInfo/playerName").font = kNameFont;
  scene_.part("main/window/playerInfo/playerName").text = player_.name;
  const std::string numbers = "main/window/playerInfo/numbers";
  const std::string digits = std::to_string(player_.number);
  scene_.part(numbers).visible = player_.number > 0;
  if (player_.number > 0) {
    scene_.part(numbers).label = digits.size() == 1 ? "digit_001" : digits.size() == 2 ? "digit_010" : "digit_100";
    const std::array places{"/d_number_001", "/d_number_010", "/d_number_100"};
    for (size_t i = 0; i < std::min(digits.size(), places.size()); ++i) scene_.part(numbers + places[i]).label = std::string("number_") + digits[digits.size() - 1 - i];
  }
  show();
}

ui::DrawList FavouritePlayerView::draw(uint32_t now, ui::SceneReport* report) const {
  ui::DrawList out{backdrop_};
  for (const ui::Scene* s : {&header_, &scene_})
    for (ui::Draw& d : s->draw(s == &header_ ? now + 1000 : now, report)) out.push_back(std::move(d));
  return out;
}

bool FavouritePlayerView::move(ui::Step step) {
  const size_t last = player_.lines.size() > kDiaryPlaces ? player_.lines.size() - kDiaryPlaces : 0;
  if (step.direction == ui::Direction::down ? at_.first >= last : step.direction != ui::Direction::up || at_.first == 0) return false;
  at_.first += step.direction == ui::Direction::down ? 1 : size_t(-1);
  show();
  return true;
}

void FavouritePlayerView::show() {
  const std::string page = "main/window/pageGroup/page";
  ui::choice_plates(scene_, page, int(kDiaryPlaces), 1, "choice_", at_.first);
  for (size_t i = 0; i < kDiaryPlaces; ++i) {
    const std::string c = page + "/choice_" + std::to_string(i);
    const size_t row = at_.first + i;
    scene_.part(c).visible = row < player_.lines.size();
    if (row >= player_.lines.size()) continue;
    scene_.part(c + "/history_item").text = player_.lines[row].when;
    scene_.part(c + "/history_value").text = player_.lines[row].what;
  }
  ui::scroll_bar(scene_, page + "/scroll", player_.lines.size(), kDiaryPlaces, at_.first);
}

}  // namespace pes::screens
