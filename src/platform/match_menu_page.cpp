#include "match_menu_page.h"

#include <algorithm>
#include <utility>

#include "game_plan_pages.h"
#include "match_menu_pages.h"
#include "menu/lineup_order.h"
#include "ml/career_view.h"
#include "ml/game_plan.h"
#include "setting_pages.h"

namespace pes::platform {
namespace {

using screens::MatchMenuView;
constexpr uint32_t kConfirm = 0x6C0023, kReturn = 0x6C0029, kNo = 0x6C0007, kYes = 0x6C0006, kKeeper = 6619137;   // texts of the game
enum Entry : size_t { strip, stadium, kick_off, game_plan, general, camera, system_settings, kEntries };
constexpr uint32_t kEntryTexts[kEntries] = {19661331, 19661332, 19661333, 19661334, 19661335, 786577, 60948712};   // 0x1401C3570

std::vector<std::string> names(const Pages& pages) {
  std::vector<std::string> out;
  for (const uint32_t t : kEntryTexts) out.push_back(pages.text(t));
  return out;
}

}  // namespace

MatchMenuPage::MatchMenuPage(Pages& pages, CareerSession& session, const CareerScreens& contents, const SettingsMenu& settings, Match m, uint32_t now)
    : pages_(pages), session_(session), contents_(contents), settings_(settings), match_(std::move(m)),
      view_(pages.lib(), names(pages), kick_off, now, match_.rules ? std::nullopt : std::optional<size_t>(general)) {
  const auto id = [&](size_t k) { return ml::view::team_id(match_.teams[k]); };
  for (size_t k = 0; k < 2; ++k) {
    plans_[k] = *session_.career.world.team_of(match_.teams[k]);
    strips_.lists[k] = match_.strips[k].empty() ? menu::usual_strips() : match_.strips[k];
  }
  strips_.chosen = menu::strips_apart(strips_.lists[0], strips_.lists[1], id(0) == id(1));
  show();
}

void MatchMenuPage::act(const MenuInput& in, uint32_t now) {
  if (in.step) { view_.move(*in.step, now); return; }
  if (in.back) {
    pages_.ask({"", pages_.text(match_.question), {{pages_.text(kNo)}, {pages_.text(kYes)}}}, [this](size_t answer, uint32_t then) { if (answer) leave(then); }, 0, now);
    return;
  }
  if (!in.confirm) return;
  switch (Entry(view_.focus())) {
    case strip: open_match_strips(pages_, strips_, now); break;
    case stadium: open_match_place(pages_, match_.place, now); break;
    case kick_off: pages_.own_sound(kKickOff); play(now); break;
    case game_plan: open_plan(now); break;
    case general: if (match_.rules) open_match_rules(pages_, *match_.rules, now); break;
    case camera: edits_ = true; open_setting_page(pages_, settings_.user.values, menu::SettingPage::cameras, now); break;
    case system_settings: open_system_settings(pages_, settings_, now); break;
    case kEntries: break;
  }
}

std::vector<ui::ButtonHint> MatchMenuPage::hints() const { return {{ui::kConfirmButton, pages_.text(kConfirm)}, {ui::kReturnButton, pages_.text(kReturn)}}; }

void MatchMenuPage::again(uint32_t) {
  if (std::exchange(edits_, false)) settings_.user.write();
  show();
}

void MatchMenuPage::open_plan(uint32_t now) { open_match_plan(pages_, session_, contents_, match_.teams[match_.own], match_.teams[1 - match_.own], match_.own == 0, now); }

void MatchMenuPage::leave(uint32_t now) {
  for (const ml::Team& plan : plans_) ml::set_game_plan(session_.career.world, plan);
  leaves(now);
}

std::array<std::vector<uint8_t>, 2> pads_of(const menu::SideChoice& sides) {
  using Place = menu::SideChoice::Place;
  std::array<std::vector<uint8_t>, 2> out;
  for (size_t i = 0; i < menu::SideChoice::kPads; ++i)
    if (const auto& p = sides.pad(i); p.connected && p.place != Place::middle) out[p.place == Place::away].push_back(uint8_t(i));
  return out;
}

void settle_into(match::Setup& setup, const menu::KickOff& k) {
  setup.stadium = k.ground;
  setup.night = k.night;
  setup.weather = int(k.sky);
  setup.weather_strength = k.strength;
  setup.wet_pitch = k.pitch == menu::PitchState::wet;
  setup.grass = int(k.grass);
  if (k.ball) setup.ball = k.ball;
  for (size_t side = 0; side < 2; ++side) {
    if (k.strips[side] >= 0) setup.sides[side].strip = k.strips[side];
    setup.sides[side].pads.assign(k.pads[side].begin(), k.pads[side].end());
    setup.sides[side].coached = k.coached[side];
  }
}

void MatchMenuPage::add_sides(menu::KickOff& k) const {
  for (size_t side = 0; side < 2; ++side) {
    k.strips[side] = strips_.lists[side].at(strips_.chosen[side]).order;
    k.pads[side] = match_.pads[side];
    k.coached[side] = match_.coached[side];
  }
}

void MatchMenuPage::show() {
  const ml::World& w = session_.career.world;
  MatchMenuView::Content c;
  for (size_t k = 0; k < 2; ++k) {
    const ml::view::TeamView t = ml::view::team_view(w, match_.teams[k]);
    MatchMenuView::Side& side = c.sides[k];
    side.team = t.id;
    side.name = contents_.club(t.team);
    std::array<int, 11> positions;
    std::transform(t.formation.begin(), t.formation.end(), positions.begin(), [](auto p) { return int(p); });
    const menu::Eleven order = menu::match_menu_order(positions);
    for (size_t i = 0; i < side.players.size(); ++i) {
      const int at = t.places[order[i]];
      if (at < 0) continue;
      side.players[i] = session_.names.listed_player(w, t.squad[size_t(at)]);
      if (positions[order[i]] == 0) side.players[i] += " (" + pages_.text(kKeeper) + ")";
      if (at == t.captain) side.players[i] += " (C)";
    }
    side.coach = match_.coached[k];
  }
  c.competition = match_.competition;
  view_.content(c);
}

}  // namespace pes::platform
