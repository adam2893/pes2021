#include "round_pages.h"

#include <algorithm>
#include <optional>
#include <utility>

#include "list_page.h"
#include "ml/awards.h"
#include "ml/exhibition_sides.h"

namespace pes::platform {
namespace {

using screens::GroupView;
using screens::RankingView;
using screens::ResultsView;
constexpr size_t kGroup = 6;   // teams: a group's table of no more has its own page
constexpr uint32_t kNext = 0x1B0000, kConfirm = 0x6C0023, kReturn = 0x6C0029;   // texts of the game

constexpr uint32_t kAsianChampions = 8;   // the competition whose lists of matches have a look of their own

uint32_t round_competition(const CareerSession& session, const ml::view::RoundView& round) { return session.names.competition_picture(round.competition); }

// The pages in the look of the AFC Champions League carry its sign themselves. Seen on the page of a group; for the lists of matches taken from it.
ui::PageHead without_name(ui::PageHead head) {
  head.scene.part("main").visible = false;
  return head;
}

// A page that only shows: every press of its one button goes on.
template <class View>
class TurnedPage : public HeadedPage {
 public:
  TurnedPage(Pages& pages, ui::PageHead head, View view, uint32_t hint, std::function<void(uint32_t)> on) : HeadedPage(std::move(head)), pages_(pages), view_(std::move(view)), hint_(hint), on_(std::move(on)) {}

  void act(const MenuInput& in, uint32_t now) override {
    if constexpr (requires { view_.move(*in.step); }) if (in.step && view_.move(*in.step)) return;
    if (!in.confirm) return;
    const auto on = on_;   // closing ends this page
    pages_.close(now);
    on(now);
  }
  ui::DrawList draw(uint32_t now, bool) const override { return view_.draw(now); }
  std::vector<ui::ButtonHint> hints() const override { return {{ui::kConfirmButton, pages_.text(hint_)}}; }

 private:
  Pages& pages_;
  View view_;
  uint32_t hint_;
  std::function<void(uint32_t)> on_;
};

class FixturesPage : public HeadedPage {
 public:
  FixturesPage(Pages& pages, ui::PageHead head, std::string title, std::vector<ResultsView::Match> matches, bool asian)
      : HeadedPage(asian ? without_name(std::move(head)) : std::move(head)), pages_(pages), title_(std::move(title)), matches_(std::move(matches)), asian_(asian) { show(); }

  void act(const MenuInput& in, uint32_t now) override {
    if (in.back) { pages_.close(now); return; }
    const size_t to = in.turn > 0 ? std::min(page_ + 1, count() - 1) : in.turn < 0 && page_ ? page_ - 1 : page_;
    if (to != page_) { page_ = to; show(); }
  }
  ui::DrawList draw(uint32_t now, bool) const override { return view_->draw(now); }
  std::vector<ui::ButtonHint> hints() const override { return {{ui::kReturnButton, pages_.text(kReturn)}}; }

 private:
  static constexpr size_t kMost = ResultsView::kMostTurned;
  size_t count() const { return (std::max<size_t>(matches_.size(), 1) + kMost - 1) / kMost; }
  void show() {
    const auto first = matches_.begin() + long(page_ * kMost);
    std::optional<ResultsView::Turned> turned;
    if (count() > 1) turned = {page_ + 1, count()};
    view_.emplace(pages_.lib(), title_, std::vector<ResultsView::Match>(first, first + long(std::min(kMost, matches_.size() - page_ * kMost))), turned, asian_);
  }

  Pages& pages_;
  std::string title_;
  std::vector<ResultsView::Match> matches_;
  bool asian_;
  size_t page_ = 0;
  std::optional<ResultsView> view_;
};

// The tables of a group stage, turned with the shoulder buttons. `done`: after a match day it is left with the button for "confirm", and then this is called.
class GroupsPage : public HeadedPage {
 public:
  struct Group { std::string title; std::vector<RankingView::Row> rows; };
  GroupsPage(Pages& pages, ui::PageHead head, uint32_t competition, std::vector<Group> groups, size_t first, std::function<void(uint32_t)> done)
      : HeadedPage(GroupView::asian(competition, groups.front().rows.size()) ? without_name(std::move(head)) : std::move(head)), pages_(pages), competition_(competition),
        groups_(std::move(groups)), page_(first), done_(std::move(done)) { show(); }

  void act(const MenuInput& in, uint32_t now) override {
    if (done_ ? in.confirm : in.back) {
      const auto done = done_;   // closing ends this page
      pages_.close(now);
      if (done) done(now);
    } else if (in.turn && groups_.size() > 1) {
      page_ = in.turn > 0 ? std::min(page_ + 1, groups_.size() - 1) : page_ - (page_ > 0);
      show();
    }
  }
  ui::DrawList draw(uint32_t now, bool) const override { return view_->draw(now); }
  std::vector<ui::ButtonHint> hints() const override {
    return {done_ ? ui::ButtonHint{ui::kConfirmButton, pages_.text(kConfirm)} : ui::ButtonHint{ui::kReturnButton, pages_.text(kReturn)}};
  }

 private:
  void show() {
    const Group& g = groups_[page_];
    view_.emplace(GroupView::asian(competition_, g.rows.size()) ? GroupView::asian(pages_.lib(), g.title, g.rows, page_ + 1, groups_.size())
                                                                : GroupView(pages_.lib(), g.title, g.rows, page_ + 1, groups_.size()));
  }

  Pages& pages_;
  uint32_t competition_;   // its number in the game's pictures
  std::vector<Group> groups_;
  size_t page_;
  std::function<void(uint32_t)> done_;
  std::optional<GroupView> view_;
};

std::vector<GroupsPage::Group> groups(const CareerSession& s, const CareerScreens& contents, const ml::view::GroupStageView& stage) {
  constexpr uint32_t kLetter = 60948499, kNumber = 5111821;   // texts of the game
  std::vector<GroupsPage::Group> out;
  for (size_t i = 0; i < stage.groups.size(); ++i)
    out.push_back({stage.letters ? s.names.text(kLetter, {std::string(1, char('A' + i))}) : s.names.text(kNumber, {std::to_string(i + 1)}), contents.ranking(stage.groups[i])});
  return out;
}

bool shown_as_groups(const ml::view::GroupStageView& stage) {
  return !stage.groups.empty() && std::all_of(stage.groups.begin(), stage.groups.end(), [](const auto& g) { return g.rows.size() >= GroupView::kLeast && g.rows.size() <= GroupView::kMost; });
}

}  // namespace

bool open_groups(Pages& pages, const CareerSession& session, const CareerScreens& contents, int competition, ui::PageHead head) {
  const ml::view::GroupStageView stage = ml::view::group_stage(session.career.world, competition);
  if (!shown_as_groups(stage)) return false;
  pages.open(std::make_shared<GroupsPage>(pages, std::move(head), session.names.competition_picture(competition), groups(session, contents, stage), stage.own, nullptr));
  pages.play(session.music_of(competition));
  return true;
}

void open_fixtures(Pages& pages, const CareerSession& session, const CareerScreens& contents, const ml::view::RoundView& round) {
  pages.open(std::make_shared<FixturesPage>(pages, screens::competition_head(pages.lib(), session.names.competition_picture(round.competition), session.names.competition(round.competition)),
                                            session.names.line(session.career.world, round.title, session.manager), contents.results(round.ties),
                                            round_competition(session, round) == kAsianChampions));
}

void open_draw(Pages& pages, const CareerSession& session, const CareerScreens& contents, const ml::view::RoundView& round, std::function<void(uint32_t)> done) {
  pages.open(std::make_shared<TurnedPage<ResultsView>>(pages, without_name(screens::competition_head(pages.lib(), round_competition(session, round), session.names.competition(round.competition))),
                                                       ResultsView(pages.lib(), session.names.line(session.career.world, round.title, session.manager), contents.results(round.ties), {}, true), kNext,
                                                       std::move(done)));
  pages.play(session.music_of(round.competition));
}

bool open_table(Pages& pages, const CareerSession& session, const CareerScreens& contents, int competition, const screens::CompetitionName* shown) {
  const ml::view::TableView table = ml::view::table_view(session.career.world, competition);
  if (table.rows.empty() || (table.rows.size() <= kGroup && !ml::view::group_stage(session.career.world, competition).groups.empty())) return false;
  open_list(pages, {RankingView(pages.lib(), contents.ranking(table))},
            shown ? screens::competition_head(pages.lib(), shown->competition, shown->name)
                  : screens::competition_head(pages.lib(), session.names.competition_picture(competition), session.names.competition(competition)));
  pages.play(session.music_of(competition));
  return true;
}

bool open_participants(Pages& pages, const CareerSession& session, const CareerScreens& contents, const ml::view::ListedCompetition& competition) {
  const ml::World& w = session.career.world;
  const std::vector<uint32_t> teams = ml::view::competition_teams(w, competition);
  const auto side = std::find_if(teams.begin(), teams.end(), [](uint32_t t) { return ml::view::team_id(t) == ml::kOldBoys || ml::view::team_id(t) == ml::kWorldSelection; });
  if (side == teams.end()) return false;
  std::vector<screens::EntryPlayersView::Player> players;
  for (const uint32_t player : ml::view::team_view(w, *side).squad) {
    const ml::view::PlayerView p = ml::view::player_view(w, session.tables.development, player);
    players.push_back({p.id, int(p.position), std::to_string(p.rating), session.names.listed_player(w, player), contents.club(p.team)});
  }
  open_list(pages, {screens::EntryPlayersView(pages.lib(), contents.club(*side), std::move(players))});
  return true;
}

void open_scorers(Pages& pages, const CareerSession& session, const CareerScreens& contents, int competition, bool assists, const screens::CompetitionName& shown) {
  const ml::World& w = session.career.world;
  const uint32_t own = ml::view::manager_view(w).club;
  std::vector<screens::ScorersView::Row> rows;
  for (const ml::ScorerRow& r : ml::scorer_table(w, competition, assists))
    rows.push_back({std::to_string(r.rank), int(ml::view::player_view(w, session.tables.development, r.player).position), session.names.listed_player(w, r.player),
                    ml::view::team_id(r.team), contents.club(r.team), std::to_string(r.value), r.team == own});
  open_list(pages, {screens::ScorersView(pages.lib(), assists, std::move(rows))}, screens::competition_head(pages.lib(), shown.competition, shown.name));
  pages.play(session.music_of(competition));
}

void open_last_table(Pages& pages, const CareerSession& session, const CareerScreens& contents, const ml::view::TableView& table, int competition, std::function<void(uint32_t)> done) {
  pages.open(std::make_shared<TurnedPage<RankingView>>(pages, screens::competition_head(pages.lib(), session.names.competition_picture(competition), session.names.competition(competition)),
                                                       RankingView(pages.lib(), contents.ranking(table)), kConfirm, std::move(done)));
  pages.play(session.music_of(competition));
}

void open_round(Pages& pages, const CareerSession& session, const CareerScreens& contents, const ml::view::RoundView& round, std::function<void(uint32_t)> done, uint32_t now) {
  const auto head = [&session, competition = round.competition](ui::Library& l) {
    return screens::competition_head(l, session.names.competition_picture(competition), session.names.competition(competition));
  };
  std::function<void(uint32_t)> then = std::move(done);
  if (shown_as_groups(round.groups))
    then = [&pages, head, music = session.music_of(round.competition), picture = session.names.competition_picture(round.competition), shown = groups(session, contents, round.groups), own = round.groups.own, next = std::move(then)](uint32_t) {
      pages.open(std::make_shared<GroupsPage>(pages, head(pages.lib()), picture, shown, own, next));
      pages.play(music);
    };
  else if (round.table.rows.size() > kGroup || (round.groups.groups.empty() && !round.table.rows.empty()))
    then = [&pages, head, music = session.music_of(round.competition), rows = contents.ranking(round.table), next = std::move(then)](uint32_t) {
      pages.open(std::make_shared<TurnedPage<RankingView>>(pages, head(pages.lib()), RankingView(pages.lib(), rows), kConfirm, next));
      pages.play(music);
    };
  const auto matches = contents.results(round.ties);
  const std::string title = session.names.line(session.career.world, round.title, session.manager);
  const bool asian = session.career.world.mode.kind == ml::World::Mode::Kind::cup && session.career.world.mode.competition == kAsianChampions;   // not in a career: 0x140CA3B51
  // More than eight matches: page after page, as the pages of a knockout round in "Database" do. Not seen on this page of the original (UI-P12).
  for (size_t first = (std::max<size_t>(matches.size(), 1) - 1) / ResultsView::kMost * ResultsView::kMost;; first -= ResultsView::kMost) {
    const std::vector<ResultsView::Match> some(matches.begin() + long(first), matches.begin() + long(std::min(matches.size(), first + ResultsView::kMost)));
    then = [&pages, head, title, some, asian, next = std::move(then)](uint32_t) {
      pages.open(std::make_shared<TurnedPage<ResultsView>>(pages, asian ? without_name(head(pages.lib())) : head(pages.lib()), ResultsView(pages.lib(), title, some, {}, asian), kNext, next));
      pages.play(kMusicOfResults);   // 0x140CA2060
    };
    if (first == 0) break;
  }
  then(now);
}

}  // namespace pes::platform
