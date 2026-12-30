#include "club_pages.h"

#include <iterator>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "ml/career_view.h"
#include "ml/shirt_numbers.h"
#include "screens/club_pages_view.h"
#include "screens/competition_pages.h"

namespace pes::platform {
namespace {

namespace view = ml::view;

// Texts of the game.
constexpr uint32_t kConfirm = 0x6C0023, kReturn = 0x6C0029, kCancel = 7077928, kPlayerInfo = 1704102;

class ShirtNumbersPage : public Page {
 public:
  ShirtNumbersPage(Pages& pages, CareerSession& session, const CareerScreens& contents, uint32_t now)
      : pages_(pages), s_(session), head_(club_head(pages, session, contents)), view_(pages.lib(), holders(), now) {}

  void act(const MenuInput& in, uint32_t now) override {
    if (in.step) { view_.move(*in.step, now); return; }
    if (in.turn) { view_.turn(in.turn, now); return; }
    if (in.back) {
      if (view_.picked()) view_.pick(0, now);
      else pages_.close(now);
      return;
    }
    if (in.x) { if (players_.contains(view_.number())) pages_.missing(pages_.text(kPlayerInfo)); return; }
    if (!in.confirm || !view_.can_confirm()) return;
    if (!view_.picked()) { view_.pick(view_.number(), now); return; }
    exchange(view_.picked(), view_.number(), now);
  }
  ui::DrawList draw(uint32_t now, bool) const override {
    ui::DrawList out = head_.draw(now), page = view_.draw(now);
    out.insert(out.end(), std::make_move_iterator(page.begin()), std::make_move_iterator(page.end()));
    return out;
  }
  std::vector<ui::ButtonHint> hints() const override {
    std::vector<ui::ButtonHint> out;
    if (view_.can_confirm()) out.push_back({ui::kConfirmButton, pages_.text(kConfirm)});
    out.push_back({ui::kReturnButton, pages_.text(view_.picked() ? kCancel : kReturn)});
    if (players_.contains(view_.number())) out.push_back({ui::kXButton, pages_.text(kPlayerInfo)});
    return out;
  }
  Behind behind() const override { return Behind::moving; }

 private:
  std::map<uint16_t, screens::ShirtNumbersView::Holder> holders() {
    const ml::World& w = s_.career.world;
    std::map<uint16_t, screens::ShirtNumbersView::Holder> out;
    players_.clear();
    for (const view::PlayerView& p : view::squad_view(w, s_.tables.development, view::manager_view(w).club)) {
      const uint16_t number = w.players[p.player].shirt;
      players_[number] = p.player;
      out[number] = {int(p.position), s_.names.listed_player(w, p.player)};
    }
    return out;
  }
  // What the two places hold changes sides, at once (0x140B7F4E0).
  void exchange(uint16_t from, uint16_t to, uint32_t now) {
    const auto a = players_.find(from), b = players_.find(to);
    if (a != players_.end() || b != players_.end()) {
      if (a != players_.end()) ml::change_shirt(s_.career.world, a->second, to);
      else ml::change_shirt(s_.career.world, b->second, from);
      s_.unsaved = true;
    }
    view_.pick(0, now);
    view_.holders(holders(), now);
  }

  Pages& pages_;
  CareerSession& s_;
  std::map<uint16_t, uint32_t> players_;   // who has a number
  ui::Scene head_;
  screens::ShirtNumbersView view_;
};

}  // namespace

ui::Scene club_head(Pages& pages, const CareerSession& session, const CareerScreens& contents) {
  const uint32_t team = view::manager_view(session.career.world).club;
  return screens::team_header(pages.lib(), view::team_id(team), contents.club(team));
}

void open_shirt_numbers(Pages& pages, CareerSession& session, const CareerScreens& contents, uint32_t now) {
  if (session.career.world.user_team()) pages.open(std::make_shared<ShirtNumbersPage>(pages, session, contents, now));
}

}  // namespace pes::platform
