#include "full_time_page.h"

#include <algorithm>
#include <utility>
#include <vector>

#include "menu/lineup_order.h"
#include "screens/full_time_view.h"
#include "ui/shared_parts.h"

namespace pes::platform {
namespace {

using screens::FullTimeView;

constexpr uint32_t kConfirm = 0x6C0023;   // text of the game
enum Entry : size_t { highlights, records, rematch, teams, top_menu, kEntries };
constexpr struct { uint32_t text; const char* icon; } kButtons[kEntries] = {
    {720918, "matchMenuIcon_highlight"}, {655424, "matchMenuIcon_playerRecord"}, {786571, "matchMenuIcon_proceed"}, {2162714, "matchMenuIcon_toTeamSelect"}, {60948537, "matchMenuIcon_toTopmenu"}};

class FullTimePage : public Page {
 public:
  FullTimePage(Pages& pages, const CareerSession& s, const PlayedMatch& m, AfterMatch after, uint32_t now)
      : pages_(pages), after_(std::move(after)), view_(pages.lib(), content(s, m), buttons(pages, after_.teams_text), rematch, now) {}

  void act(const MenuInput& in, uint32_t now) override {
    if (in.step) { view_.move(*in.step, now); return; }
    if (in.turn) { pages_.missing(pages_.text(1704143)); return; }
    if (!in.confirm) return;
    switch (Entry(view_.focus())) {
      case rematch: after_.rematch(now); break;
      case teams: after_.teams(now); break;
      case top_menu: after_.leave(now); break;
      default: pages_.missing(pages_.text(kButtons[view_.focus()].text)); break;
    }
  }
  ui::DrawList draw(uint32_t now, bool covered) const override { return view_.draw(now, covered); }
  Behind behind() const override { return Behind::moving; }   // the original shows its stadium
  std::vector<ui::ButtonHint> hints() const override { return {{ui::kConfirmButton, pages_.text(kConfirm)}}; }

 private:
  static std::vector<FullTimeView::Button> buttons(const Pages& pages, uint32_t teams_text) {
    std::vector<FullTimeView::Button> out;
    for (const auto& b : kButtons) out.push_back({pages.text(teams_text && out.size() == teams ? teams_text : b.text), b.icon});
    return out;
  }
  static FullTimeView::Content content(const CareerSession& s, const PlayedMatch& m) {
    const ml::World& w = s.career.world;
    const auto& g = m.report.goals;
    FullTimeView::Content c;
    const int all[2] = {g.home + g.et_home, g.away + g.et_away};
    // Whether extra time was played is not in the report; level after 90 minutes under rules with it says so.
    const bool level = g.home == g.away;
    if (level && m.setup->rules.extra_time) c.minutes = 120;
    if (level && g.et_home == g.et_away && m.setup->rules.penalties) c.penalties = {g.pen_home, g.pen_away};
    FullTimeView::Player* best = nullptr;
    for (size_t k = 0; k < 2; ++k) {
      FullTimeView::Side& side = c.sides[k];
      side.team = m.setup->sides[k].id;
      side.name = m.clubs[k];
      side.goals = all[k];
      std::array<int, 11> positions;
      std::copy(m.setup->sides[k].formation.begin(), m.setup->sides[k].formation.end(), positions.begin());
      for (const size_t i : menu::ratings_order(positions)) {
        if (i >= m.report.players[k].size()) continue;
        const match::ReportPlayer& p = m.report.players[k][i];   // the stand-in's eleven is that of the setup, by place
        side.players.push_back({shirt(w, m.setup->sides[k].team, p.player), s.names.listed_player(w, p.player), p.rating});
      }
    }
    for (FullTimeView::Side& side : c.sides)
      for (FullTimeView::Player& p : side.players)
        if (!best || p.rating > best->rating) best = &p;
    if (best) best->best = true;
    return c;
  }
  static int shirt(const ml::World& w, uint32_t team, uint32_t player) {
    const ml::Player& p = w.players[player];
    return ml::view::team_view(w, team).national ? p.nation_shirt : p.shirt;
  }

  Pages& pages_;
  AfterMatch after_;
  FullTimeView view_;
};

}  // namespace

void open_full_time(Pages& pages, const CareerSession& session, PlayedMatch played, AfterMatch after, uint32_t now) {
  pages.open(std::make_shared<FullTimePage>(pages, session, played, std::move(after), now));
  pages.notice("this match was decided by a stand-in, not by the game's match engine");
}

}  // namespace pes::platform
