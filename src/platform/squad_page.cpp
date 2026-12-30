#include "squad_page.h"

#include <algorithm>
#include <array>
#include <functional>
#include <iterator>
#include <utility>

#include "ml/career_view.h"
#include "ml/player_card.h"
#include "ml/user_offer.h"
#include "negotiation_screens.h"
#include "player_screens.h"
#include "screens/competition_pages.h"
#include "sort_page.h"

namespace pes::platform {
namespace {

namespace view = ml::view;

// Texts of the game.
constexpr uint32_t kConfirm = 0x6C0023, kReturn = 0x6C0029, kSort = 0x280066;
constexpr uint32_t kListed = 0x226000F, kNickname = 0x1D0206, kRoleEffect = 0x1A0266, kCompare = 0x1D009A, kClear = 0x1D00E3, kNoNickname = 0x10E00A1, kOk = 0x6C0019;
using Taken = std::function<void(uint32_t player, uint32_t now)>;

class SquadPage : public Page {
 public:
  // `taken`: the list is the choice of a player for an offer (kNoExchange: nobody, the first row); else the club's squad list.
  SquadPage(Pages& pages, const CareerSession& session, const CareerScreens& contents, uint32_t team, std::vector<view::PlayerCard> squad, Taken taken, uint32_t now)
      : pages_(pages), s_(session), contents_(contents), taken_(std::move(taken)), squad_(std::move(squad)), players_(squad_),
        head_(screens::team_header(pages.lib(), view::team_id(team), contents.club(team))), list_(pages.lib(), squad_list_titles(session), !taken_, now) {
    if (taken_) budgets_.emplace(budgets(pages.lib(), session, contents));
    rows(now);
  }

  void act(const MenuInput& in, uint32_t now) override {
    if (in.step) { if (list_.move(*in.step, now)) panel(); return; }
    if (in.trigger) { list_.turn(in.trigger); return; }
    if (in.turn) { page_ = (page_ + (in.turn > 0 ? 1 : kPlayerPages - 1)) % kPlayerPages; panel(); return; }
    if (in.back) { pages_.close(now); return; }
    if (in.x) { sort(now); return; }
    if (taken_ && in.confirm) { take(now); return; }
    if (!here()) return;
    if (in.y && page_ == kRolePage) pages_.missing(pages_.text(kRoleEffect));
    if (in.confirm) menu(now);
  }
  ui::DrawList draw(uint32_t now, bool covered) const override {
    ui::DrawList out = head_.draw(now);
    const auto add = [&](ui::DrawList d) { out.insert(out.end(), std::make_move_iterator(d.begin()), std::make_move_iterator(d.end())); };
    if (budgets_) add(budgets_->draw(now));
    add(list_.draw(now, nullptr, covered));
    if (panel_) add(panel_->draw(now));
    return out;
  }
  std::vector<ui::ButtonHint> hints() const override {
    std::vector<ui::ButtonHint> out{{ui::kConfirmButton, pages_.text(kConfirm)}, {ui::kReturnButton, pages_.text(kReturn)}, {ui::kXButton, pages_.text(kSort)}};
    if (here() && page_ == kRolePage) out.push_back({ui::kYButton, pages_.text(kRoleEffect)});
    return out;
  }
  Behind behind() const override { return Behind::moving; }

 private:
  // The player with the focus; null on the row for nobody.
  const view::PlayerCard* here() const {
    const size_t row = list_.focus(), nobody = taken_ ? 1 : 0;
    return row < nobody || row - nobody >= players_.size() ? nullptr : &players_[row - nobody];
  }
  void take(uint32_t now) {   // 0x140C7AFD0, kind 11
    const uint32_t player = here() ? here()->player.player : ml::kNoExchange;
    if (here())
      if (const ml::ExchangeRefusal no = ml::exchange_refusal(s_.career.world, player); no.why) {
        std::string text;
        for (const uint32_t t : no.texts) text += (text.empty() ? "" : "\n") + pages_.text(t);
        if (text.empty()) pages_.notice(no.why);
        else pages_.ask({"", std::move(text), {{pages_.text(kOk)}}}, [](size_t, uint32_t) {}, 0, now);
        return;
      }
    const Taken taken = std::move(taken_);   // the page is gone after the next line
    pages_.close(now);
    taken(player, now);
  }

  void rows(uint32_t now) {
    std::vector<screens::PlayerListView::Row> rows;
    if (taken_) rows.emplace_back().nobody = true;
    for (const auto& p : players_) rows.push_back(squad_row(s_, contents_, p));
    list_.rows(std::move(rows), now);
    panel();
  }
  void panel() {
    if (!here()) { panel_.reset(); return; }
    PlayerPanel p = player_page(s_, contents_, *here(), page_, other_ ? &*other_ : nullptr);
    // The original's frame stays empty: the career does not keep these values yet (register UI-P16).
    if (std::holds_alternative<screens::PlayerPageMissing>(p.page)) pages_.missing(p.title);
    panel_.emplace(screens::player_panel(pages_.lib(), p.page, std::move(p.title), page_ + 1, kPlayerPages, list_.panel()));
  }

  void sort(uint32_t now) {
    open_sorting(pages_, sorting_, [this](Sorting chosen, uint32_t then) {
      sorting_ = chosen;
      players_ = squad_;
      sort_players(s_, players_, chosen);
      rows(then);
    }, now);
  }

  void menu(uint32_t now) {
    static constexpr std::array<uint32_t, 5> kEntries{kListed, kNickname, kRoleEffect, kCompare, kClear};
    screens::Question q;
    q.title = s_.names.listed_player(s_.career.world, here()->player.player);
    for (const uint32_t e : kEntries) q.answers.push_back({pages_.text(e)});
    pages_.ask(std::move(q), [this](size_t answer, uint32_t then) {
      if (answer >= kEntries.size()) return;
      switch (kEntries[answer]) {
        case kNickname: pages_.ask({"", pages_.text(kNoNickname), {{pages_.text(kOk)}}}, [](size_t, uint32_t) {}, 0, then); return;   // the career gives no nicknames yet
        case kCompare: compare(*here()); return;
        case kClear: compare({}); return;
        default: pages_.missing(pages_.text(kEntries[answer])); return;
      }
    }, kEntries.size(), now);
  }
  void compare(std::optional<view::PlayerCard> with) {
    other_ = std::move(with);
    list_.compare(other_ ? std::optional(squad_row(s_, contents_, *other_)) : std::nullopt);
    panel();
  }

  Pages& pages_;
  const CareerSession& s_;
  const CareerScreens& contents_;
  Taken taken_;
  std::vector<view::PlayerCard> squad_, players_;   // in the club's own order, and as it is sorted
  std::optional<view::PlayerCard> other_;           // the one the others are compared with
  Sorting sorting_;
  size_t page_ = 0;                                 // of the panel
  ui::Scene head_;
  std::optional<ui::Scene> budgets_;                // beside the choice for an offer
  screens::PlayerListView list_;
  std::optional<ui::Scene> panel_;
};

}  // namespace

void open_squad_list(Pages& pages, const CareerSession& session, const CareerScreens& contents, uint32_t now) {
  const uint32_t club = view::manager_view(session.career.world).club;
  if (club != view::kNoTeam) pages.open(std::make_shared<SquadPage>(pages, session, contents, club, view::squad_cards(session.career.world, session.tables, club), nullptr, now));
}

void open_exchange_list(Pages& pages, const CareerSession& session, const CareerScreens& contents, Taken taken, uint32_t now) {
  const uint32_t club = view::manager_view(session.career.world).club;
  if (club == view::kNoTeam) return;
  std::vector<view::PlayerCard> own = view::squad_cards(session.career.world, session.tables, club);
  std::erase_if(own, [&](const view::PlayerCard& p) { return ml::on_loan(session.career.world.players[p.player.player]); });   // 0x141520CB0, kind 11
  pages.open(std::make_shared<SquadPage>(pages, session, contents, club, std::move(own), std::move(taken), now));
}

}  // namespace pes::platform
