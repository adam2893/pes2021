#include "screens/draw_view.h"

#include <stdexcept>
#include <utility>

#include "screens/emblems.h"
#include "screens/long_lists.h"
#include "screens/tournament_view.h"
#include "ui/shared_parts.h"

namespace pes::screens {
namespace {
constexpr uint32_t kNext = 7078028, kOk = 7077913, kTeams = 1901065, kGroupStage = 60948497, kUserSettings = 1638991;   // texts of the game
constexpr float kTableWidth = 1710, kNarrowWidth = 1422, kTableEmblem = 114;
constexpr size_t kColumns = 4, kPeoplePlaces = 32, kGroupSize = 4, kFewestGroups = 2, kMostGroups = 8, kManyGroups = 12;
const std::string kButton = "main/window/p_btn/c_btn";

std::string text(ui::Library& lib, uint32_t n) { return std::string(lib.text(n).value_or("")); }
}  // namespace

DrawView::DrawView(ui::Library& lib, ui::Scene scene, std::vector<Choice> teams, const std::string& button, const std::string& name, const std::string& words, uint32_t now)
    : scene_(std::move(scene)), choices_(std::move(teams)), focus_(choices_.size()) {
  scene_.part(button + "/" + name).text = words;
  choices_.push_back({button, button + "/plate", button + "/" + name, {}});
  show(now);
}

DrawView DrawView::table(ui::Library& lib, const std::vector<Team>& teams, uint32_t now) {
  if (teams.empty() || teams.size() > kTablePlaces) throw std::invalid_argument("table of teams: no places for so many");
  lib.open("common/menu/general/teamTable.bin");
  ui::Scene s(lib, "teamTable");
  ui::headline(s, "main/window/headline", text(lib, kTeams), kTableWidth);
  for (const char* part : {"main/window/plates", "main/window/btnGroup"}) s.part(part).label = "setNumChoices_" + std::to_string(teams.size());
  ui::choice_plates(s, "main/window/p_team", int(kTablePlaces), int(kColumns), "c_team_");
  std::vector<Choice> choices;
  for (size_t i = 0; i < kTablePlaces; ++i) {
    const std::string cell = "main/window/p_team/c_team_" + std::to_string(i), parts = cell + "/parts";
    s.part(cell).visible = i < teams.size();
    if (i >= teams.size()) continue;
    s.part(parts + "/teamEmblem").file = team_emblem(lib, teams[i].emblem, kTableEmblem, Ground::light);
    s.part(parts + "/teamName").text = teams[i].name;
    mark_own(s, parts + "/iconUserHighlight", teams[i].own);
    choices.push_back({cell, cell + "/plate", parts + "/teamName", {parts}});
  }
  return DrawView(lib, std::move(s), std::move(choices), "main/window/btnGroup/p_btn/c_btn", "text", text(lib, kNext), now);
}

DrawView DrawView::tree(ui::Library& lib, const std::vector<Team>& teams, bool third_place, uint32_t now) {
  TournamentView::Contents c;
  for (const Team& t : teams) c.teams.push_back({t.emblem, t.name, t.own});
  c.third_place_match = third_place;
  ui::Scene s = TournamentView(lib, c).take();
  s.part("main/window").label = "btn_on";
  s.part("main/window/p_btn").visible = true;
  std::vector<Choice> choices;
  for (const int place : TournamentView::places(teams.size())) {
    const std::string cell = "main/window/p_team/c_team_" + std::to_string(place);
    choices.push_back({cell, cell + "/plateChoiceAreaCustom", cell + "/teamName", {cell + "/teamName", cell + "/emblem", cell + "/iconUserHighlight"}});
  }
  return DrawView(lib, std::move(s), std::move(choices), kButton, "text", text(lib, kNext), now);
}

DrawView DrawView::groups(ui::Library& lib, const std::vector<Group>& groups, uint32_t now) {
  if (groups.size() != kManyGroups && (groups.size() < kFewestGroups || groups.size() > kMostGroups)) throw std::invalid_argument("groups of a cup: no places for so many");
  lib.open("common/menu/general/groupLeagueTable.bin");
  ui::Scene s(lib, "groupLeagueTable");
  const std::string window = "main/window", size = "numGroups_" + std::to_string(groups.size());
  s.part(window).label = s.part(kButton).label = size;
  s.part(window + "/p_btn").label = "btn_on";
  std::vector<Choice> choices;
  for (size_t g = 0; g < groups.size(); ++g) {
    const std::string page = window + "/p_team_" + std::to_string(g);
    s.part(page).label = size;
    s.part(page + "/groupName").text = groups[g].name;
    ui::choice_plates(s, page, int(kGroupSize), 1, "c_team_");
    for (size_t i = 0; i < kGroupSize; ++i) {
      const std::string cell = page + "/c_team_" + std::to_string(i);
      const Team& t = groups[g].teams.at(i);
      s.part(cell).label = size;
      s.part(cell + "/teamName").text = t.name;
      mark_own(s, cell + "/iconUserHighlight", t.own);
      choices.push_back({cell, cell + "/plate", cell + "/teamName", {cell}});
    }
  }
  const auto boxes = s.boxes(0);
  for (size_t c = 0; c < choices.size(); ++c) {
    const std::string emblem = choices[c].part + "/teamEmblem";
    const ui::Box& b = boxes.at(emblem);
    s.part(emblem).file = team_emblem(lib, groups[c / kGroupSize].teams[c % kGroupSize].emblem, b.x1 - b.x0, Ground::light);
  }
  // The head and the button's text are there twice, for the two widths of the table.
  const ui::Box& plate = boxes.at(kButton + "/plate");
  const float width = plate.x1 - plate.x0;
  const int shown = width > (kTableWidth + kNarrowWidth) / 2 ? 0 : 1;
  ui::headline(s, window + "/headline_" + std::to_string(shown), text(lib, kGroupStage), width, true);
  s.part(window + "/headline_" + std::to_string(1 - shown)).visible = false;
  s.part(kButton + "/text_" + std::to_string(1 - shown)).visible = false;
  return DrawView(lib, std::move(s), std::move(choices), kButton, "text_" + std::to_string(shown), text(lib, kOk), now);
}

DrawView DrawView::people(ui::Library& lib, const std::vector<Team>& people, uint32_t now) {
  if (people.empty() || people.size() > kPeoplePlaces) throw std::invalid_argument("teams of the people: no places for so many");
  lib.open("common/menu/general/userSelect.bin");
  ui::Scene s(lib, "userSelect");
  ui::headline(s, "main/window/headline", text(lib, kUserSettings), kTableWidth);
  for (const char* part : {"main/window/plate_btnOn", "main/window/p_btn"}) s.part(part).label = "setNumChoices_" + std::to_string(people.size());
  ui::choice_plates(s, "main/window/p_team", int(kPeoplePlaces), int(kColumns), "c_team_");
  const ui::Box b = s.boxes(0).at("main/window/p_team/c_team_0/teamEmblem");
  std::vector<Choice> choices;
  for (size_t i = 0; i < kPeoplePlaces; ++i) {
    const std::string cell = "main/window/p_team/c_team_" + std::to_string(i);
    s.part(cell).visible = i < people.size();
    if (i >= people.size()) continue;
    s.part(cell + "/teamEmblem").file = team_emblem(lib, people[i].emblem, b.x1 - b.x0, Ground::light);
    s.part(cell + "/teamName").text = people[i].name;
    choices.push_back({cell, cell + "/plate", cell + "/teamName", {}});
  }
  return DrawView(lib, std::move(s), std::move(choices), "main/window/p_btn/p_btn/c_btn", "text", text(lib, kNext), now);
}

void DrawView::show(uint32_t now) {
  for (size_t i = 0; i < choices_.size(); ++i) {
    const Choice& c = choices_[i];
    ui::look(scene_, c.plate, i == focus_, now);
    scene_.part(c.name).text_colour = ui::look_colour(i == focus_);
    for (const std::string& part : c.fades) scene_.part(part).alpha = picked_ == i ? std::optional(ui::kUnavailable) : std::nullopt;
  }
}

bool DrawView::move(ui::Step step, uint32_t now) {
  const auto parts = scene_.boxes(now);
  std::vector<ui::Box> boxes;
  for (const Choice& c : choices_) boxes.push_back(parts.at(c.part + "/rect"));
  const auto to = ui::next_choice(boxes, focus_, step, true);
  if (!to) return false;
  focus(*to, now);
  return true;
}

void DrawView::focus(size_t choice, uint32_t now) {
  focus_ = choice;
  show(now);
}

void DrawView::pick(std::optional<size_t> team, uint32_t now) {
  picked_ = team;
  show(now);
}

ui::DrawList DrawView::draw(uint32_t now, ui::SceneReport* report, bool covered) const { return covered ? ui::draw_covered(scene_, now, report) : scene_.draw(now, report); }

}  // namespace pes::screens
