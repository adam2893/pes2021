#include "screens/competition_lists.h"

#include <algorithm>
#include <utility>

#include "screens/emblems.h"
#include "ui/shared_parts.h"

namespace pes::screens {
namespace {

constexpr size_t kCategoryPlaces = 8, kCompetitionPlaces = 5, kTeamPlaces = 34;                       // of the layouts
constexpr float kLeftWidth = 558, kRightWidth = 1134, kListEmblem = 141, kRowEmblem = 114, kTeamEmblem = 39;
constexpr uint32_t kCategories = 33357995, kCompetitions = 33357882, kLeague = 1638907, kTeamsUnknown = 18153722;   // texts of the game
const std::string kLeft = "main/window/listSelect", kRight = "main/window/listInfo";

ui::Library& with(ui::Library& lib, const char* package) {
  lib.open("common/menu/general/" + std::string(package) + ".bin");
  return lib;
}

std::string text(ui::Library& lib, uint32_t n) { return std::string(lib.text(n).value_or("")); }

// The original's names of its pictures, its spelling included (0x1426770C0).
const char* category_picture(int category) {
  static constexpr std::pair<int, const char*> pictures[] = {
      {26, "event"}, {8, "belgium"}, {12, "denmark"}, {2, "england"}, {3, "france"}, {5, "itray"}, {7, "netherlands"}, {6, "portugal"}, {9, "russia"}, {15, "scotland"},
      {4, "spain"}, {10, "swissConfederation"}, {27, "turkey"}, {22, "PEU"}, {17, "algentina"}, {16, "brazil"}, {18, "chile"}, {19, "colombia"}, {23, "PLA"}, {21, "china"},
      {24, "PAS"}, {25, "interNational"}, {28, "thailand"}};
  for (const auto& [c, name] : pictures) if (c == category) return name;
  return "interClub";
}

void show_text(ui::Scene& s, const std::string& part, const std::string& words, bool here) {
  s.part(part).text = words;
  s.part(part).text_colour = here ? std::optional(ui::kFocusedText) : std::nullopt;
}

}  // namespace

CategoryListView::CategoryListView(ui::Library& lib, std::vector<Row> rows, uint32_t now, size_t focus)
    : lib_(with(lib, "compeCategorySelect")), rows_(std::move(rows)), scene_(lib, "compeCategorySelect") {
  ui::headline(scene_, kLeft + "/headline", text(lib, kCategories), kLeftWidth);
  ui::headline(scene_, kRight + "/headline", text(lib, kCompetitions), kRightWidth);
  scene_.part(kLeft + "/plate").label = "numChoices_" + std::to_string(std::clamp<size_t>(rows_.size(), 1, kCategoryPlaces));
  ui::choice_plates(scene_, kLeft + "/p_select", int(kCategoryPlaces), 1, "c_select_");
  at_.focus = rows_.empty() ? 0 : std::min(focus, rows_.size() - 1);
  at_.show(kCategoryPlaces);
  competitions({});
  show(now);
}

void CategoryListView::show(uint32_t now) {
  for (size_t i = 0; i < kCategoryPlaces; ++i) {
    const std::string c = kLeft + "/p_select/c_select_" + std::to_string(i);
    const size_t row = at_.first + i;
    const bool there = row < rows_.size(), here = there && row == at_.focus;
    scene_.part(c).visible = there;
    ui::choice_plate(scene_, c, here, now);
    if (!there) continue;
    scene_.part(c + "/loaderTex").picture = std::string("compeCategory-") + category_picture(rows_[row].category);
    show_text(scene_, c + "/text", rows_[row].name, here);
  }
  ui::scroll_bar(scene_, kLeft + "/p_select/scroll", rows_.size(), kCategoryPlaces, at_.first);
}

bool CategoryListView::move(ui::Step step, uint32_t now) {
  if (!at_.move(step, rows_.size(), kCategoryPlaces)) return false;
  show(now);
  return true;
}

void CategoryListView::competitions(const std::vector<CompetitionName>& list) {
  for (size_t i = 0; i < kMostCompetitions; ++i) {
    const std::string c = kRight + "/p_compe/c_compe_" + std::to_string(i);
    scene_.part(c).visible = i < list.size();
    if (i >= list.size()) continue;
    scene_.part(c + "/emblemCompe").file = competition_emblem(lib_, list[i].competition, kListEmblem);
    scene_.part(c + "/compeName").text = list[i].name;
  }
}

CompetitionListView::CompetitionListView(ui::Library& lib, std::vector<CompetitionName> rows, uint32_t now)
    : lib_(with(lib, "compeSelect")), rows_(std::move(rows)), scene_(lib, "compeSelect") {
  ui::headline(scene_, kLeft + "/headline_left", text(lib, heads_.left), kLeftWidth);
  scene_.part(kLeft + "/plate").label = "numChoices_" + std::to_string(std::clamp<size_t>(rows_.size(), 1, kCompetitionPlaces));
  ui::choice_plates(scene_, kLeft + "/p_listEmblem", int(kCompetitionPlaces), 1, "emblemList_");
  // The box (1142 x 225, its text 1070 wide) as large as its place in the layout, 1134 x 766. Its own script sets the text's place, which we do not read: the
  // margins are those of the same box on the page of a scout's order (36 and 22; not compared here, UI-P15).
  const std::string box = kRight + "/helpBox/helpBox/main";
  scene_.part(box + "/plate").widen = 1134.0f / 1142;
  scene_.part(box + "/plate").stretch = 765.5f / 225;
  ui::Part& help = scene_.part(box + "/text");
  help.text = text(lib, kTeamsUnknown);
  help.widen = (1134.0f - 72) / 1070;
  help.move.second = 22;
  teams({});
  show(now);
}

void CompetitionListView::show(uint32_t now) {
  for (size_t i = 0; i < kCompetitionPlaces; ++i) {
    const std::string c = kLeft + "/p_listEmblem/emblemList_" + std::to_string(i);
    const size_t row = at_.first + i;
    const bool there = row < rows_.size(), here = there && row == at_.focus;
    scene_.part(c).visible = there;
    ui::choice_plate(scene_, c, here, now);
    if (!there) continue;
    scene_.part(c + "/emblemCompe").file = competition_emblem(lib_, rows_[row].competition, kRowEmblem, Ground::light);
    show_text(scene_, c + "/listName", rows_[row].name, here);
  }
  ui::scroll_bar(scene_, kLeft + "/p_listEmblem/scroll", rows_.size(), kCompetitionPlaces, at_.first);
}

bool CompetitionListView::move(ui::Step step, uint32_t now) {
  if (!at_.move(step, rows_.size(), kCompetitionPlaces)) return false;
  show(now);
  return true;
}

void CompetitionListView::league(const LeagueInfo& info) {   // 0x140B3BB50
  const std::string at = kRight + "/pageGroup_1/p_leagueInfo/leagueInfo/";
  scene_.part(kRight).label = "switch_leagueInfo";
  scene_.part(kRight + "/pageGroup_1/p_leagueInfo").label = "leagueInfoHelp_off";
  ui::headline(scene_, kLeft + "/headline_left", text(lib_, kLeague), kLeftWidth);
  ui::headline(scene_, kRight + "/headline_right", text(lib_, kLeagueInfoTitle), kRightWidth);
  scene_.part(kRight + "/headline_right/lr").visible = false;
  for (size_t i = 0; i < kLeagueInfoCups; ++i) {
    ui::Part& cup = scene_.part(at + "emblemCompe_" + std::to_string(i));
    cup.visible = i < info.cups.size();
    if (cup.visible) cup.file = competition_emblem(lib_, info.cups[i], kListEmblem);
  }
  scene_.part(at + "updown_value").text = text(lib_, info.divisions ? kPromotionOn : kPromotionOff);
  const char* kDivisions[] = {"upperLeague_value", "lowerLeague_value"};
  for (size_t i = 0; i < 2; ++i) {
    ui::Part& name = scene_.part(at + kDivisions[i]);
    name.visible = info.divisions.has_value();
    if (info.divisions) name.text = (*info.divisions)[i].name;
  }
}

void CompetitionListView::heads(Heads heads) {
  heads_ = heads;
  ui::headline(scene_, kLeft + "/headline_left", text(lib_, heads_.left), kLeftWidth);
  ui::headline(scene_, kRight + "/headline_right", text(lib_, heads_.right), kRightWidth);
  scene_.part(kRight + "/headline_right/lr").visible = false;
}

void CompetitionListView::cup(const Cup& rules) {
  constexpr uint32_t kDrawSize = 1638993, kGroupStage = 1638591, kFormat = 1638994, kFinal = 60948509, kThirdPlace = 1638433, kSingle = 4915237, kTwoLegs = 4915235;
  const std::string at = kRight + "/pageGroup_2/p_cupInfo/";
  scene_.part(kRight).label = "switch_cupInfo";
  const auto line = [&](const char* name, uint32_t title, std::string value) {
    scene_.part(at + name + "_item").text = text(lib_, title);
    scene_.part(at + name + "_value").text = std::move(value);
  };
  const auto legs = [this](bool two) { return text(lib_, two ? kTwoLegs : kSingle); };
  const auto on = [this](bool is) { return text(lib_, is ? kPromotionOn : kPromotionOff); };
  line("numTeams", kDrawSize, std::to_string(rules.teams));
  line("groupStage", kGroupStage, on(rules.groups));
  line("competitionFormat", kFormat, legs(rules.two_legs));
  line("final", kFinal, legs(rules.final_two_legs));
  line("third", kThirdPlace, on(rules.third_place));
}

void CompetitionListView::told(std::string text) {
  scene_.part(kRight).label = "switch_regulation";
  scene_.part(kRight + "/helpBox/helpBox/main/text").text = std::move(text);
}

void CompetitionListView::teams(std::vector<Team> list) {
  teams_ = std::move(list);
  page_ = 0;
  show_teams();
}

bool CompetitionListView::turn(int by) {
  const size_t pages = (teams_.size() + kTeamPlaces - 1) / kTeamPlaces;
  if (by < 0 ? page_ == 0 : by == 0 || page_ + 1 >= pages) return false;
  page_ += by < 0 ? size_t(-1) : 1;
  show_teams();
  return true;
}

void CompetitionListView::show_teams() {
  const std::string head = kRight + "/headline_right", list = kRight + "/pageGroup_0/page/playerList/c_player_";
  scene_.part(kRight).label = teams_.empty() ? "switch_regulation" : "switch_team";
  ui::headline(scene_, head, text(lib_, heads_.right), kRightWidth);
  const size_t pages = (teams_.size() + kTeamPlaces - 1) / kTeamPlaces;
  scene_.part(head + "/lr").visible = pages > 1;
  if (pages > 1) ui::page_switch(scene_, head, kRightWidth, page_ + 1, pages);
  for (size_t i = 0; i < kTeamPlaces; ++i) {
    const size_t at = page_ * kTeamPlaces + i;
    const std::string c = list + std::to_string(i);
    scene_.part(c).visible = at < teams_.size();
    if (at >= teams_.size()) continue;
    scene_.part(c + "/emblem").file = team_emblem(lib_, teams_[at].emblem, kTeamEmblem);
    scene_.part(c + "/playerName").text = teams_[at].name;
  }
}

}  // namespace pes::screens
