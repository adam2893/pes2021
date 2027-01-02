#include "screens/draw_view.h"

#include <stdexcept>
#include <utility>

#include "screens/emblems.h"
#include "screens/long_lists.h"
#include "screens/tournament_view.h"
#include "ui/shared_parts.h"

namespace pes::screens {
namespace {
constexpr uint32_t kNext = 7078028, kTeams = 1901065;   // texts of the game
constexpr float kTableWidth = 1710, kTableEmblem = 114;
constexpr size_t kColumns = 4;
}  // namespace

DrawView::DrawView(ui::Library& lib, ui::Scene scene, std::vector<Choice> teams, const std::string& button, uint32_t now)
    : scene_(std::move(scene)), choices_(std::move(teams)), focus_(choices_.size()) {
  scene_.part(button + "/text").text = std::string(lib.text(kNext).value_or(""));
  choices_.push_back({button, button + "/plate", button + "/text", {}});
  show(now);
}

DrawView DrawView::table(ui::Library& lib, const std::vector<Team>& teams, uint32_t now) {
  if (teams.empty() || teams.size() > kTablePlaces) throw std::invalid_argument("table of teams: no places for so many");
  lib.open("common/menu/general/teamTable.bin");
  ui::Scene s(lib, "teamTable");
  ui::headline(s, "main/window/headline", std::string(lib.text(kTeams).value_or("")), kTableWidth);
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
  return DrawView(lib, std::move(s), std::move(choices), "main/window/btnGroup/p_btn/c_btn", now);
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
  return DrawView(lib, std::move(s), std::move(choices), "main/window/p_btn/c_btn", now);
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
