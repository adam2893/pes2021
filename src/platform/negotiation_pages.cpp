#include "negotiation_pages.h"

#include <algorithm>
#include <iterator>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include "club_pages.h"
#include "ml/career_view.h"
#include "ml/negotiation_view.h"
#include "ml/player_card.h"
#include "negotiation_actions.h"
#include "negotiation_screens.h"
#include "player_screens.h"
#include "screens/competition_pages.h"
#include "screens/tiles_view.h"
#include "scouting_pages.h"
#include "search_pages.h"
#include "sort_page.h"
#include "squad_page.h"

namespace pes::platform {
namespace {

namespace view = ml::view;

constexpr uint32_t kConfirm = 0x6C0023, kReturn = 0x6C0029, kSort = 0x280066, kNoPlayers = 13500685, kNoTalks = 17694940, kNoneListed = 17891513, kOk = 0x6C0019;   // texts of the game

// The program's own table (0x140B6C660), in its order.
const std::vector<screens::Tile>& ways() {
  static const std::vector<screens::Tile> all{{1900713, 17891584, "icon_myTeam"}, {1704548, 17891585, "icon_otherTeam"},       {1901117, 18219685, "icon_scout"},
                                              {3342419, 18219684, "icon_search"}, {42008743, 18219687, "icon_favoritePlayer"}, {1638887, 18219723, "icon_youthTeam"}};
  return all;
}

// The players of a list, in the order it begins with.
std::vector<view::PlayerCard> players_of(const CareerSession& s, NegotiationList list) {
  const ml::World& w = s.career.world;
  if (view::manager_view(w).club == view::kNoTeam) return {};
  std::vector<view::PlayerCard> out;
  for (const uint32_t p : view::negotiation_players(w, list)) out.push_back(view::player_card(w, s.tables, p));
  return out;
}

// "My Team", "Other Teams" and "Youth Team": who is talked about, and beside the list the pages about the focused one.
class NegotiationListPage : public Page {
 public:
  NegotiationListPage(Pages& pages, CareerSession& session, const CareerScreens& contents, NegotiationList list, std::vector<view::PlayerCard> players, std::function<void(uint32_t)> day_over, uint32_t now)
      : pages_(pages), s_(session), contents_(contents), list_(list), listed_(std::move(players)), players_(listed_), day_over_(std::move(day_over)),
        head_(club_head(pages, session, contents)),
        view_(pages.lib(), now) { budgets_.emplace(budgets(pages_.lib(), s_, contents_)); rows(0, now); }

  void act(const MenuInput& in, uint32_t now) override {
    if (in.step) {
      const size_t left = view_.focus();
      if (view_.move(*in.step, now)) { seen(left); panel(); }
      return;
    }
    if (in.turn) { const size_t n = negotiation_pages(list_); page_ = (page_ + (in.turn > 0 ? 1 : n - 1)) % n; panel(); return; }
    if (in.back) { seen(view_.focus()); pages_.close(now); return; }
    if (in.x) {
      pages_.own_sound(kPopUp);
      open_sorting(pages_, sorting_, [this](Sorting chosen, uint32_t then) {
        sorting_ = chosen;
        sorted_ = true;
        players_ = listed_;
        sort_players(s_, players_, chosen);
        rows(0, then);
      }, now);
      return;
    }
    if (in.confirm) open_player_menu(pages_, s_, contents_, list_, players_[view_.focus()].player.player, {[this](uint32_t then) { fresh(then); }, day_over_}, now);
  }
  ui::DrawList draw(uint32_t now, bool covered) const override {
    ui::DrawList out = view_.draw(now, nullptr, covered), budgets = budgets_->draw(now);
    out.insert(out.end(), std::make_move_iterator(budgets.begin()), std::make_move_iterator(budgets.end()));
    return out;
  }
  ui::DrawList head(uint32_t now) const override { return head_.draw(now); }
  const menu::HelpTopic* help() const override { return list_ == NegotiationList::youth ? &menu::page_help::kYouthTeam : nullptr; }
  std::vector<ui::ButtonHint> hints() const override { return {{ui::kConfirmButton, pages_.text(kConfirm)}, {ui::kReturnButton, pages_.text(kReturn)}, {ui::kXButton, pages_.text(kSort)}}; }
  Behind behind() const override { return Behind::moving; }

 private:
  // The focus leaves a player, or the page closes on him (0x140B4FF10, 0x140B4E950).
  void seen(size_t row) { std::erase(s_.career.world.deals.unseen, players_[row].player.player); }
  // Something was done about the focused player: the list again, with the focus on him or, if he has left it, on the one in his place.
  void fresh(uint32_t now) {
    const uint32_t player = players_[view_.focus()].player.player;
    const size_t place = view_.focus();
    listed_ = players_of(s_, list_);
    if (listed_.empty()) { pages_.close(now); return; }
    players_ = listed_;
    if (sorted_) sort_players(s_, players_, sorting_);
    const auto at = std::find_if(players_.begin(), players_.end(), [&](const view::PlayerCard& p) { return p.player.player == player; });
    budgets_.emplace(budgets(pages_.lib(), s_, contents_));
    rows(at != players_.end() ? size_t(at - players_.begin()) : std::min(place, players_.size() - 1), now);
  }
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
  std::function<void(uint32_t)> day_over_;
  Sorting sorting_;
  bool sorted_ = false;
  size_t page_ = 0;                                  // of the right part, from 0
  ui::Scene head_;
  screens::NegotiationView view_;
  std::optional<ui::Scene> budgets_;
};

class NegotiationsPage : public Page {
 public:
  NegotiationsPage(Pages& pages, CareerSession& session, const CareerScreens& contents, std::function<void(uint32_t)> day_over, uint32_t now)
      : pages_(pages), s_(session), contents_(contents), day_over_(std::move(day_over)), tiles_(pages.lib(), screens::TilesView::negotiations, ways(), 0, now) { again(now); }

  void act(const MenuInput& in, uint32_t now) override {
    if (in.step) { tiles_.move(*in.step, now); return; }
    if (in.back) { pages_.close(now); return; }
    if (!in.confirm) return;
    switch (tiles_.focus()) {
      case 0: open_list(NegotiationList::my_team, now); return;
      case 1: open_list(NegotiationList::other_teams, now); return;
      case 2: open_scouting(pages_, s_, contents_, day_over_, now); return;
      case 3: open_search(pages_, s_, contents_, day_over_, now); return;
      case 4:
        if (view::listed_players(s_.career.world).empty()) tell(kNoneListed, now);
        else open_listed_players(pages_, s_, contents_, day_over_, now);
        return;
      case 5: open_list(NegotiationList::youth, now); return;
      default: return;
    }
  }
  ui::DrawList draw(uint32_t now, bool) const override {
    ui::DrawList out = tiles_.draw(now), bar = budgets_->draw(now);
    out.insert(out.end(), std::make_move_iterator(bar.begin()), std::make_move_iterator(bar.end()));
    return out;
  }
  std::vector<ui::ButtonHint> hints() const override { return {{ui::kConfirmButton, pages_.text(kConfirm)}, {ui::kReturnButton, pages_.text(kReturn)}}; }
  void again(uint32_t) override {
    budgets_.emplace(budgets(pages_.lib(), s_, contents_));
    const view::Unseen u = view::unseen(s_.career.world);
    tiles_.mark(0, u.my_team);
    tiles_.mark(1, u.other_teams);
    tiles_.mark(2, u.scouting);
    tiles_.mark(5, u.youth);
  }

 private:
  void tell(uint32_t text, uint32_t now) { pages_.ask({"", pages_.text(text), {{pages_.text(kOk)}}}, [](size_t, uint32_t) {}, 0, now); }
  void open_list(NegotiationList list, uint32_t now) {
    auto players = players_of(s_, list);
    if (players.empty()) { tell(list == NegotiationList::other_teams ? kNoTalks : kNoPlayers, now); return; }
    pages_.open(std::make_shared<NegotiationListPage>(pages_, s_, contents_, list, std::move(players), day_over_, now));
  }

  Pages& pages_;
  CareerSession& s_;
  const CareerScreens& contents_;
  std::function<void(uint32_t)> day_over_;
  screens::TilesView tiles_;
  std::optional<ui::Scene> budgets_;
};

}  // namespace

void open_negotiations(Pages& pages, CareerSession& session, const CareerScreens& contents, std::function<void(uint32_t now)> day_over, uint32_t now) {
  pages.open(std::make_shared<NegotiationsPage>(pages, session, contents, std::move(day_over), now));
}

}  // namespace pes::platform
