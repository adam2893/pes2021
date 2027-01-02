#include "knockout_pages.h"

#include <optional>
#include <utility>

#include "ml/knockout_view.h"

namespace pes::platform {
namespace {

namespace view = ml::view;
using screens::ResultsView;
using screens::TournamentView;
constexpr uint32_t kReturn = 0x6C0029, kNext = 0x1B0000, kFirstRound = 1639025, kFromSecond = 1639026;   // texts of the game

size_t turned(size_t page, int turn, size_t count) { return (page + count + size_t(turn > 0 ? 1 : count - 1)) % count; }   // from the last one to the first

struct ResultsPage { std::string title; std::vector<ResultsView::Match> matches; };

class RoundsPage : public HeadedPage {
 public:
  RoundsPage(Pages& pages, ui::PageHead head, std::vector<ResultsPage> rounds, size_t first) : HeadedPage(std::move(head)), pages_(pages), rounds_(std::move(rounds)), page_(first) { show(); }

  void act(const MenuInput& in, uint32_t now) override {
    if (in.back) { pages_.close(now); return; }
    if (in.turn && rounds_.size() > 1) page_ = turned(page_, in.turn, rounds_.size()), show();
  }
  ui::DrawList draw(uint32_t now, bool) const override { return view_->draw(now); }
  std::vector<ui::ButtonHint> hints() const override { return {{ui::kReturnButton, pages_.text(kReturn)}}; }

 private:
  void show() {
    std::optional<ResultsView::Turned> which;
    if (rounds_.size() > 1) which = {page_ + 1, rounds_.size()};
    view_.emplace(pages_.lib(), rounds_[page_].title, rounds_[page_].matches, which);
  }

  Pages& pages_;
  std::vector<ResultsPage> rounds_;
  size_t page_;
  std::optional<ResultsView> view_;
};

// The tree; a competition with more clubs than it has places for tells its first round on pages before it. Only those have the competition's head.
class TreePage : public HeadedPage {
 public:
  TreePage(Pages& pages, ui::PageHead head, std::vector<ResultsPage> before, TournamentView::Contents tree, size_t first, std::function<void(uint32_t)> done)
      : HeadedPage(std::move(head)), pages_(pages), done_(std::move(done)), before_(std::move(before)), tree_(std::move(tree)), page_(first) {
    tree_.page = tree_.pages = before_.size() + 1;
    show();
  }

  void act(const MenuInput& in, uint32_t now) override {
    if (done_ ? in.confirm : in.back) {
      const auto done = done_;   // closing ends this page
      pages_.close(now);
      if (done) done(now);
      return;
    }
    if (in.turn && !before_.empty()) page_ = turned(page_, in.turn, before_.size() + 1), show();
  }
  ui::DrawList draw(uint32_t now, bool) const override { return drawn_ ? drawn_->draw(now) : round_->draw(now); }
  std::vector<ui::ButtonHint> hints() const override { return {done_ ? ui::ButtonHint{ui::kConfirmButton, pages_.text(kNext)} : ui::ButtonHint{ui::kReturnButton, pages_.text(kReturn)}}; }
  Behind behind() const override { return Behind::moving; }
  ui::DrawList head(uint32_t now) const override { return drawn_ ? ui::DrawList{} : HeadedPage::head(now); }
  std::shared_ptr<const ui::Scene> backdrop() const override { return drawn_ ? nullptr : HeadedPage::backdrop(); }
  bool european() const override { return !drawn_ && HeadedPage::european(); }

 private:
  void show() {
    drawn_.reset();
    round_.reset();
    if (page_ == before_.size()) drawn_.emplace(pages_.lib(), tree_);
    else round_.emplace(pages_.lib(), before_[page_].title, before_[page_].matches, ResultsView::Turned{page_ + 1, before_.size() + 1});
  }

  Pages& pages_;
  std::function<void(uint32_t)> done_;
  std::vector<ResultsPage> before_;
  TournamentView::Contents tree_;
  size_t page_;
  std::optional<TournamentView> drawn_;
  std::optional<ResultsView> round_;
};

bool open_rounds(Pages& pages, const CareerSession& s, const CareerScreens& contents, const view::RoundsView& rounds, ui::PageHead head) {
  if (rounds.pages.empty()) return false;
  std::vector<ResultsPage> shown;
  for (const auto& p : rounds.pages) shown.push_back({s.names.line(s.career.world, p.title, s.manager), contents.results(p.ties)});
  pages.open(std::make_shared<RoundsPage>(pages, std::move(head), std::move(shown), rounds.opens));
  return true;
}

}  // namespace

bool open_playoffs(Pages& pages, const CareerSession& session, const CareerScreens& contents, const view::ListedCompetition& c, ui::PageHead head) {
  return open_rounds(pages, session, contents, view::playoff_rounds(session.career.world, c), std::move(head));
}

bool open_knockout(Pages& pages, const CareerSession& session, const CareerScreens& contents, const view::ListedCompetition& c, const screens::CompetitionName& shown, std::function<void(uint32_t)> done) {
  ui::PageHead head = screens::competition_head(pages.lib(), shown.competition, shown.name);
  if (!view::shown_as_tree(session.career.world, c)) return !done && open_rounds(pages, session, contents, view::knockout_rounds(session.career.world, c), std::move(head));
  const view::TreeView tree = view::tree_view(session.career.world, c);
  if (TournamentView::places(tree.teams.size()).empty()) return false;
  TournamentView::Contents drawn = contents.tree(tree);
  std::vector<ResultsPage> before;
  for (const auto& ties : tree.first_round) {
    ResultsPage& page = before.emplace_back(ResultsPage{session.names.text(kFirstRound, {shown.name}), contents.results(ties)});
    // The original's: on these two pages a match that went to penalties is told as it stood after 90 minutes (0x140CA7C20).
    for (size_t i = 0; i < ties.size(); ++i)
      if (const view::TieView& t = ties[i]; !t.two_legs && t.end == view::TieView::End::penalties)
        page.matches[i].goals = {std::to_string(t.total()[0] - t.extra[0]), std::to_string(t.total()[1] - t.extra[1])};
  }
  if (!before.empty()) drawn.title = session.names.text(kFromSecond, {shown.name});
  pages.open(std::make_shared<TreePage>(pages, std::move(head), std::move(before), std::move(drawn), tree.opens, std::move(done)));
  return true;
}

}  // namespace pes::platform
