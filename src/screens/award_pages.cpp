#include "screens/award_pages.h"

#include <algorithm>
#include <utility>

#include "screens/emblems.h"
#include "screens/player_parts.h"
#include "ui/shared_parts.h"

namespace pes::screens {
namespace {

constexpr float kWide = 1710, kMiddle = 1422, kNarrow = 846;   // the windows
const std::string kWindow = "main/window", kPage = kWindow + "/page";
constexpr uint32_t kNobody = 7078052, kTitles = 39321602;      // texts of the game: "-", "Individual Titles"; the names of the fields stand in the layouts

ui::Library& with(ui::Library& lib, const std::string& package) {
  lib.open("common/menu/" + package + ".bin");
  lib.open(lib.language() + "/menu/system/cmnIcon.bin");
  return lib;
}
std::string text(ui::Library& lib, uint32_t number) { return std::string(lib.text(number).value_or("")); }

// The parts of one winner: his team's emblem, his name and his club.
void winner(ui::Library& lib, ui::Scene& s, const std::string& emblem, const std::string& name, const std::string& club, const std::optional<AwardWinner>& w) {
  s.part(emblem).visible = w.has_value();
  const ui::Box b = s.boxes(0).at(emblem);
  if (w) s.part(emblem).file = team_emblem(lib, w->team, b.x1 - b.x0, Ground::light);
  s.part(name).text = w ? w->name : text(lib, kNobody);
  s.part(club).text = w ? w->club : text(lib, kNobody);
}

}  // namespace

CompetitionTitlesView::CompetitionTitlesView(ui::Library& lib, const std::array<Title, 4>& titles) : scene_(with(lib, "general/personalTitle"), "personalTitle") {
  ui::headline(scene_, kWindow + "/headline", text(lib, kTitles), kWide, true);
  for (size_t i = 0; i < titles.size(); ++i) {
    const std::string p = kWindow + "/playerInfo_" + std::to_string(i);
    scene_.part(p + "/item").text = titles[i].what;
    scene_.part(p + "/iconPosition").visible = false;
    winner(lib, scene_, p + "/emblem", p + "/playerName", p + "/playerTeam", titles[i].winner);
  }
}

BestElevenView::BestElevenView(ui::Library& lib, std::string title, const Eleven& eleven) : scene_(with(lib, "general/bestEleven"), "bestEleven") {
  ui::headline(scene_, kWindow + "/headline", std::move(title), kWide, true);
  constexpr std::array<int, 11> kPlace{0, 3, 1, 2, 4, 6, 5, 8, 7, 9, 10};   // the part of the layout for each (0x1434ADDB0)
  for (size_t i = 0; i < eleven.size(); ++i) {
    const std::string c = kPage + "/choice_" + std::to_string(kPlace[i]);
    winner(lib, scene_, c + "/emblem", c + "/text_0", c + "/text_1", eleven[i]);
  }
}

PlayersOfYearView::PlayersOfYearView(ui::Library& lib, std::string title, const std::array<std::optional<Place>, 3>& places)
    : scene_(with(lib, "general/awardPlayer"), "awardPlayer") {
  ui::headline(scene_, kWindow + "/headline", std::move(title), kMiddle);
  for (size_t i = 0; i < places.size(); ++i) {
    const std::string c = kPage + "/c_rankPlayerInfo_" + std::to_string(i);
    scene_.part(c).visible = places[i].has_value();
    if (!places[i]) continue;
    const Place& p = *places[i];
    scene_.part(c + "/Ranking").text = p.place;
    scene_.part(c + "/rankPlayerName").text = p.name;
    position_icon(scene_, c + "/iconPosition", p.position);
    scene_.part(c + "/rankPlayerTeam").text = p.club;
    if (i > 0) continue;   // the first alone has a picture and a country
    scene_.part(c + "/playerTex").file = p.picture;
    scene_.part(c + "/rankPlayerNationality").text = p.country;
  }
}

ManagerOfYearView::ManagerOfYearView(ui::Library& lib, std::string title, const Manager& m, const std::string& club, const std::string& nation)
    : scene_(with(lib, "general/awardCoach"), "awardCoach") {
  ui::headline(scene_, kWindow + "/headline", std::move(title), kMiddle);
  manager_portrait(scene_, kPage, m);
  for (const auto& [part, value] : {std::pair{"ManagerName", &m.name}, {"nationality", &m.country_name}, {"clubTeam", &club}, {"NationalTeam", &nation}})
    scene_.part(kPage + "/" + part).text = value->empty() ? text(lib, kNobody) : *value;
}

namespace {
const std::string kRows = kWindow + "/p_menu";
constexpr size_t kPlaces = 17;
std::string at(size_t row) { return kRows + "/c_menu_" + std::to_string(row); }
}  // namespace

NameListView::NameListView(ui::Library& lib, std::string title, std::vector<Row> rows, uint32_t now)
    : rows_(std::move(rows)), scene_(with(lib, "mode/editSettingList"), "editSettingList") {
  scene_.part(kWindow + "/info").label = "info_none";
  scene_.part(kWindow + "/okGroup").visible = false;
  ui::headline(scene_, kWindow + "/headline", std::move(title), kNarrow);
  scene_.part(kRows).label = "setNumChoicesAuto_" + std::to_string(rows_.size());
  for (size_t i = 0; i < kPlaces; ++i) {
    scene_.part(at(i)).visible = i < rows_.size();
    if (i >= rows_.size()) continue;
    scene_.part(at(i)).label = "c_text";
    scene_.part(at(i) + "/setName").text = rows_[i].name;
    scene_.part(at(i) + "/plate/plate_slice_/plate_slice_4").label = i % 2 ? "color_1" : "color_0";
    if (!rows_[i].available) scene_.part(at(i)).alpha = ui::kUnavailable;
  }
  focus_ = size_t(std::find_if(rows_.begin(), rows_.end(), [](const Row& r) { return r.available; }) - rows_.begin());
  show(now);
}

bool NameListView::move(ui::Step step, uint32_t now) {
  const size_t before = focus_;
  ui::ListFocus list{.focus = focus_};
  do {
    if (!list.move(step, rows_.size(), rows_.size())) return false;
  } while (!rows_[list.focus].available && list.focus != before);
  focus_ = list.focus;
  show(now);
  return focus_ != before;
}

void NameListView::show(uint32_t now) {
  for (size_t i = 0; i < rows_.size(); ++i) {
    ui::look(scene_, at(i) + "/plate", i == focus_, now);
    scene_.part(at(i) + "/setName").text_colour = ui::look_colour(i == focus_);
  }
}

}  // namespace pes::screens
