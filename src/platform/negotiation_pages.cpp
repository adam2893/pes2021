#include "negotiation_pages.h"

#include <iterator>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include "ml/career_view.h"
#include "ml/negotiation_view.h"
#include "ml/player_card.h"
#include "negotiation_screens.h"
#include "player_screens.h"
#include "screens/competition_pages.h"
#include "screens/tiles_view.h"
#include "sort_page.h"

namespace pes::platform {
namespace {

namespace view = ml::view;

constexpr uint32_t kConfirm = 0x6C0023, kReturn = 0x6C0029, kTransferBudget = 1639046, kSalaryBudget = 1639047, kSort = 0x280066, kNoPlayers = 13500685, kNoTalks = 17694940, kOk = 0x6C0019;   // texts of the game

// The date and what may still be spent, at the top of every page about players and money.
ui::Scene budgets(Pages& pages, const CareerSession& s, const CareerScreens& contents) {
  const auto f = ml::view::finance_view(s.career.world);
  const auto sum = [](int64_t hundreds) { return "\xC2\xA5 " + yen(hundreds); };
  return ui::information_bar(pages.lib(), contents.date(ml::view::day_of(s.career.world.date)),
                             {{pages.text(kTransferBudget), sum(f.transfer_budget)}, {pages.text(kSalaryBudget), sum(f.salary_free)}});
}

// The program's own table (0x140B6C660), in its order.
const std::vector<screens::Tile>& ways() {
  static const std::vector<screens::Tile> all{{1900713, 17891584, "icon_myTeam"}, {1704548, 17891585, "icon_otherTeam"},       {1901117, 18219685, "icon_scout"},
                                              {3342419, 18219684, "icon_search"}, {42008743, 18219687, "icon_favoritePlayer"}, {1638887, 18219723, "icon_youthTeam"}};
  return all;
}

// The players of a list, in the order it begins with.
std::vector<view::PlayerCard> players_of(const CareerSession& s, NegotiationList list) {
  const ml::World& w = s.career.world;
  const uint32_t club = view::manager_view(w).club;
  if (club == view::kNoTeam) return {};
  if (list == NegotiationList::my_team) return view::squad_cards(w, s.tables, club);
  std::vector<view::PlayerCard> out;
  for (const uint32_t p : list == NegotiationList::youth ? view::youth_players(w) : view::players_in_talks(w, view::TalkKind::Purchase)) out.push_back(view::player_card(w, s.tables, p));
  return out;
}

// "My Team", "Other Teams" and "Youth Team": who is talked about, and beside the list the pages about the focused one.
class NegotiationListPage : public Page {
 public:
  NegotiationListPage(Pages& pages, CareerSession& session, const CareerScreens& contents, NegotiationList list, std::vector<view::PlayerCard> players, uint32_t now)
      : pages_(pages), s_(session), contents_(contents), list_(list), listed_(std::move(players)), players_(listed_),
        head_(screens::team_header(pages.lib(), view::team_id(view::manager_view(session.career.world).club), contents.club(view::manager_view(session.career.world).club))),
        view_(pages.lib(), now) { budgets_.emplace(budgets(pages_, s_, contents_)); rows(0, now); }

  void act(const MenuInput& in, uint32_t now) override {
    if (in.step) { if (view_.move(*in.step, now)) panel(); return; }
    if (in.turn) { const size_t n = negotiation_pages(list_); page_ = (page_ + (in.turn > 0 ? 1 : n - 1)) % n; panel(); return; }
    if (in.back) { pages_.close(now); return; }
    if (in.x) {
      open_sorting(pages_, sorting_, [this](Sorting chosen, uint32_t then) {
        sorting_ = chosen;
        players_ = listed_;
        sort_players(s_, players_, chosen);
        rows(0, then);
      }, now);
      return;
    }
    if (in.confirm) pages_.missing(s_.names.listed_player(s_.career.world, players_[view_.focus()].player.player));
  }
  ui::DrawList draw(uint32_t now, bool covered) const override {
    ui::DrawList out = head_.draw(now);
    for (ui::DrawList d : {view_.draw(now, nullptr, covered), budgets_->draw(now)}) out.insert(out.end(), std::make_move_iterator(d.begin()), std::make_move_iterator(d.end()));
    return out;
  }
  std::vector<ui::ButtonHint> hints() const override { return {{ui::kConfirmButton, pages_.text(kConfirm)}, {ui::kReturnButton, pages_.text(kReturn)}, {ui::kXButton, pages_.text(kSort)}}; }
  Behind behind() const override { return Behind::moving; }

 private:
  void rows(size_t focus, uint32_t now) {
    std::vector<screens::NegotiationRow> rows;
    for (const auto& p : players_) rows.push_back(negotiation_row(s_, list_, p));
    view_.rows(std::move(rows), focus, now);
    panel();
  }
  void panel() {
    NegotiationPanel p = negotiation_panel(pages_.lib(), s_, contents_, list_, players_[view_.focus()], page_);
    view_.page(p.page, std::move(p.title), page_ + 1, negotiation_pages(list_));
  }

  Pages& pages_;
  CareerSession& s_;
  const CareerScreens& contents_;
  NegotiationList list_;
  std::vector<view::PlayerCard> listed_, players_;   // in the list's own order, and as it is sorted
  Sorting sorting_;
  size_t page_ = 0;                                  // of the right part, from 0
  ui::Scene head_;
  screens::NegotiationView view_;
  std::optional<ui::Scene> budgets_;
};

class NegotiationsPage : public Page {
 public:
  NegotiationsPage(Pages& pages, CareerSession& session, const CareerScreens& contents, uint32_t now)
      : pages_(pages), s_(session), contents_(contents), tiles_(pages.lib(), ways(), 0, now) { again(now); }

  void act(const MenuInput& in, uint32_t now) override {
    if (in.step) { tiles_.move(*in.step, now); return; }
    if (in.back) { pages_.close(now); return; }
    if (!in.confirm) return;
    switch (tiles_.focus()) {
      case 0: open_list(NegotiationList::my_team, now); return;
      case 1: open_list(NegotiationList::other_teams, now); return;
      case 5: open_list(NegotiationList::youth, now); return;
      default: pages_.missing(pages_.text(ways()[tiles_.focus()].title));
    }
  }
  ui::DrawList draw(uint32_t now, bool) const override {
    ui::DrawList out = tiles_.draw(now), bar = budgets_->draw(now);
    out.insert(out.end(), std::make_move_iterator(bar.begin()), std::make_move_iterator(bar.end()));
    return out;
  }
  std::vector<ui::ButtonHint> hints() const override { return {{ui::kConfirmButton, pages_.text(kConfirm)}, {ui::kReturnButton, pages_.text(kReturn)}}; }
  void again(uint32_t) override { budgets_.emplace(budgets(pages_, s_, contents_)); }

 private:
  void open_list(NegotiationList list, uint32_t now) {
    auto players = players_of(s_, list);
    if (players.empty()) { pages_.ask({"", pages_.text(list == NegotiationList::other_teams ? kNoTalks : kNoPlayers), {{pages_.text(kOk)}}}, [](size_t, uint32_t) {}, 0, now); return; }
    pages_.open(std::make_shared<NegotiationListPage>(pages_, s_, contents_, list, std::move(players), now));
  }

  Pages& pages_;
  CareerSession& s_;
  const CareerScreens& contents_;
  screens::TilesView tiles_;
  std::optional<ui::Scene> budgets_;
};

}  // namespace

void open_negotiations(Pages& pages, CareerSession& session, const CareerScreens& contents, uint32_t now) {
  pages.open(std::make_shared<NegotiationsPage>(pages, session, contents, now));
}

}  // namespace pes::platform
