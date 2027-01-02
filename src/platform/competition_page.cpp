#include "competition_page.h"

#include <algorithm>
#include <utility>

#include "award_pages.h"
#include "knockout_pages.h"
#include "ml/competition_view.h"
#include "round_pages.h"
#include "rules_page.h"

namespace pes::platform {
namespace {

namespace view = ml::view;
constexpr uint32_t kConfirm = 0x6C0023, kReturn = 0x6C0029;   // texts of the game

std::vector<ui::ButtonHint> both_hints(const Pages& pages) { return {{ui::kConfirmButton, pages.text(kConfirm)}, {ui::kReturnButton, pages.text(kReturn)}}; }

// What follows what is the original's (its flow files CmnCompeInfoMenu, CmnCompeSelectMenu, CmnPostCompeMenuReturn): from a table back to this list.
class CompetitionPage : public Page {
 public:
  CompetitionPage(Pages& pages, const CareerSession& session, const CareerScreens& contents, std::vector<view::ListedCompetition> list, uint32_t now)
      : pages_(pages), s_(session), contents_(contents), list_(std::move(list)), names_(contents.competitions(list_)),
        view_(pages.lib(), names_, now) { teams(); }

  void act(const MenuInput& in, uint32_t now) override {
    if (in.step && view_.move(*in.step, now)) { teams(); return; }
    if (in.turn && view_.turn(in.turn)) return;
    if (in.back) { pages_.close(now); return; }
    if (in.confirm && !list_.empty()) ask(now);
  }
  ui::DrawList draw(uint32_t now, bool covered) const override { return view_.draw(now, nullptr, covered); }
  std::vector<ui::ButtonHint> hints() const override { return both_hints(pages_); }

 private:
  const view::ListedCompetition& here() const { return list_[view_.focus()]; }
  void teams() { if (!list_.empty()) view_.teams(contents_.teams(view::competition_teams(s_.career.world, here()))); }

  bool open(const view::CompetitionEntry& entry, uint32_t now) {
    using To = view::CompetitionPage;
    const ml::World& w = s_.career.world;
    const screens::CompetitionName& name = names_[view_.focus()];
    const auto head = [&] { return screens::competition_head(pages_.lib(), name.competition, name.name); };
    switch (entry.page) {
      case To::rankings: return open_table(pages_, s_, contents_, view::ranking_of(w, here()), &name);
      case To::group_stage: return open_groups(pages_, s_, contents_, here().competition, head());
      case To::win_loss: return open_playoffs(pages_, s_, contents_, here(), head());
      case To::fixtures: return open_knockout(pages_, s_, contents_, here(), name);
      case To::goals: case To::assists: open_scorers(pages_, s_, contents_, view::scored_in(w, here()), entry.page == To::assists, name); return true;
      case To::titles: case To::team: {
        const int held = view::awarded_in(w, s_.tables, here());
        if (held < 0) return false;
        if (entry.page == To::titles) open_titles(pages_, s_, contents_, held, head());
        else open_season_eleven(pages_, s_, contents_, held, head(), entry.text);
        return true;
      }
      case To::regulations: open_rules(pages_, s_, here(), head(), now); return true;
      case To::players: return open_participants(pages_, s_, contents_, here());
      default: return false;
    }
  }

  void ask(uint32_t now) {
    std::vector<view::CompetitionEntry> entries = view::competition_entries(s_.career.world, s_.tables, here());
    screens::Question q;
    q.title = names_[view_.focus()].name;
    for (const auto& e : entries) q.answers.push_back({pages_.text(e.text), e.available});
    const auto first = std::find_if(entries.begin(), entries.end(), [](const auto& e) { return e.available; });
    q.focus = first == entries.end() ? 0 : size_t(first - entries.begin());
    const size_t none = entries.size();
    pages_.ask(std::move(q), [this, entries = std::move(entries)](size_t answer, uint32_t at) {
      if (answer >= entries.size() || !entries[answer].available) return;
      if (!open(entries[answer], at)) pages_.missing(pages_.text(entries[answer].text));
    }, none, now);
  }

  Pages& pages_;
  const CareerSession& s_;
  const CareerScreens& contents_;
  std::vector<view::ListedCompetition> list_;
  std::vector<screens::CompetitionName> names_;
  screens::CompetitionListView view_;
};

class CategoryPage : public Page {
 public:
  CategoryPage(Pages& pages, const CareerSession& session, const CareerScreens& contents, uint32_t now)
      : pages_(pages), s_(session), contents_(contents), categories_(view::competition_categories(session.career.world)), view_(pages.lib(), contents.categories(categories_), now) { competitions(); }

  void act(const MenuInput& in, uint32_t now) override {
    if (in.step && view_.move(*in.step, now)) { competitions(); return; }
    if (in.back) { pages_.close(now); return; }
    if (in.confirm && !categories_.empty()) pages_.open(std::make_shared<CompetitionPage>(pages_, s_, contents_, view::competitions_of(s_.career.world, categories_[view_.focus()]), now));
  }
  ui::DrawList draw(uint32_t now, bool) const override { return view_.draw(now); }
  std::vector<ui::ButtonHint> hints() const override { return both_hints(pages_); }

 private:
  void competitions() { if (!categories_.empty()) view_.competitions(contents_.competitions(view::category_preview(s_.career.world, categories_[view_.focus()]))); }

  Pages& pages_;
  const CareerSession& s_;
  const CareerScreens& contents_;
  std::vector<int> categories_;
  screens::CategoryListView view_;
};

}  // namespace

void open_competitions(Pages& pages, const CareerSession& session, const CareerScreens& contents, uint32_t now) {
  pages.open(std::make_shared<CategoryPage>(pages, session, contents, now));
}

void open_own_competitions(Pages& pages, const CareerSession& session, const CareerScreens& contents, uint32_t now) {
  pages.open(std::make_shared<CompetitionPage>(pages, session, contents, view::own_competitions(session.career.world), now));
}

}  // namespace pes::platform
