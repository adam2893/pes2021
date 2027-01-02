#include "screens/match_menu_view.h"

#include "screens/emblems.h"
#include "ui/shared_parts.h"

namespace pes::screens {
namespace {

const std::string kHead = "main/window/headline", kButtons = "main/window/groupButton/group_button/p_button", kRow = kButtons + "/buttonGroup_0/buttonGroup_1";
constexpr size_t kSeen = 5;
constexpr float kPitch = 345, kMiddle = 690,   // kMiddle: from the layout's place of the row to the middle of the stage, as measured
                kTeamEmblem = 256, kCompetitionEmblem = 120;

std::string button(size_t i) { return kRow + "/c_button_" + std::to_string(i); }

ui::Library& opened(ui::Library& lib) {
  lib.open("common/menu/general/matchMenu.bin");
  return lib;
}

}  // namespace

MatchMenuView::MatchMenuView(ui::Library& lib, std::vector<std::string> buttons, size_t focus, uint32_t now, std::optional<size_t> closed)
    : scene_(opened(lib), "matchMenu"), buttons_(buttons.size()), focus_(focus) {
  for (const char* side : {"0", "1"}) scene_.part(std::string("main/window/d_playerModel_") + side).label = "playerModel_off";
  scene_.part("main/window/groupButton").label = "ready_off";
  scene_.part(kButtons).label = "scroll_stop";
  scene_.part(kButtons).move.first = kMiddle;
  const std::string number = buttons_ > kSeen ? "setNumChoices_more" : "setNumChoices_" + std::to_string(buttons_);
  scene_.part(kButtons + "/buttonGroup_0").label = number;
  for (size_t i = 0; i < 9; ++i) {
    scene_.part(button(i)).visible = i < buttons_;
    if (i < buttons_) scene_.part(button(i) + "/itemName").text = buttons[i];
    if (i == closed) scene_.part(button(i)).alpha = ui::kUnavailable;
  }
  show(now);
}

void MatchMenuView::content(const Content& c) {
  scene_.part(kHead).label = c.competition ? "emblemCompe_on" : "emblemCompe_off";
  scene_.part(kHead + "/emblemCompe").visible = c.competition.has_value();
  if (c.competition) scene_.part(kHead + "/emblemCompe").file = competition_emblem(scene_.library(), *c.competition, kCompetitionEmblem, Ground::dark);
  for (size_t k = 0; k < 2; ++k) {
    const Side& s = c.sides[k];
    const std::string at = kHead + "/d_teamInfo_" + std::to_string(k);
    scene_.part(at + "/emblem").file = team_emblem(scene_.library(), s.team, kTeamEmblem, Ground::dark);
    scene_.part(at + "/teamName").text = s.name;
    scene_.part(at + "/coachIcon").label = s.coach ? "coach_on" : "coach_off";
    for (size_t i = 0; i < s.players.size(); ++i) scene_.part("main/window/p_lineup/c_lineup_" + std::to_string(i) + (k ? "/playerName_away" : "/playerName_home")).text = s.players[i];
  }
}

bool MatchMenuView::move(ui::Step step, uint32_t now) {
  const int by = step.direction == ui::Direction::left ? -1 : step.direction == ui::Direction::right ? 1 : 0;
  if (!by) return false;
  const size_t to = focus_ + size_t(by);
  if (to >= buttons_) return false;
  focus_ = to;
  if (focus_ < first_) first_ = focus_;
  if (focus_ >= first_ + kSeen) first_ = focus_ + 1 - kSeen;
  show(now);
  return true;
}

void MatchMenuView::show(uint32_t now) {
  scene_.part(kRow).move.first = -kPitch * float(first_);
  for (size_t i = 0; i < buttons_; ++i) {
    const bool here = i == focus_;
    ui::look(scene_, button(i), here, now);
    ui::look(scene_, button(i) + "/plate", here, now);
    scene_.part(button(i) + "/itemName").text_colour = ui::look_colour(here);
  }
}

ui::DrawList MatchMenuView::draw(uint32_t now, ui::SceneReport* report, bool covered) const { return covered ? ui::draw_covered(scene_, now, report) : scene_.draw(now, report); }

}  // namespace pes::screens
