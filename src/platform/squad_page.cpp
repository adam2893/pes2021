#include "squad_page.h"

#include <algorithm>
#include <array>
#include <functional>
#include <iterator>
#include <utility>

#include "ml/career_view.h"
#include "ml/player_card.h"
#include "player_screens.h"
#include "screens/competition_pages.h"
#include "screens/sort_dialog_view.h"

namespace pes::platform {
namespace {

namespace view = ml::view;
using view::SquadOrder;

// Texts of the game.
constexpr uint32_t kConfirm = 0x6C0023, kReturn = 0x6C0029, kSort = 0x280066, kCategory = 0x33006D, kOrder = 0x33006E, kAscending = 0x33006F, kDescending = 0x330070;
constexpr uint32_t kListed = 0x226000F, kNickname = 0x1D0206, kRoleEffect = 0x1A0266, kCompare = 0x1D009A, kClear = 0x1D00E3, kNoNickname = 0x10E00A1, kOk = 0x6C0019;
constexpr std::array<std::pair<uint32_t, SquadOrder>, 9> kOrders{{   // as the dialog turns through them
    {0x33003D, SquadOrder::none}, {0x1901FD, SquadOrder::rating}, {0x1D00F0, SquadOrder::value}, {0x1D00C7, SquadOrder::contract}, {0x210000, SquadOrder::name},
    {0x330071, SquadOrder::nationality}, {0x230002, SquadOrder::height}, {0x1901FA, SquadOrder::age}, {0x330036, SquadOrder::position}}};

struct Sorting { size_t by = 0; bool ascending = false; };

class SortPage : public Page {
 public:
  SortPage(Pages& pages, Sorting at, std::function<void(Sorting, uint32_t)> taken, uint32_t now) : pages_(pages), taken_(std::move(taken)), view_(pages.lib(), pages.text(kSort), rows(pages, at), now) {}

  void act(const MenuInput& in, uint32_t now) override {
    if (in.step) { view_.move(*in.step, now); return; }
    if (in.back) { pages_.close(now); return; }
    if (!in.confirm || !view_.on_button()) return;
    const Sorting chosen{view_.at(0), view_.at(1) == 1};
    const auto taken = taken_;   // closing ends this page
    pages_.close(now);
    taken(chosen, now);
  }
  ui::DrawList draw(uint32_t now, bool) const override { return view_.draw(now); }
  std::vector<ui::ButtonHint> hints() const override { return {{ui::kReturnButton, pages_.text(kReturn)}}; }
  Behind behind() const override { return Behind::page; }

 private:
  static std::vector<screens::SortDialogView::Row> rows(const Pages& pages, Sorting at) {
    std::vector<std::string> words;
    for (const auto& [text, order] : kOrders) words.push_back(pages.text(text));
    return {{pages.text(kCategory), std::move(words), at.by}, {pages.text(kOrder), {pages.text(kDescending), pages.text(kAscending)}, at.ascending ? size_t(1) : 0}};
  }

  Pages& pages_;
  std::function<void(Sorting, uint32_t)> taken_;
  screens::SortDialogView view_;
};

class SquadPage : public Page {
 public:
  SquadPage(Pages& pages, const CareerSession& session, const CareerScreens& contents, uint32_t team, uint32_t now)
      : pages_(pages), s_(session), contents_(contents), squad_(view::squad_cards(session.career.world, session.tables, team)), players_(squad_),
        head_(screens::team_header(pages.lib(), view::team_id(team), contents.club(team))), list_(pages.lib(), squad_list_titles(session), now) { rows(now); }

  void act(const MenuInput& in, uint32_t now) override {
    if (in.step) { if (list_.move(*in.step, now)) panel(); return; }
    if (in.trigger) { list_.turn(in.trigger); return; }
    if (in.turn) { page_ = (page_ + (in.turn > 0 ? 1 : kPlayerPages - 1)) % kPlayerPages; panel(); return; }
    if (in.back) { pages_.close(now); return; }
    if (in.x) { sort(now); return; }
    if (players_.empty()) return;
    if (in.y && page_ == kRolePage) pages_.missing(pages_.text(kRoleEffect));
    if (in.confirm) menu(now);
  }
  ui::DrawList draw(uint32_t now, bool covered) const override {
    ui::DrawList out = head_.draw(now);
    const auto add = [&](ui::DrawList d) { out.insert(out.end(), std::make_move_iterator(d.begin()), std::make_move_iterator(d.end())); };
    add(list_.draw(now, nullptr, covered));
    if (panel_) add(panel_->draw(now));
    return out;
  }
  std::vector<ui::ButtonHint> hints() const override {
    std::vector<ui::ButtonHint> out{{ui::kConfirmButton, pages_.text(kConfirm)}, {ui::kReturnButton, pages_.text(kReturn)}, {ui::kXButton, pages_.text(kSort)}};
    if (page_ == kRolePage) out.push_back({ui::kYButton, pages_.text(kRoleEffect)});
    return out;
  }
  Behind behind() const override { return Behind::moving; }

 private:
  const view::PlayerCard& here() const { return players_[list_.focus()]; }

  void rows(uint32_t now) {
    std::vector<screens::PlayerListView::Row> rows;
    for (const auto& p : players_) rows.push_back(squad_row(s_, contents_, p));
    list_.rows(std::move(rows), now);
    panel();
  }
  void panel() {
    if (players_.empty()) return;
    PlayerPanel p = player_page(s_, contents_, here(), page_, other_ ? &*other_ : nullptr);
    // The original's frame stays empty: the career does not keep these values yet (register UI-P16).
    if (std::holds_alternative<screens::PlayerPageMissing>(p.page)) pages_.missing(p.title);
    panel_.emplace(screens::player_panel(pages_.lib(), p.page, std::move(p.title), page_ + 1, kPlayerPages, list_.panel()));
  }

  void sort(uint32_t now) {
    pages_.open(std::make_shared<SortPage>(pages_, sorting_, [this](Sorting chosen, uint32_t then) {
      sorting_ = chosen;
      players_ = squad_;
      view::sort_squad(players_, kOrders[chosen.by].second, chosen.ascending, [this](uint32_t p) { return s_.names.listed_player(s_.career.world, p); });
      rows(then);
    }, now));
  }

  void menu(uint32_t now) {
    static constexpr std::array<uint32_t, 5> kEntries{kListed, kNickname, kRoleEffect, kCompare, kClear};
    screens::Question q;
    q.title = s_.names.listed_player(s_.career.world, here().player.player);
    for (const uint32_t e : kEntries) q.answers.push_back({pages_.text(e)});
    pages_.ask(std::move(q), [this](size_t answer, uint32_t then) {
      if (answer >= kEntries.size()) return;
      switch (kEntries[answer]) {
        case kNickname: pages_.ask({"", pages_.text(kNoNickname), {{pages_.text(kOk)}}}, [](size_t, uint32_t) {}, 0, then); return;   // the career gives no nicknames yet
        case kCompare: compare(here()); return;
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
  std::vector<view::PlayerCard> squad_, players_;   // in the club's own order, and as it is sorted
  std::optional<view::PlayerCard> other_;           // the one the others are compared with
  Sorting sorting_;
  size_t page_ = 0;                                 // of the panel
  ui::Scene head_;
  screens::PlayerListView list_;
  std::optional<ui::Scene> panel_;
};

}  // namespace

void open_squad_list(Pages& pages, const CareerSession& session, const CareerScreens& contents, uint32_t now) {
  const uint32_t club = view::manager_view(session.career.world).club;
  if (club != view::kNoTeam) pages.open(std::make_shared<SquadPage>(pages, session, contents, club, now));
}

}  // namespace pes::platform
