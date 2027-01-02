// What the pages of "Database" show, read out of captured careers: the news of the transfer market, the rankings, the groups, the knockout rounds and the
// rules of every competition the original lists. Skips (77) without PES_DATA / PES_PRIVATE; the news need neither and are tested first.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <set>
#include <string>
#include <vector>

#include "ml/career_view.h"
#include "ml/competition_view.h"
#include "ml/knockout_view.h"
#include "ml/player_search.h"
#include "ml/ranking_view.h"
#include "ml/regulation_queries.h"
#include "ml/rules_view.h"
#include "ml/transfer_news.h"
#include "pc/career_names.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"
#include "screens/tournament_view.h"
#include "vfs/vfs.h"

using namespace pes::ml;

constexpr uint32_t kCards = 1966264;   // a text of the game: "Yellow And Red Cards"
static int bad = 0;
static void expect(bool ok, const std::string& what) {
  if (!ok && ++bad < 20) std::printf("FAIL %s\n", what.c_str());
}

static void news() {
  World w;
  w.players.resize(2), w.dev.resize(2);
  w.dev[0].f[0x30] = 2, w.dev[1].f[0x30] = 3;   // his reputation
  note_transfer(w, {.player = 0, .to = 5, .fee = 9});
  expect(w.transfer_news.empty(), "nothing is written of a player nobody knows");
  for (int i = 0; i < 103; ++i) note_transfer(w, {.player = 1, .from = 4, .to = 5, .fee = i == 50 ? 1000 : i, .date = uint32_t(i)});
  expect(w.transfer_news.size() == 100 && w.transfer_news.front().date == 3, "the last hundred stay");
  expect(transfer_news(w, NewsOrder::newest_first).front().date == 102, "the newest on top");
  const auto dear = transfer_news(w, NewsOrder::dearest_first);
  expect(dear.front().date == 50 && dear.back().date == 3, "the dearest on top");
  constexpr uint32_t kNone = 0xFFFFFFFFu;
  expect(kind_of({.from = 4, .fee = 7}) == NewsKind::transfer && kind_of({.from = 4, .loan = true}) == NewsKind::loan && kind_of({.from = kNone, .fee = 0}) == NewsKind::contract &&
             kind_of({.from = 4, .fee = 0, .state_before = 2}) == NewsKind::contract && kind_of({.from = 4, .fee = 0}) == NewsKind::transfer,
         "transfer, loan and contract");
}

struct Seen { size_t competitions = 0, trees = 0, first_rounds = 0, rounds = 0, playoffs = 0, groups = 0, ties = 0, decided = 0, cups_over = 0; };

static void tie(const view::TieView& t, const std::string& at) {
  expect(t.legs.size() <= (t.two_legs ? 2u : 1u), at + "legs");
  expect((t.winner >= 0) == (t.end != view::TieView::End::open), at + "a tie is decided when it has ended");
  expect(t.winner < 0 || t.known(), at + "a winner of clubs that are not known");
}

static void rounds(const view::RoundsView& r, const std::string& at) {
  expect(r.pages.empty() || r.opens < r.pages.size(), at + "the page it opens on");
  for (const auto& page : r.pages) {
    expect(page.title.text != 0 && !page.ties.empty() && page.ties.size() <= 8, at + "a page of a round");
    for (const auto& t : page.ties) tie(t, at);
  }
}

static void tree(const view::TreeView& t, const std::string& at, Seen& seen) {
  expect(t.teams.size() >= 2 && t.teams.size() <= view::TreeView::kPlaces, at + "clubs of the tree: " + std::to_string(t.teams.size()));
  expect(t.opens <= t.first_round.size() && (t.first_round.empty() || t.first_round.size() == 2), at + "the page it opens on");
  if (t.first_round.size() == 2) {
    ++seen.first_rounds;
    const size_t a = t.first_round[0].size(), b = t.first_round[1].size();
    expect(a == b || a == b + 1, at + "the halves of the first round");
  }
  const std::vector<int> stands = pes::screens::TournamentView::places(t.teams.size());
  expect(stands.size() == t.teams.size(), at + "no places in the tree for " + std::to_string(t.teams.size()) + " clubs");
  if (stands.size() != t.teams.size()) return;
  std::set<std::pair<int, int>> places;
  std::set<uint32_t> champions;
  for (const auto& x : t.ties) {
    ++seen.ties;
    tie(x.tie, at);
    // The two clubs of a tie come from neighbouring parts of the tree, and no part holds two ties of one round.
    const int block = 2 << x.column;
    if (x.tie.known()) {
      int of[2];
      for (size_t k = 0; k < 2; ++k) of[k] = stands[size_t(std::find(t.teams.begin(), t.teams.end(), x.tie.teams[k]) - t.teams.begin())] / block;
      expect(of[0] == of[1], at + "the clubs of a tie do not meet in the tree, column " + std::to_string(x.column));
    }
    expect(places.insert({x.column, stands[x.team] / block}).second, at + "two ties in one place");
    if (x.tie.winner >= 0) {
      ++seen.decided;
      if (!x.winner_out) champions.insert(x.tie.teams[size_t(x.tie.winner)]);
    }
  }
  expect(!t.final || t.final->winner < 0 || champions.size() == 1, at + "clubs left after the final: " + std::to_string(champions.size()));
  expect(!t.third || t.third_place_match, at + "a match for third place");
}

int main() {
  news();
  const char *data = std::getenv("PES_DATA"), *priv = std::getenv("PES_PRIVATE");
  if (!data || !priv) return bad ? 1 : 77;
  MlTables t = pes::platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  pes::vfs::Vfs files;
  files.mount_game(data);
  t.competitions.card_rules = pes::platform::read_card_rules(files);
  const pes::platform::CareerNames names(files, "eng");
  Seen all;
  for (const char* file : {"probe42/edit42_4.bin", "probe51/edit51_8.bin", "s1e/cap/r3_20230124.bin"}) {
    std::ifstream f(std::string(priv) + "/" + file, std::ios::binary);
    const World w = pes::platform::load_ml_world({std::istreambuf_iterator<char>(f), {}});
    const std::string where = std::string(file) + ": ";

    // The national teams of the five parts of the world stand in the order of the original's wheel (seen there: the first of each part, Europe's last).
    const std::vector<std::vector<std::string>> first{{"ALBANIA", "ANDORRA", "ARMENIA", "AUSTRIA"}, {"ALGERIA", "BURKINA FASO", "CAMEROON"}, {"COSTA RICA", "HONDURAS", "JAMAICA", "MEXICO", "PANAMA"},
                                                      {"ARGENTINA", "BOLIVIA", "BRAZIL", "CHILE", "COLOMBIA", "ECUADOR", "PARAGUAY"}, {"AUSTRALIA", "CHINA", "IRAN", "IRAQ", "JAPAN", "JORDAN", "KOREA DPR"}};
    size_t listed = 0;
    for (size_t part = 0; part < first.size(); ++part) {
      const auto teams = view::national_teams(w, part);
      listed += teams.size();
      for (size_t i = 0; i < first[part].size(); ++i)
        expect(i < teams.size() && names.team(teams[i]) == first[part][i], where + "national team " + first[part][i] + (i < teams.size() ? ", not " + names.team(teams[i]) : ""));
      if (part == 0) expect(!teams.empty() && names.team(teams.back()) == "WALES", where + "the last national team of Europe");
    }
    expect(listed == size_t(std::count_if(w.teams.begin(), w.teams.end(), [](const Team& x) { return x.national; })), where + "every national team is in one part of the world");

    const auto clubs = view::club_ranking(w);
    const auto nations = view::nation_ranking(w);
    expect(clubs.size() > 100 && nations.size() > 40, where + "rankings");
    for (const auto* list : {&clubs, &nations}) {
      expect(std::count_if(list->begin(), list->end(), [](const auto& r) { return r.own; }) <= 1, where + "one own team");
      expect(std::is_sorted(list->begin(), list->end(), [](const auto& a, const auto& b) { return a.place < b.place; }), where + "places in order");
    }
    for (const auto& r : clubs) expect(r.league >= 0 || r.group != 0, where + "a club without league or group: " + std::to_string(view::team_id(r.team)));
    for (const auto& r : nations) expect(r.group != 0, where + "a nation without its part of the world: " + std::to_string(view::team_id(r.team)));

    Seen seen;
    for (const int category : view::competition_categories(w)) {
      for (const view::ListedCompetition& c : view::competitions_of(w, category)) {
        ++seen.competitions;
        const std::string at = where + "competition " + std::to_string(c.competition) + ": ";
        const auto topics = view::competition_rules(w, t, c);
        expect(!topics.empty(), at + "no rules");
        for (const auto& topic : topics) {
          // Of the European Super Cup the game's file tells no rule for cards; the original has the heading all the same (0x140A9B130).
          const bool untold = topic.title == kCards && t.competitions.card_rules.contains(c.competition) && t.competitions.card_rules.at(c.competition) == 0;
          expect(topic.title != 0 && (!topic.texts.empty() || (topic.yellow && topic.red) || untold), at + "a heading with nothing under it");
          for (const auto& text : topic.texts) expect(text.text != 0 || !text.values.empty(), at + "an empty rule");
        }
        for (const auto& entry : view::competition_entries(w, t, c)) {
          if (!entry.available) continue;
          if (entry.page == view::CompetitionPage::rankings) expect(!view::table_view(w, view::ranking_of(w, c)).rows.empty(), at + "an empty table");
          if (entry.page == view::CompetitionPage::win_loss) {
            const auto r = view::playoff_rounds(w, c);
            expect(!r.pages.empty(), at + "no playoffs");
            rounds(r, at), ++seen.playoffs;
          }
          if (entry.page == view::CompetitionPage::fixtures && view::shown_as_tree(w, c)) tree(view::tree_view(w, c), at, seen), ++seen.trees;
          else if (entry.page == view::CompetitionPage::fixtures) {
            const auto r = view::knockout_rounds(w, c);
            expect(!r.pages.empty(), at + "no rounds");
            rounds(r, at), ++seen.rounds;
          }
          if (entry.page == view::CompetitionPage::group_stage) {
            const auto g = view::group_stage(w, c.competition);
            expect(!g.groups.empty() && g.own < std::max<size_t>(g.groups.size(), 1), at + "no groups");
            for (const auto& one : g.groups) expect(one.rows.size() >= 3 && one.rows.size() <= 10, at + "teams of a group: " + std::to_string(one.rows.size()));   // ten: the one group of the South American qualification; the page's layout ends there too
            ++seen.groups;
          }
        }
        // The two European cups keep their scorers when they are over (seen on the original's screen, 30 May 2021).
        const int kind = reg_of(w, c.competition)->kind;
        if (const auto stages = competition_regulations(w, kind);
            (kind == 2 || kind == 3) && std::all_of(stages.begin(), stages.end(), [&](int id) { return regulation_complete(w, id); })) {
          const auto entries = view::competition_entries(w, t, c);
          expect(std::any_of(entries.begin(), entries.end(), [](const auto& e) { return e.page == view::CompetitionPage::goals && e.available; }), at + "scorers of a finished cup");
          ++seen.cups_over;
        }
      }
    }
    std::printf("%s%zu competitions, %zu trees (%zu with a first round before them) of %zu ties (%zu decided), %zu of rounds, %zu playoffs, %zu with groups\n", where.c_str(),
                seen.competitions, seen.trees, seen.first_rounds, seen.ties, seen.decided, seen.rounds, seen.playoffs, seen.groups);
    all.trees += seen.trees, all.first_rounds += seen.first_rounds, all.rounds += seen.rounds, all.playoffs += seen.playoffs, all.groups += seen.groups, all.decided += seen.decided, all.cups_over += seen.cups_over;
  }
  expect(all.trees > 5 && all.first_rounds && all.rounds && all.playoffs && all.groups && all.decided > 20 && all.cups_over, "too little looked at");
  std::printf("%d wrong\n", bad);
  return bad != 0;
}
