#include "round_pages.h"

#include <algorithm>
#include <optional>
#include <utility>

namespace pes::platform {
namespace {

using screens::RankingView;
using screens::ResultsView;
constexpr size_t kGroup = 6;   // teams: the original's own page for the small table of a group is another one and not built yet (UI-P12)
constexpr uint32_t kNext = 0x1B0000, kConfirm = 0x6C0023, kReturn = 0x6C0029;   // texts of the game

// A page that only shows: every press of its one button goes on.
template <class View>
class ShownPage : public Page {
 public:
  ShownPage(Pages& pages, ui::Scene head, View view, uint32_t hint, std::function<void(uint32_t)> on, bool back = false) : pages_(pages), head_(std::move(head)), view_(std::move(view)), hint_(hint), on_(std::move(on)), back_(back) {}

  void act(const MenuInput& in, uint32_t now) override {
    if constexpr (requires { view_.move(*in.step); }) if (in.step && view_.move(*in.step)) return;
    if (!(back_ ? in.back : in.confirm)) return;
    const auto on = on_;   // closing ends this page
    pages_.close(now);
    on(now);
  }
  ui::DrawList draw(uint32_t now, bool) const override {
    ui::DrawList out = head_.draw(now), page = view_.draw(now);
    out.insert(out.end(), page.begin(), page.end());
    return out;
  }
  std::vector<ui::ButtonHint> hints() const override { return {{back_ ? ui::kReturnButton : ui::kConfirmButton, pages_.text(hint_)}}; }
  Behind behind() const override { return Behind::moving; }

 private:
  Pages& pages_;
  ui::Scene head_;
  View view_;
  uint32_t hint_;
  std::function<void(uint32_t)> on_;
  bool back_;   // its button is the one for "return"
};

class FixturesPage : public Page {
 public:
  FixturesPage(Pages& pages, ui::Scene head, std::string title, std::vector<ResultsView::Match> matches)
      : pages_(pages), head_(std::move(head)), title_(std::move(title)), matches_(std::move(matches)) { show(); }

  void act(const MenuInput& in, uint32_t now) override {
    if (in.back) { pages_.close(now); return; }
    const size_t to = in.turn > 0 ? std::min(page_ + 1, count() - 1) : in.turn < 0 && page_ ? page_ - 1 : page_;
    if (to != page_) { page_ = to; show(); }
  }
  ui::DrawList draw(uint32_t now, bool) const override {
    ui::DrawList out = head_.draw(now), page = view_->draw(now);
    out.insert(out.end(), page.begin(), page.end());
    return out;
  }
  std::vector<ui::ButtonHint> hints() const override { return {{ui::kReturnButton, pages_.text(kReturn)}}; }
  Behind behind() const override { return Behind::moving; }

 private:
  static constexpr size_t kMost = ResultsView::kMostTurned;
  size_t count() const { return (std::max<size_t>(matches_.size(), 1) + kMost - 1) / kMost; }
  void show() {
    const auto first = matches_.begin() + long(page_ * kMost);
    std::optional<ResultsView::Turned> turned;
    if (count() > 1) turned = {page_ + 1, count()};
    view_.emplace(pages_.lib(), title_, std::vector<ResultsView::Match>(first, first + long(std::min(kMost, matches_.size() - page_ * kMost))), turned);
  }

  Pages& pages_;
  ui::Scene head_;
  std::string title_;
  std::vector<ResultsView::Match> matches_;
  size_t page_ = 0;
  std::optional<ResultsView> view_;
};

}  // namespace

void open_fixtures(Pages& pages, const CareerSession& session, const CareerScreens& contents, const ml::view::RoundView& round) {
  pages.open(std::make_shared<FixturesPage>(pages, screens::competition_header(pages.lib(), session.names.competition_picture(round.competition), session.names.competition(round.competition)),
                                            session.names.line(session.career.world, round.title, session.manager), contents.results(round)));
}

bool open_table(Pages& pages, const CareerSession& session, const CareerScreens& contents, int competition) {
  const ml::view::TableView table = ml::view::table_view(session.career.world, competition);
  if (table.rows.size() <= kGroup) return false;
  pages.open(std::make_shared<ShownPage<RankingView>>(pages, screens::competition_header(pages.lib(), session.names.competition_picture(competition), session.names.competition(competition)),
                                                      RankingView(pages.lib(), contents.ranking(table)), kReturn, [](uint32_t) {}, true));
  return true;
}

void open_round(Pages& pages, const CareerSession& session, const CareerScreens& contents, const ml::view::RoundView& round, std::function<void(uint32_t)> done, uint32_t now) {
  const auto head = [&session, competition = round.competition](ui::Library& l) {
    return screens::competition_header(l, session.names.competition_picture(competition), session.names.competition(competition));
  };
  std::function<void(uint32_t)> then = std::move(done);
  if (round.table.rows.size() > kGroup)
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
