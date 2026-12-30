#include "negotiation_pages.h"

#include <iterator>
#include <memory>
#include <optional>
#include <vector>

#include "ml/career_view.h"
#include "player_screens.h"
#include "screens/tiles_view.h"

namespace pes::platform {
namespace {

constexpr uint32_t kConfirm = 0x6C0023, kReturn = 0x6C0029, kTransferBudget = 1639046, kSalaryBudget = 1639047;   // texts of the game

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

class NegotiationsPage : public Page {
 public:
  NegotiationsPage(Pages& pages, CareerSession& session, const CareerScreens& contents, uint32_t now)
      : pages_(pages), s_(session), contents_(contents), tiles_(pages.lib(), ways(), 0, now) { again(now); }

  void act(const MenuInput& in, uint32_t now) override {
    if (in.step) { tiles_.move(*in.step, now); return; }
    if (in.back) { pages_.close(now); return; }
    if (in.confirm) pages_.missing(pages_.text(ways()[tiles_.focus()].title));
  }
  ui::DrawList draw(uint32_t now, bool) const override {
    ui::DrawList out = tiles_.draw(now), bar = budgets_->draw(now);
    out.insert(out.end(), std::make_move_iterator(bar.begin()), std::make_move_iterator(bar.end()));
    return out;
  }
  std::vector<ui::ButtonHint> hints() const override { return {{ui::kConfirmButton, pages_.text(kConfirm)}, {ui::kReturnButton, pages_.text(kReturn)}}; }
  void again(uint32_t) override { budgets_.emplace(budgets(pages_, s_, contents_)); }

 private:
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
