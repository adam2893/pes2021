#include "award_pages.h"

#include <algorithm>
#include <array>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "ml/award_view.h"
#include "ml/awards.h"
#include "ml/coaches.h"
#include "letter_page.h"
#include "ml/player_card.h"
#include "screens/award_pages.h"
#include "screens/emblems.h"
#include "shown_page.h"

namespace pes::platform {
namespace {

namespace view = ml::view;
using screens::AwardWinner;
using screens::BestElevenView;
using screens::CompetitionTitlesView;
using screens::ManagerOfYearView;
using screens::NameListView;
using screens::PlayersOfYearView;
using Kind = ml::World::PlayerOfYear::Kind;
// Texts of the game.
constexpr uint32_t kConfirm = 0x6C0023, kReturn = 0x6C0029, kTitles = 39321602;
constexpr uint32_t kManagerOfYear = 1639022, kTeamOfMonth = 1704500, kTeamOfMonthNamed = 1704558, kPlace = 1966360, kYear = 6750208, kYears = 1638891, kJanuary = 1638812;
constexpr uint32_t kBestOfSeason = 42008669, kBestOfTournament = 42008671, kTopScorer = 1638574, kTopAssists = 1638573, kBestManager = 1639018, kSeasonEleven = 42008673, kElevenAnnounced = 18219278;
uint32_t name_of(Kind k) {
  switch (k) {
    case Kind::Uefa: return 60948528;
    case Kind::Conmebol: return 60948576;
    case Kind::Afc: return 60948577;
    case Kind::World: break;
  }
  return 42008664;
}

AwardWinner winner(const CareerSession& s, const CareerScreens& contents, const ml::World::Award& a) {
  return {view::team_id(a.team), s.names.listed_player(s.career.world, a.player), contents.club(a.team)};
}

BestElevenView::Eleven eleven(const CareerSession& s, const CareerScreens& contents, const std::vector<ml::World::Award>& table) {
  BestElevenView::Eleven out;
  for (const auto& a : table)   // where two are level the first stands on the page
    if (a.kind >= ml::award::kFirstOfEleven && a.kind <= ml::award::kLastOfEleven && !out[size_t(a.kind - ml::award::kFirstOfEleven)])
      out[size_t(a.kind - ml::award::kFirstOfEleven)] = winner(s, contents, a);
  return out;
}

void open_players_of_year(Pages& pages, const CareerSession& s, const CareerScreens& contents, Kind kind) {
  const ml::World& w = s.career.world;
  const auto& y = w.players_of_year[size_t(kind)];
  const std::string year = kind == Kind::Uefa ? s.names.text(kYears, {std::to_string(y.year), std::to_string(y.year + 1)}) : s.names.text(kYear, {std::to_string(y.year)});
  std::array<std::optional<PlayersOfYearView::Place>, 3> places;
  for (size_t i = 0; i < places.size(); ++i) {
    const auto& p = y.published[i];
    if (!p.valid()) continue;
    const view::PlayerCard card = view::player_card(w, s.tables, p.player);
    places[i] = {s.names.text(kPlace, {std::to_string(i + 1), std::to_string(p.votes)}), screens::player_picture(pages.lib(), card.player.id), s.names.listed_player(w, p.player),
                 s.names.country(card.country), contents.club(p.team), int(card.player.position)};
  }
  open_shown(pages, PlayersOfYearView(pages.lib(), pages.text(name_of(kind)) + " " + year, places));
}

void open_manager_of_year(Pages& pages, const CareerSession& s, const CareerScreens& contents) {
  const ml::World& w = s.career.world;
  const ml::CoachOfYear::Prize& p = w.coach_of_year.published;
  const auto team = [&](uint32_t t) { return t == ml::view::kNoTeam ? std::string() : contents.club(t); };
  open_shown(pages, ManagerOfYearView(pages.lib(), pages.text(kManagerOfYear) + " " + s.names.text(kYear, {std::to_string(w.coach_of_year.year)}),
                                      contents.manager(pages.lib(), p.coach), team(p.club), team(p.national)));
}

void open_team_of_month(Pages& pages, const CareerSession& s, const CareerScreens& contents) {
  const auto& e = s.career.world.monthly_eleven;
  const std::string month = pages.text(kJanuary + uint32_t(view::day_of(e.date).month) - 1);
  open_shown(pages, BestElevenView(pages.lib(), s.names.text(kTeamOfMonthNamed, {month}), eleven(s, contents, e.entries)),
             screens::competition_head(pages.lib(), s.names.competition_picture(e.reg), s.names.whole_competition(e.reg)));
}

class AwardListPage : public Page {
 public:
  AwardListPage(Pages& pages, const CareerSession& session, const CareerScreens& contents, uint32_t now)
      : pages_(pages), s_(session), contents_(contents), view_(pages.lib(), pages.text(kTitles), rows(pages, session), now) {}

  void act(const MenuInput& in, uint32_t now) override {
    if (in.step && view_.move(*in.step, now)) return;
    if (in.back) { pages_.close(now); return; }
    if (!in.confirm) return;
    switch (view_.focus()) {   // in the order of `rows`
      case 0: open_players_of_year(pages_, s_, contents_, Kind::World); return;
      case 1: open_manager_of_year(pages_, s_, contents_); return;
      case 2: open_players_of_year(pages_, s_, contents_, Kind::Uefa); return;
      case 3: open_players_of_year(pages_, s_, contents_, Kind::Conmebol); return;
      case 4: open_players_of_year(pages_, s_, contents_, Kind::Afc); return;
      case 5: open_team_of_month(pages_, s_, contents_); return;
      default: return;
    }
  }
  ui::DrawList draw(uint32_t now, bool) const override { return view_.draw(now); }
  std::vector<ui::ButtonHint> hints() const override { return {{ui::kConfirmButton, pages_.text(kConfirm)}, {ui::kReturnButton, pages_.text(kReturn)}}; }

 private:
  static std::vector<NameListView::Row> rows(Pages& pages, const CareerSession& s) {
    const ml::World& w = s.career.world;
    const auto players = [&](Kind k) { return NameListView::Row{pages.text(name_of(k)), view::players_of_year_shown(w, k)}; };
    return {players(Kind::World), {pages.text(kManagerOfYear), view::manager_of_year_shown(w)}, players(Kind::Uefa), players(Kind::Conmebol), players(Kind::Afc),
            {pages.text(kTeamOfMonth), view::team_of_month_shown(w)}};
  }

  Pages& pages_;
  const CareerSession& s_;
  const CareerScreens& contents_;
  NameListView view_;
};

class AnnouncedEleven : public HeadedPage {
 public:
  AnnouncedEleven(Pages& pages, BestElevenView view, ui::PageHead head, std::function<void(uint32_t)> done)
      : HeadedPage(std::move(head)), pages_(pages), view_(std::move(view)), done_(std::move(done)) {}

  void act(const MenuInput& in, uint32_t now) override {
    if (!in.confirm) return;
    const auto done = done_;   // closing ends this page
    pages_.close(now);
    done(now);
  }
  ui::DrawList draw(uint32_t now, bool) const override { return view_.draw(now); }
  std::vector<ui::ButtonHint> hints() const override { return {{ui::kConfirmButton, pages_.text(kConfirm)}}; }

 private:
  Pages& pages_;
  BestElevenView view_;
  std::function<void(uint32_t)> done_;
};

}  // namespace

void open_award_list(Pages& pages, const CareerSession& session, const CareerScreens& contents, uint32_t now) {
  pages.open(std::make_shared<AwardListPage>(pages, session, contents, now));
  pages.play(session.music_of_next_match());
}

void open_titles(Pages& pages, const CareerSession& s, const CareerScreens& contents, int regulation, ui::PageHead head) {
  const ml::World& w = s.career.world;
  const auto& table = w.awards.at(regulation);
  const auto first = [&](int kind) -> std::optional<AwardWinner> {
    const auto a = std::find_if(table.begin(), table.end(), [&](const auto& x) { return x.kind == kind; });
    return a == table.end() ? std::nullopt : std::optional(winner(s, contents, *a));
  };
  std::optional<AwardWinner> manager;
  if (const auto m = w.season_managers.find(regulation); m != w.season_managers.end())
    manager = {view::team_id(m->second.team), contents.manager(pages.lib(), m->second.coach).name, contents.club(m->second.team)};
  open_shown(pages, CompetitionTitlesView(pages.lib(), {{{pages.text(view::is_plain_league(w, regulation) ? kBestOfSeason : kBestOfTournament), first(ml::award::kBestPlayer)},
                                                         {pages.text(kTopScorer), first(ml::award::kTopScorer)},
                                                         {pages.text(kTopAssists), first(ml::award::kTopAssists)},
                                                         {pages.text(kBestManager), manager}}}), std::move(head));
}

void open_season_eleven(Pages& pages, const CareerSession& session, const CareerScreens& contents, int regulation, ui::PageHead head, uint32_t title) {
  open_shown(pages, BestElevenView(pages.lib(), pages.text(title), eleven(session, contents, session.career.world.awards.at(regulation))), std::move(head));
}

void announce_season_eleven(Pages& pages, const CareerSession& s, const CareerScreens& contents, int regulation, std::function<void(uint32_t)> done) {
  const std::string name = s.names.whole_competition(regulation);
  pages.open(std::make_shared<AnnouncedEleven>(pages, BestElevenView(pages.lib(), pages.text(kSeasonEleven), eleven(s, contents, s.career.world.awards.at(regulation))),
                                               screens::competition_head(pages.lib(), s.names.competition_picture(regulation), name), std::move(done)));
  open_staff_note(pages, s, s.names.text(kElevenAnnounced, {name}));
}

}  // namespace pes::platform
