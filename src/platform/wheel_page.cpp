#include "wheel_page.h"

#include <memory>
#include <optional>
#include <utility>

#include "ml/career_view.h"
#include "ml/competition_view.h"
#include "ml/player_search.h"
#include "player_screens.h"
#include "ui/shared_parts.h"

namespace pes::platform {
namespace {

namespace view = ml::view;
using screens::TeamWheelView;

constexpr uint32_t kConfirm = 0x6C0023, kReturn = 0x6C0029, kSelectTeam = 2162714, kNationality = 2293760, kNoLeague = 17629355, kClassicTeams = 6684919, kUserData = 7078083;   // texts of the game

class WheelPage : public Page {
 public:
  WheelPage(Pages& pages, const CareerSession& s, Wheel w, uint32_t now) : pages_(pages), s_(s), w_(std::move(w)), view_(pages.lib(), pages.text(w_.title), w_.above, w_.cards, 0, now) { list(); }

  void act(const MenuInput& in, uint32_t now) override {
    if (in.step) { if (view_.move(*in.step, now)) list(); return; }
    if (in.back) { pages_.close(now); return; }
    if (in.confirm && !w_.cards[view_.focus()].unavailable) w_.taken(view_.focus(), now);
  }
  ui::DrawList draw(uint32_t now, bool) const override { return view_.draw(now); }
  std::vector<ui::ButtonHint> hints() const override { return {{ui::kConfirmButton, pages_.text(kConfirm)}, {ui::kReturnButton, pages_.text(kReturn)}}; }
  Behind behind() const override { return Behind::moving; }

 private:
  void list() {
    if (w_.beside) w_.beside(view_, view_.focus());
    if (!w_.players) return;
    std::vector<TeamWheelView::Player> out;
    for (const uint32_t p : w_.players(view_.focus()))
      out.push_back({int(view::player_view(s_.career.world, s_.tables.development, p).position), s_.names.listed_player(s_.career.world, p)});
    view_.players(out);
  }

  Pages& pages_;
  const CareerSession& s_;
  Wheel w_;
  TeamWheelView view_;
};

}  // namespace

void open_wheel(Pages& pages, const CareerSession& session, Wheel wheel, uint32_t now) { pages.open(std::make_shared<WheelPage>(pages, session, std::move(wheel), now)); }

screens::LeagueInfo league_info(const CareerSession& s, int league) {
  const view::LeagueInfo found = view::league_info(s.career.world, league);
  screens::LeagueInfo out;
  for (size_t i = 0; i < found.cups.size() && i < screens::kLeagueInfoCups; ++i) out.cups.push_back(s.names.competition_picture(found.cups[i]));
  const auto division = [&](int regulation) { return screens::LeagueInfo::Division{s.names.competition_picture(regulation), s.names.whole_competition(regulation)}; };
  if (found.upper >= 0 && found.lower >= 0) out.divisions = {division(found.upper), division(found.lower)};
  return out;
}

namespace {
// What the wheel says about the clubs of a part of the world that play in no league: one has to be chosen for them, and which (0x140C6B380).
uint32_t leagues_of(view::ClubGroup::Part part) {
  using Part = view::ClubGroup::Part;
  return part == Part::europe ? 17629357 : part == Part::latin_america ? 17629356 : 17629369;
}
}  // namespace

TeamGroups team_groups(const Pages& pages, const CareerSession& s, const ClubWheel& wheel) {
  using Card = TeamWheelView::Card;
  using Part = view::ClubGroup::Part;
  TeamGroups out{wheel.match ? view::match_groups(s.career.world, s.tables) : view::club_groups(s.career.world, s.tables), {}};
  auto& found = out.groups;
  if (wheel.leagues_only) std::erase_if(found, [](const view::ClubGroup& g) { return g.regulation < 0; });
  if (wheel.new_career) std::erase_if(found, [](const view::ClubGroup& g) { return g.regulation < 0 && g.part == Part::africa; });   // the original's page has none
  constexpr int kClassics = 5;
  const auto offered = [&](int key, bool usual) { return wheel.only ? std::count(wheel.only->begin(), wheel.only->end(), key) != 0 : usual; };
  std::erase_if(found, [&](const view::ClubGroup& g) { return !offered(g.key, true); });
  for (size_t part = 0; part < view::kWorldParts; ++part)
    if (offered(int(part), wheel.nations)) found.push_back({.key = int(part), .text = view::world_part_text(part), .clubs = view::national_teams(s.career.world, part)});
  if (offered(kClassics, wheel.classics))
    if (auto teams = view::classic_teams(s.career.world); !teams.empty()) found.push_back({.key = kClassics, .text = kClassicTeams, .clubs = std::move(teams)});
  if (wheel.stored) found.push_back({.text = kUserData});
  for (const view::ClubGroup& g : found) {
    if (g.text == kUserData) out.cards.push_back({Card::Kind::stored, 0, pages.text(g.text), {}, {}});
    else if (g.key == kClassics) out.cards.push_back({Card::Kind::classics, 0, pages.text(g.text), {}, {}});
    else if (g.key >= 0 && size_t(g.key) < view::kWorldParts) out.cards.push_back({Card::Kind::countries, uint32_t(g.key), pages.text(g.text), {}, {}});
    else if (g.regulation >= 0) out.cards.push_back({Card::Kind::competition, s.names.competition_picture(g.regulation), s.names.whole_competition(g.regulation), g.country, {}});
    else out.cards.push_back({Card::Kind::clubs, g.part == Part::europe ? 0u : g.part == Part::africa ? 1u : g.part == Part::latin_america ? 3u : 4u, pages.text(g.text), {}, {}});
  }
  return out;
}

screens::TeamWheel::Card team_card(const CareerSession& s, const CareerScreens& contents, uint32_t team, bool unavailable) {
  const view::StrengthView v = view::strength_view(s.career.world, s.tables.development, team);
  return {TeamWheelView::Card::Kind::team, view::team_id(team), contents.club(team), {}, TeamWheelView::Strength{{v.forwards, v.midfield, v.defence}, v.stars}, unavailable};
}

void open_club_wheel(Pages& pages, const CareerSession& s, const CareerScreens& contents, ClubWheel wheel, uint32_t now) {
  TeamGroups found = team_groups(pages, s, wheel);
  const auto only = std::find_if(found.groups.begin(), found.groups.end(), [&](const view::ClubGroup& g) { return wheel.league >= 0 && g.regulation == wheel.league; });
  const size_t alone = wheel.only && found.groups.size() == 1 ? 0 : size_t(only - found.groups.begin());
  const auto groups = std::make_shared<const std::vector<view::ClubGroup>>(std::move(found.groups));
  Wheel w{.title = kSelectTeam, .cards = std::move(found.cards)};
  if (wheel.new_career)
    w.beside = [&pages, &s, groups](TeamWheelView& v, size_t i) {
      const view::ClubGroup& g = groups->at(i);
      if (g.regulation >= 0) v.league(league_info(s, g.regulation));
      else v.help(pages.text(kNoLeague) + "\n" + pages.text(leagues_of(g.part)));
    };
  auto clubs_of = [&pages, &s, &contents, wheel = std::move(wheel), groups, names = w.cards](size_t i, uint32_t then) {
    const view::ClubGroup& g = groups->at(i);
    Wheel in{.title = kSelectTeam, .above = names[i].name};
    for (const uint32_t team : g.clubs) in.cards.push_back(team_card(s, contents, team, wheel.unavailable && wheel.unavailable(team)));
    in.players = [&s, groups, i](size_t card) { return view::listed_squad(s.career.world, groups->at(i).clubs[card]); };
    in.taken = [taken = wheel.taken, groups, i](size_t card, uint32_t at) { taken(groups->at(i).clubs[card], at); };
    open_wheel(pages, s, std::move(in), then);
  };
  if (alone < groups->size()) { clubs_of(alone, now); return; }
  w.taken = std::move(clubs_of);
  open_wheel(pages, s, std::move(w), now);
}

void open_country_wheel(Pages& pages, const CareerSession& s, CountryWheel wheel, uint32_t now) {
  using Card = TeamWheelView::Card;
  const auto alone = [](TeamWheelView& v, size_t) { v.nothing(); };
  Wheel w{.title = kNationality};
  if (!wheel.players) w.beside = alone;
  for (size_t part = 0; part < view::kWorldParts; ++part) w.cards.push_back({Card::Kind::countries, uint32_t(part), pages.text(view::world_part_text(part)), {}, {}});
  w.taken = [&pages, &s, alone, wheel = std::move(wheel)](size_t part, uint32_t then) {
    Wheel in{.title = kNationality, .above = pages.text(view::world_part_text(part))};
    std::vector<int> ids;
    for (const auto& k : s.names.countries())
      if (view::world_part(k.confederation) == part) ids.push_back(k.id), in.cards.push_back({Card::Kind::country, uint32_t(k.id), s.names.country(k.id), {}, {}});
    if (wheel.players) in.players = [&s, ids](size_t card) { return view::best_of_country(s.career.world, s.tables, ids[card], TeamWheelView::kPlayers); };
    else in.beside = alone;
    in.taken = [taken = wheel.taken, ids](size_t card, uint32_t at) { taken(ids[card], at); };
    open_wheel(pages, s, std::move(in), then);
  };
  open_wheel(pages, s, std::move(w), now);
}

}  // namespace pes::platform
