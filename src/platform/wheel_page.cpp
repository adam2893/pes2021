#include "wheel_page.h"

#include <memory>
#include <optional>
#include <utility>

#include "ml/career_view.h"
#include "ml/player_search.h"
#include "player_screens.h"
#include "ui/shared_parts.h"

namespace pes::platform {
namespace {

namespace view = ml::view;
using screens::TeamWheelView;

constexpr uint32_t kConfirm = 0x6C0023, kReturn = 0x6C0029, kSelectTeam = 2162714;   // texts of the game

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

void open_club_wheel(Pages& pages, const CareerSession& s, const CareerScreens& contents, ClubWheel wheel, uint32_t now) {
  using Card = TeamWheelView::Card;
  using Part = view::ClubGroup::Part;
  auto found = view::club_groups(s.career.world, s.tables);
  if (wheel.leagues_only) std::erase_if(found, [](const view::ClubGroup& g) { return g.regulation < 0; });
  const auto groups = std::make_shared<const std::vector<view::ClubGroup>>(std::move(found));
  Wheel w{.title = kSelectTeam};
  for (const view::ClubGroup& g : *groups) {
    if (g.regulation >= 0) w.cards.push_back({Card::Kind::competition, s.names.competition_picture(g.regulation), s.names.whole_competition(g.regulation), g.country, {}});
    else w.cards.push_back({Card::Kind::clubs, g.part == Part::europe ? 0u : g.part == Part::africa ? 1u : g.part == Part::latin_america ? 3u : 4u, pages.text(g.text), {}, {}});
  }
  w.taken = [&pages, &s, &contents, wheel = std::move(wheel), groups, names = w.cards](size_t i, uint32_t then) {
    const view::ClubGroup& g = groups->at(i);
    Wheel in{.title = kSelectTeam, .above = names[i].name};
    for (const uint32_t team : g.clubs) {
      const view::StrengthView v = view::strength_view(s.career.world, s.tables.development, team);
      in.cards.push_back({Card::Kind::team, view::team_id(team), contents.club(team), {}, TeamWheelView::Strength{{v.forwards, v.midfield, v.defence}, v.stars}, wheel.unavailable && wheel.unavailable(team)});
    }
    in.players = [&s, groups, i](size_t card) { return view::listed_squad(s.career.world, groups->at(i).clubs[card]); };
    in.taken = [taken = wheel.taken, groups, i](size_t card, uint32_t at) { taken(groups->at(i).clubs[card], at); };
    open_wheel(pages, s, std::move(in), then);
  };
  open_wheel(pages, s, std::move(w), now);
}

}  // namespace pes::platform
