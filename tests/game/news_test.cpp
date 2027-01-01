// The news report (ml/news.h): which of the stories found it keeps and in which order, and that the original's table of stories is read whole;
// what it finds on 21 August 2023 in a career of Manchester B, where the running original tells two stories (lab copy, 1 January 2027).
// The part with the table skips (77) without PES_DATA, that with the career without PES_PRIVATE.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <set>
#include <string>
#include <vector>

#include "ml/news.h"
#include "ml/date.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"

using namespace pes::ml;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++fails; } } while (0)

namespace {

NewsItem story(int number, int picture) {
  NewsItem n;
  n.story = number;
  n.picture = picture;
  n.title.text = 1;
  return n;
}

// Ten stories with their number as priority; the category of each by `categories`.
NewsTables tables(const std::vector<int>& categories) {
  NewsTables t;
  for (size_t i = 0; i < categories.size(); ++i) {
    NewsTables::Row r;
    r.category = categories[i];
    r.priority = int(i);
    r.priority_again = int(100 + i);
    t.stories.push_back({r});
  }
  return t;
}

std::vector<int> kept(const NewsTables& t, std::vector<NewsItem> found, std::vector<int> told = {}) {
  pes::competition::Xorshift128 rng{{1, 2, 3, 4}};
  std::vector<int> out;
  for (const NewsItem& n : detail::select_news(t, std::move(found), told, rng)) out.push_back(n.story);
  return out;
}

void selection() {
  using P = NewsPicture;
  const NewsTables t = tables({1, 2, 3, 28, 18, 5, 6, 7, 8, 9, 10, 11});
  // Of a match day's stories and the season's end one stays, an interview only when nothing in front of it has a scene.
  CHECK(kept(t, {story(4, 5), story(1, 2), story(0, 1), story(3, 7), story(2, 3)}) == (std::vector<int>{0, 2}));
  CHECK(kept(t, {story(3, 7)}) == (std::vector<int>{3}));
  // A story told before comes after the new ones.
  CHECK(kept(t, {story(0, 1), story(1, 1)}, {0}) == (std::vector<int>{1}));
  // Two competitions at most, and they come first; then one late scene, one other, the badges, and the rest of the scenes.
  CHECK(kept(t, {story(5, 1), story(6, 1), story(7, P::kTeam), story(8, 40), story(9, 40), story(10, P::kCompetition), story(11, P::kCompetition), story(2, P::kCompetition)}) ==
        (std::vector<int>{2, 10, 8, 5, 7, 6}));
  // A story without a picture or with one of a match that nobody filmed is left out.
  CHECK(kept(t, {story(5, P::kNone), story(6, P::kMatch)}).empty());
  std::vector<NewsItem> many;
  for (int i = 0; i < 12; ++i) many.push_back(story(i, P::kTeam));
  CHECK(kept(t, many) == (std::vector<int>{0, 1, 2, 3, 4, 5, 6, 7}));
}

// What is told of a match just over, by its result: his matches of the season are written over, the last one is the one he comes from.
void after_match(const World& start, const MlTables& t) {
  World w = start;
  const Team& own = *w.user_team();
  std::vector<Match*> his;
  for (Match& m : w.matches) {
    if (m.home != own.handle && m.away != own.handle) continue;
    if (m.reg == 17) his.push_back(&m);
    else m.played = m.recorded = false;   // his runs are counted over every competition
  }
  std::ranges::stable_sort(his, {}, [](const Match* m) { return day_number(m->date); });
  CHECK(his.size() == 38);
  if (his.size() != 38) return;
  // Goals of his side and the other one in each match so far.
  const auto stories = [&](const std::vector<std::pair<int, int>>& results) {
    for (size_t i = 0; i < his.size(); ++i) {
      Match& m = *his[i];
      m.played = i < results.size();
      m.recorded = false;
      if (!m.played) continue;
      const bool home = m.home == own.handle;
      m.goals = {};
      m.goals.home = m.home_goals = home ? results[i].first : results[i].second;
      m.goals.away = m.away_goals = home ? results[i].second : results[i].first;
      m.result = {};
      for (size_t k = 0; k < 11; ++k) m.result[home ? 0 : 1][k] = {detail::record_ref(w, own.roster[k]), 90, 60, true, 0, 0, 0};
    }
    const Match& last = *his[results.size() - 1];
    w.date = last.date;
    w.job.last_match = uint16_t(last.record);
    std::set<int> out;
    for (uint32_t seed = 1; seed < 40; ++seed) {
      pes::competition::Xorshift128 rng{{seed, 2, 3, 4}};
      detail::NewsPass n{w, t, rng, kDateInvalid, {}};
      detail::news_after_match(n);
      for (const NewsItem& i : n.found) {
        CHECK(i.title.text != 0 && i.body.text != 0 && i.team == own.handle && std::ranges::find(own.roster.begin(), own.roster.begin() + 11, i.player) != own.roster.begin() + 11);
        if (i.story == 50 && i.variant < 2) CHECK(i.title.values.back() == (TextValue{TextValue::Kind::Number, 3}));
        out.insert(i.story);
      }
    }
    return out;
  };
  using Set = std::set<int>;
  const auto without_rivals = [](Set s) { for (const int i : {34, 35, 42, 43, 48, 49}) s.erase(i); return s; };
  CHECK(without_rivals(stories({{2, 0}})).empty());                                  // a win alone: only the match engine's stories speak of it
  CHECK(without_rivals(stories({{1, 0}, {1, 0}, {1, 0}})) == Set{36});               // three in a row
  CHECK(without_rivals(stories({{0, 1}, {0, 1}, {0, 1}, {1, 0}})) == Set{37});
  CHECK(without_rivals(stories({{1, 0}, {0, 1}})) == Set{47});
  CHECK(without_rivals(stories({{1, 0}, {1, 0}, {1, 0}, {0, 2}})) == (Set{45, 47}));
  CHECK(without_rivals(stories({{1, 0}, {0, 1}, {0, 1}})) == (Set{44, 47}));
  CHECK(without_rivals(stories({{0, 1}, {0, 1}, {0, 1}})) == (Set{44, 47, 164}));
  CHECK(without_rivals(stories({{0, 0}, {0, 0}, {0, 1}})) == (Set{47, 164}));
  CHECK(without_rivals(stories({{1, 0}, {1, 0}, {1, 0}, {1, 1}})) == Set{50});
  CHECK(without_rivals(stories({{1, 0}, {2, 2}})) == Set{52});
}

// There the original tells of S. AGUERO, glad to be called up, and of a club with an eye on A. LAPORTE. Whom it picks is chance: both must be among those
// who can be told of. The list of the clubs' plans for his players is not in a capture, so Laporte's is put in.
void career(const std::string& priv, const MlTables& t) {
  constexpr uint32_t kAguero = 344, kLaporte = 347, kYesterday = make_date(2023, 8, 20);
  std::ifstream f(priv + "/ui9/cap/aug21.bin", std::ios::binary);
  const std::vector<uint8_t> e{std::istreambuf_iterator<char>(f), {}};
  CHECK(!e.empty());
  if (e.empty()) return;
  World w = pes::platform::load_ml_world(e);
  after_match(w, t);
  const uint32_t other = std::ranges::find_if(w.teams, [&](const Team& x) { return !x.national && x.handle != w.manager_club; })->handle;
  PendingEvent plan;
  plan.player = kLaporte;
  plan.date = w.date;
  plan.clubs[0] = other;
  w.player_events.pending = {plan};
  const auto told = [&] {
    std::set<std::pair<int, uint32_t>> out;
    for (uint32_t seed = 1; seed < 200; ++seed) {
      pes::competition::Xorshift128 rng{{seed, 2, 3, 4}};
      detail::NewsPass n{w, t, rng, kYesterday, {}};
      detail::news_general(n);
      detail::news_transfers(n);
      for (const NewsItem& i : n.found) {
        out.insert({i.story, i.player});
        CHECK(i.title.text != 0 && i.body.text != 0);
        if (i.story == 103) CHECK(i.other_team == other && i.body.values.size() == (i.variant ? 3u : 2u));
      }
    }
    return out;
  };
  const auto all = told();
  CHECK(all.size() == 4 && all.contains({88, kAguero}) && all.contains({103, kLaporte}));   // three of his best were called up; no competition begins
  w.player_events.pending[0].date = kYesterday;    // told at the last stop
  CHECK(!told().contains({103, kLaporte}));
  w.player_events.pending[0].date = w.date;
  w.player_events.pending[0].matured = true;
  CHECK(!told().contains({103, kLaporte}));
}

}  // namespace

int main() {
  selection();
  const char *data = std::getenv("PES_DATA");
  if (!data) { std::printf(fails ? "failed\n" : "SKIP: PES_DATA is not set\n"); return fails ? 1 : 77; }
  const MlTables t = pes::platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  CHECK(t.news.complete());
  size_t rows = 0;
  for (const auto& s : t.news.stories) rows += s.size();
  CHECK(rows == 671);
  if (const char* priv = std::getenv("PES_PRIVATE")) career(priv, t);
  std::printf(fails ? "%d failed\n" : "ok\n", fails);
  return fails != 0;
}
