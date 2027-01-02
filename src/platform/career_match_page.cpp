#include "career_match_page.h"

#include <algorithm>
#include <random>
#include <utility>

#include "loading_page.h"
#include "match_menu_page.h"
#include "ml/career_view.h"
#include "ml/match_exchange.h"
#include "ml/match_weather.h"
#include "ml/played_match.h"
#include "pc/career_files.h"
#include "side_choice_page.h"

namespace pes::platform {
namespace {

using menu::SideChoice;
constexpr uint32_t kLeaveMenu = 13238447;   // text of the game

class CareerMatchPage : public MatchMenuPage {
 public:
  CareerMatchPage(Pages& pages, CareerSession& session, const CareerScreens& contents, const SettingsMenu& settings, const ml::Match& m, const menu::Ground& ground, const SideChoice& sides,
                  std::function<void(const menu::KickOff&, uint32_t)> kick_off, uint32_t now)
      : MatchMenuPage(pages, session, contents, settings, match(session, m, ground, sides), now), ground_(ground), kick_off_(std::move(kick_off)) {}

 private:
  static Match match(const CareerSession& s, const ml::Match& m, const menu::Ground& ground, const SideChoice& sides) {
    const ml::World& w = s.career.world;
    const bool own_ground = ml::on_own_ground(w, m);
    const menu::PlaceSettings first{.ground = ground.id, .hour = m.night ? menu::Hour::night : menu::Hour::day, .sky = menu::Sky(w.match_weather.sky), .strength = w.match_weather.strength,
                                    .season = w.match_weather.winter ? menu::SeasonOfYear::winter : menu::SeasonOfYear::summer,
                                    .grass = own_ground ? menu::Grass(w.own_ground.grass) : menu::Grass::normal, .pitch = own_ground ? menu::PitchState(w.own_ground.pitch) : menu::PitchState::normal};
    Match out{.teams = {m.home, m.away}, .own = size_t(sides.pad(0).place == SideChoice::Place::away), .competition = s.names.competition_picture(m.reg),
              .place = menu::MatchPlace({.ground = ground, .first = first, .hour_fixed = ml::hour_is_fixed(w, m), .own_ground = own_ground}), .question = kLeaveMenu};
    const auto strips = team_strips(s.vfs);
    for (size_t k = 0; k < 2; ++k)
      if (const auto own = strips.find(ml::view::team_id(out.teams[k])); own != strips.end()) out.strips[k] = own->second;
    for (size_t i = 0; i < SideChoice::kPads; ++i)
      if (const auto& p = sides.pad(i); p.connected && p.coach && p.place != SideChoice::Place::middle) out.coached[p.place == SideChoice::Place::away] = true;
    out.pads = pads_of(sides);
    return out;
  }

  void leaves(uint32_t now) override { pages_.close(now); }
  void play(uint32_t now) override {
    menu::KickOff k = menu::settle_fixture(match_.place.settings(), ground_, [this](uint32_t n) { return std::uniform_int_distribution<uint32_t>(0, n - 1)(session_.lots); });
    add_sides(k);
    open_loading(pages_, session_, false, [&pages = pages_, depth = pages_.depth() - 1, k, kick_off = kick_off_](uint32_t then) {
      pages.close_to(depth, then);
      kick_off(k, then);
    }, now);
  }

  menu::Ground ground_;
  std::function<void(const menu::KickOff&, uint32_t)> kick_off_;
};

class ParticipantsPage : public SideChoicePage {
 public:
  ParticipantsPage(Pages& pages, SideChoice& sides, const UserSettings& user, uint32_t now) : SideChoicePage(pages, sides, user, now), pages_(pages), sides_(sides), before_(sides) {}

 private:
  void next(uint32_t now) override { pages_.close(now); }
  void back(uint32_t now) override { sides_ = before_; pages_.close(now); }

  Pages& pages_;
  SideChoice& sides_;
  SideChoice before_;
};

}  // namespace

void open_career_match(Pages& pages, CareerSession& session, const CareerScreens& contents, const SettingsMenu& settings, const SideChoice& sides,
                       std::function<void(const menu::KickOff&, uint32_t now)> kick_off, uint32_t now) {
  const ml::Match& m = *ml::match_of_today(session.career.world);
  const int id = ml::match_ground(session.career.world, m);
  const std::vector<menu::Ground> grounds = all_grounds(session.vfs);
  const auto at = std::find_if(grounds.begin(), grounds.end(), [&](const menu::Ground& g) { return g.id == id; });
  pages.open(std::make_shared<CareerMatchPage>(pages, session, contents, settings, m, at == grounds.end() ? menu::Ground{.id = uint16_t(id)} : *at, sides, std::move(kick_off), now));
}

WentOn go_on(CareerSession& s, const CareerScreens& contents, const std::optional<menu::KickOff>& kick_off, const std::function<ml::RunReport(const ml::RunObserver&)>& run) {
  const auto match = ml::view::calendar_view(s.career.world).match;
  WentOn out;
  const auto usual = s.career.play_match;
  const auto after = std::shared_ptr<void>(nullptr, [&](void*) { s.career.play_match = usual; });
  if (kick_off) {
    const ml::Match& m = *ml::match_of_today(s.career.world);
    out.played.clubs = {contents.club(m.home), contents.club(m.away)};
    ml::keep_own_ground(s.career.world, m, {uint8_t(kick_off->grass), uint8_t(kick_off->pitch)});
    s.career.play_match = [&](match::Setup x) {
      if (out.played.setup) return usual(x);   // a second match of the day has no menu
      settle_into(x, *kick_off);
      out.played.setup = std::make_shared<const match::Setup>(std::move(x));
      return out.played.report = usual(*out.played.setup);
    };
  }
  out.run = run([&](const ml::RunEvent& e, const ml::World& w, const auto&) {
    if (e.stage == ml::RunStage::AfterDay && match && !out.round) out.round = ml::view::round_view(w, match->match);
    if (e.stage == ml::RunStage::AfterDay && !out.drawn) out.drawn = ml::view::drawn_today(w);
  });
  if (out.run.steps) s.unsaved = true;
  return out;
}

void open_participants(Pages& pages, SideChoice& sides, const UserSettings& user, uint32_t now) { pages.open(std::make_shared<ParticipantsPage>(pages, sides, user, now)); }

}  // namespace pes::platform
