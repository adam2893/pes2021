#include "round_pages.h"

#include <algorithm>
#include <utility>

namespace pes::platform {
namespace {

using screens::RankingView;
using screens::ResultsView;
constexpr uint32_t kNext = 0x1B0000, kConfirm = 0x6C0023;   // texts of the game

// A page that only shows: every press of the button for "confirm" goes on.
template <class View>
class ShownPage : public Page {
 public:
  ShownPage(Pages& pages, ui::Scene head, View view, uint32_t hint, std::function<void(uint32_t)> on) : pages_(pages), head_(std::move(head)), view_(std::move(view)), hint_(hint), on_(std::move(on)) {}

  void act(const MenuInput& in, uint32_t now) override {
    if constexpr (requires { view_.move(*in.step); }) if (in.step && view_.move(*in.step)) return;
    if (!in.confirm) return;
    const auto on = on_;   // closing ends this page
    pages_.close(now);
    on(now);
  }
  ui::DrawList draw(uint32_t now, bool) const override {
    ui::DrawList out = head_.draw(now), page = view_.draw(now);
    out.insert(out.end(), page.begin(), page.end());
    return out;
  }
  std::vector<ui::ButtonHint> hints() const override { return {{ui::kConfirmButton, pages_.text(hint_)}}; }
  Behind behind() const override { return Behind::moving; }

 private:
  Pages& pages_;
  ui::Scene head_;
  View view_;
  uint32_t hint_;
  std::function<void(uint32_t)> on_;
};

}  // namespace

void open_round(Pages& pages, const CareerSession& session, const CareerScreens& contents, const ml::view::RoundView& round, std::function<void(uint32_t)> done, uint32_t now) {
  const auto head = [&session, competition = round.competition](ui::Library& l) {
    return screens::competition_header(l, session.names.competition_picture(competition), session.names.competition(competition));
  };
  std::function<void(uint32_t)> then = std::move(done);
  // The original's own page for the small table of a group is another one and not built yet (UI-P12).
  if (round.table.rows.size() > 6)
    then = [&pages, head, rows = contents.ranking(round.table), next = std::move(then)](uint32_t) {
      pages.open(std::make_shared<ShownPage<RankingView>>(pages, head(pages.lib()), RankingView(pages.lib(), rows), kConfirm, next));
    };
  const auto matches = contents.results(round);
  const std::string title = session.names.line(session.career.world, round.title, session.manager);
  // More than eight matches: page after page. How the original shows them is not known (UI-P12).
  for (size_t first = (std::max<size_t>(matches.size(), 1) - 1) / ResultsView::kMost * ResultsView::kMost;; first -= ResultsView::kMost) {
    const std::vector<ResultsView::Match> some(matches.begin() + long(first), matches.begin() + long(std::min(matches.size(), first + ResultsView::kMost)));
    then = [&pages, head, title, some, next = std::move(then)](uint32_t) {
      pages.open(std::make_shared<ShownPage<ResultsView>>(pages, head(pages.lib()), ResultsView(pages.lib(), title, some), kNext, next));
    };
    if (first == 0) break;
  }
  then(now);
}

}  // namespace pes::platform
