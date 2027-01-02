#include "screens/full_time_view.h"

#include <cstdio>

#include "screens/emblems.h"
#include "ui/shared_parts.h"

namespace pes::screens {
namespace {

const std::string kHead = "main/window/headline", kButtons = "main/window/groupButton/group_button/p_button", kRow = kButtons + "/buttonGroup_0/buttonGroup_1";
constexpr uint32_t kFullTime = 3670318, kRatings = 1704143, kPenalties = 131245;   // texts of the game
constexpr ui::Colour kFocused{0, 170, 140, 255};
constexpr float kEmblem = 156, kMiddle = 690;   // kMiddle: from the layout's place of the row to the middle of the stage, as measured
constexpr int kScoreFont = 33;            // 0x1404E7F80

std::string button(size_t i) { return kRow + "/c_button_" + std::to_string(i); }

ui::Library& opened(ui::Library& lib, const std::vector<FullTimeView::Button>& buttons) {
  for (const char* p : {"general/pauseMenu", "parts/cmnIconMOM"}) lib.open(std::string("common/menu/") + p + ".bin");
  for (const FullTimeView::Button& b : buttons) lib.open("common/menu/general/matchMenuIcon_tex/" + b.icon + ".bin");
  return lib;
}

}  // namespace

FullTimeView::FullTimeView(ui::Library& lib, const Content& c, const std::vector<Button>& buttons, size_t focus, uint32_t now)
    : info_(opened(lib, buttons), "pauseMenuInfo"), list_(lib, "pauseMenu_playerStats"), choices_(lib, "pauseMenuSelect4"), buttons_(buttons.size()), focus_(focus) {
  const auto text = [&](uint32_t n) { return std::string(lib.text(n).value_or("")); };
  info_.part(kHead + "/matchState").text = text(kFullTime);
  info_.part(kHead + "/scoreTime").label = c.penalties ? "pkScore_on" : "pkScore_off";
  info_.part(kHead + "/scoreTime/time").text = std::to_string(c.minutes) + ":00";
  if (c.penalties) {
    info_.part(kHead + "/scoreTime/pkScore/pkScore_item").text = text(kPenalties);
    info_.part(kHead + "/scoreTime/pkScore/pkScore_home").text = std::to_string((*c.penalties)[0]);
    info_.part(kHead + "/scoreTime/pkScore/pkScore_away").text = std::to_string((*c.penalties)[1]);
  }
  info_.part(kHead + "/agreegate").label = "aggregate_off";
  info_.part("main/window/listHeader").label = "LR_on";
  info_.part("main/window/listHeader/listHeader").text = text(kRatings);
  list_.part("main/window").label = "on";
  for (size_t k = 0; k < 2; ++k) {
    const Side& s = c.sides[k];
    const std::string which = k ? "_away" : "_home";
    info_.part(kHead + "/emblem" + which).file = team_emblem(lib, s.team, kEmblem, Ground::dark);
    info_.part(kHead + "/teamName" + which).text = s.name;
    ui::Part& score = info_.part(kHead + "/score" + which);
    score.text = std::to_string(s.goals);
    score.font = kScoreFont;
    for (size_t i = 0; i < kPlayers; ++i) {
      const std::string row = "main/window/pageGroup/page/choice_" + std::to_string(2 * i + k);
      const bool there = i < s.players.size();
      list_.part(row).visible = there;
      if (!there) continue;
      const Player& p = s.players[i];
      char rating[16];
      std::snprintf(rating, sizeof rating, "%d.%d", p.rating / 10, p.rating % 10);
      list_.part(row + "/stats_uniformNumber").text = std::to_string(p.shirt);
      list_.part(row + "/stats_playerName").text = p.name;
      list_.part(row + "/stats_rating").text = rating;
      list_.part(row + "/loaderSwf_cmnIconMOM").visible = p.best;
      if (p.best) list_.part(row + "/loaderSwf_cmnIconMOM").movie = "cmnIconMOM", list_.part(row + "/loaderSwf_cmnIconMOM").label = "MOM_on";
    }
  }
  list_.part("main/window/pageGroup/page/scroll").visible = false;   // no more than these players
  choices_.part("main/window/groupButton").label = "ready_off";
  choices_.part(kButtons).label = "scroll_stop";
  choices_.part(kButtons).move.first = kMiddle;
  choices_.part(kButtons + "/buttonGroup_0").label = "setNumChoices_" + std::to_string(buttons_);
  for (size_t i = 0; i < 9; ++i) {
    choices_.part(button(i)).visible = i < buttons_;
    if (i >= buttons_) continue;
    choices_.part(button(i) + "/itemName").text = buttons[i].name;
    choices_.part(button(i) + "/icons/loaderTex").picture = buttons[i].icon;
  }
  show(now);
}

bool FullTimeView::move(ui::Step step, uint32_t now) {
  size_t to = focus_;
  if (step.direction == ui::Direction::left && to) --to;
  if (step.direction == ui::Direction::right && to + 1 < buttons_) ++to;
  if (to == focus_) return false;
  focus_ = to;
  show(now);
  return true;
}

void FullTimeView::show(uint32_t now) {
  for (size_t i = 0; i < buttons_; ++i) {
    const bool here = i == focus_;
    ui::look(choices_, button(i), here, now);
    ui::look(choices_, button(i) + "/plate", here, now);
    choices_.part(button(i) + "/itemName").text_colour = ui::look_colour(here);
    choices_.part(button(i) + "/icons/loaderTex").dye = here ? std::optional(kFocused) : std::nullopt;
  }
}

ui::DrawList FullTimeView::draw(uint32_t now, bool covered) const {
  ui::DrawList all;
  for (const ui::Scene* s : {&info_, &list_, &choices_}) {
    ui::DrawList more = covered ? ui::draw_covered(*s, now, nullptr) : s->draw(now);
    all.insert(all.end(), std::make_move_iterator(more.begin()), std::make_move_iterator(more.end()));
  }
  return all;
}

}  // namespace pes::screens
