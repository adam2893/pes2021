// The cups of the files in the mode Cup (ml/cup_draw.h): who takes part as the files have it and by lot, and each cup played to its end without a person's
// hand. The groups of EURO and of the Asian cup are the original's own pages (captures of 2 January 2027). Usage: licensed_cups <exe>; needs PES_DATA.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "career_session.h"
#include "ml/career_view.h"
#include "ml/competition_day.h"
#include "ml/competition_mode.h"
#include "ml/creation_continental.h"
#include "ml/date.h"
#include "ml/played_match.h"
#include "ml/regulation_queries.h"
#include "pc/construct_competition.h"
#include "pc/construct_world.h"

using namespace pes;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("line %d: %s\n", __LINE__, #c); ++fails; } } while (0)

// What each cup of the files is by its own rules, and how it has to go from the groups to the final.
struct Round { size_t ties; int legs; };
struct Course {
  int meetings;                // of two teams of a group
  size_t through, thirds;      // places of a group that go through, and how many of the third ones
  size_t guests;               // teams that come into the knockout from outside
  bool halves;                 // west and east meet in the final only
  enum Extra { never, final_only, always } extra;   // extra time before penalties
  bool away_goals;             // of ties with two legs, after 90 minutes
  bool away_goals_late;        // and after extra time
  bool third_place;
  std::vector<Round> rounds;   // without the match for the third place
};

// The winner of a tie by the laws, from the goals alone: both legs, goals away, extra time, penalties. 2: nothing decides it. how: what decided it.
static int winner_of(const std::vector<const ml::Match*>& legs, const Course& c, std::string& how) {
  const ml::Match& last = *legs.back();
  const auto sign = [](int a, int b) { return a > b ? 0 : b > a ? 1 : 2; };
  const bool two = legs.size() == 2;
  const auto of = [&](int first_home, int first_away) { return two ? sign(first_away, first_home) : sign(first_home, first_away); };   // as seen from the last leg
  const pes::competition::MatchGoals& g = last.goals;
  int home = g.home, away = g.away;
  if (two) home += legs[0]->goals.away, away += legs[0]->goals.home;
  how = "goals";
  if (const int w = of(home, away); w != 2) return w;
  how = "away goals";
  if (two && c.away_goals) if (const int w = of(legs[0]->goals.away, g.away); w != 2) return w;
  how = "extra time";
  if (const int w = of(g.et_home, g.et_away); w != 2) return w;
  if (two && c.away_goals_late && g.et_away) { how = "away goals of extra time"; return of(0, 1); }
  how = "penalties";
  return of(g.pen_home, g.pen_away);
}

static void check_course(const ml::World& w, int first, const Course& c, const std::vector<uint32_t>& list, std::map<std::string, int>& decided) {
  using Teams = std::set<uint32_t>;
  const auto day = [](const ml::Match& m) { return int64_t(ml::day_number(m.date)); };
  Teams in;
  const auto groups = ml::groups_of(w, first);
  std::vector<std::pair<std::pair<int, int>, uint32_t>> third_rows;
  for (const int g : groups) {
    std::map<std::pair<uint32_t, uint32_t>, int> met;
    for (const ml::Match& m : w.matches) if (m.reg == g) { ++met[std::minmax(m.home, m.away)]; CHECK(m.rules.leg != 1 && !m.goals.et_home && !m.goals.et_away && !m.goals.pen_home); }
    CHECK(met.size() == 6 && std::all_of(met.begin(), met.end(), [&](const auto& x) { return x.second == c.meetings; }));
    const auto table = ml::reg_table(w, g);
    CHECK(table.size() == 4);
    for (size_t i = 0; i < table.size(); ++i) {
      if (i) CHECK(table[i - 1].points >= table[i].points);
      if (i < c.through) in.insert(table[i].team);
      if (i == 2 && c.thirds) third_rows.push_back({{table[i].points, table[i].goals_for - table[i].goals_against}, table[i].team});
    }
  }
  const int ko = groups.empty() ? first : ml::knockout_target(w, first);
  std::map<int, std::vector<const ml::Match*>> by_round;
  for (const ml::Match& m : w.matches) if (m.reg == ko) by_round[m.round].push_back(&m);
  constexpr int kFinal = 0x35, kThirdPlace = 0x36;
  CHECK(by_round.count(kThirdPlace) == size_t(c.third_place));
  std::vector<std::pair<int, std::vector<const ml::Match*>>> rounds;
  for (const auto& [r, ms] : by_round) if (r != kThirdPlace) rounds.push_back({r, ms});
  std::sort(rounds.begin(), rounds.end(), [&](const auto& a, const auto& b) { return day(*a.second[0]) < day(*b.second[0]); });
  CHECK(rounds.size() == c.rounds.size() && !rounds.empty() && rounds.back().first == kFinal);
  if (rounds.size() != c.rounds.size()) return;
  Teams losers;
  int64_t before = 0;
  for (const ml::Match& m : w.matches) if (!groups.empty() && m.reg != ko && m.reg % 1024 == first) before = std::max(before, day(m));
  for (size_t i = 0; i < rounds.size(); ++i) {
    const auto& ms = rounds[i].second;
    std::map<std::pair<uint32_t, uint32_t>, std::vector<const ml::Match*>> ties;
    for (const ml::Match* m : ms) ties[std::minmax(m->home, m->away)].push_back(m);
    CHECK(ties.size() == c.rounds[i].ties && ms.size() == ties.size() * size_t(c.rounds[i].legs));
    Teams here, on;
    losers.clear();
    int64_t until = before;
    for (auto& [pair, legs] : ties) {
      std::sort(legs.begin(), legs.end(), [&](const auto* a, const auto* b) { return day(*a) < day(*b); });
      if (legs.size() != size_t(c.rounds[i].legs)) { CHECK(!"legs"); continue; }
      here.insert(pair.first), here.insert(pair.second);
      for (const ml::Match* m : legs) {
        CHECK(m->played && day(*m) > before);
        until = std::max(until, day(*m));
      }
      if (legs.size() == 2) CHECK(legs[0]->home == legs[1]->away && legs[0]->rules.leg == 0 && legs[1]->rules.leg == 1 && !legs[0]->goals.et_home && !legs[0]->goals.pen_home);
      else CHECK(legs[0]->rules.leg == 2);
      std::string how;
      const bool extra = c.extra == Course::always || (c.extra == Course::final_only && rounds[i].first == kFinal);
      CHECK(legs.back()->rules.extra_time == extra && legs.back()->rules.penalties && (legs.size() == 1 || legs.back()->rules.away_goals == c.away_goals));
      const int side = winner_of(legs, c, how);
      CHECK(side != 2 && (extra || (!legs.back()->goals.et_home && !legs.back()->goals.et_away && how != "extra time")));
      if (side == 2) continue;
      ++decided[(legs.size() == 2 ? "two legs, " : "one match, ") + how];
      const uint32_t home = legs[0]->home, away = legs[0]->away;
      on.insert(side == 0 ? home : away), losers.insert(side == 0 ? away : home);
      const auto shown = ml::view::tie_view(w, *legs.back());
      CHECK(shown.winner >= 0 && shown.teams[size_t(shown.winner)] == (side == 0 ? home : away));
      if (c.halves && i + 1 < rounds.size()) {
        const auto half = [&](uint32_t h) { return size_t(std::find(list.begin(), list.end(), h) - list.begin()) >= list.size() / 2; };
        CHECK(half(home) == half(away));
      }
    }
    CHECK(here.size() == 2 * ties.size());
    if (i == 0 && !groups.empty()) {
      std::sort(third_rows.begin(), third_rows.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
      size_t guests = 0, best = 0;
      for (const uint32_t h : here) {
        if (in.count(h)) continue;
        const auto at = std::find_if(third_rows.begin(), third_rows.end(), [&](const auto& x) { return x.second == h; });
        if (at == third_rows.end()) { ++guests; CHECK(std::find(list.begin(), list.end(), h) == list.end()); }
        else { ++best; CHECK(at->first >= third_rows[c.thirds - 1].first); }
      }
      CHECK(guests == c.guests && best == c.thirds && std::includes(here.begin(), here.end(), in.begin(), in.end()));
    } else if (i == 0) {
      // Some teams of a cup without groups begin in the second round.
      const Teams all(list.begin(), list.end());
      CHECK(std::includes(all.begin(), all.end(), here.begin(), here.end()));
      for (const uint32_t h : all) if (!here.count(h)) on.insert(h);
    } else {
      CHECK(here == in);   // the winners of the round before, and nobody else
    }
    if (i + 2 == rounds.size() && c.third_place) {
      const auto& third = by_round.at(kThirdPlace);
      CHECK(third.size() == 1 && third[0]->played && Teams({third[0]->home, third[0]->away}) == losers);
      std::string how;
      CHECK(winner_of({third[0]}, c, how) != 2);
    }
    in = on, before = until;
  }
  CHECK(in.size() == 1 && ml::knockout_winner(w, ko) == *in.begin());
}

int main(int argc, char** argv) try {
  using Mode = ml::World::Mode;
  using Names = std::vector<std::string>;
  const char* data = std::getenv("PES_DATA");
  if (!data || !*data) { std::printf("PES_DATA unset: skipped\n"); return 77; }
  if (argc < 2) return 2;
  const platform::CareerSession s(data, argv[1], "eng");
  const ml::World base = platform::world_of_matches(s.vfs, s.exe);
  const auto load = platform::load_regulations(s.vfs, s.exe);
  const auto team = [&](const std::string& name) {
    const auto at = std::find_if(base.teams.begin(), base.teams.end(), [&](const ml::Team& x) { return s.names.team(x.handle) == name; });
    if (at == base.teams.end()) throw std::runtime_error(name);
    return at->handle;
  };
  struct Case { int competition; std::string person; size_t teams, groups, matches; };
  const std::vector<Case> cases{{33, "BELGIUM", 24, 6, 51},         {2, "ARSENAL", 32, 8, 125},      {3, "ANDERLECHT", 48, 12, 205}, {5, "RIVER PLATE", 32, 8, 125},
                                {8, "SEOUL", 32, 8, 126},           {27, "ALBANIA", 32, 8, 64},      {36, "NIGERIA", 14, 0, 14},     {34, "BRAZIL", 12, 3, 26},
                                {35, "JAPAN", 16, 4, 32}};
  // The laws of the nine cups: the flags of the regulations in the original's memory (captures of careers) and the fixed case of 0x14151C130; FINDINGS 2027-01-02.
  const std::map<int, Course> courses{
      // meetings, through, thirds, guests, halves, extra time, goals away: after 90 minutes, after extra time, third place, rounds {ties, legs}
      {33, {1, 2, 4, 0, false, Course::always, false, false, false, {{8, 1}, {4, 1}, {2, 1}, {1, 1}}}},
      {2, {2, 2, 0, 0, false, Course::always, true, true, false, {{8, 2}, {4, 2}, {2, 2}, {1, 1}}}},
      {3, {2, 2, 0, 8, false, Course::always, true, true, false, {{16, 2}, {8, 2}, {4, 2}, {2, 2}, {1, 1}}}},
      {5, {2, 2, 0, 0, false, Course::never, true, false, false, {{8, 2}, {4, 2}, {2, 2}, {1, 1}}}},
      {8, {2, 2, 0, 0, true, Course::always, true, false, false, {{8, 2}, {4, 2}, {2, 2}, {1, 2}}}},
      {27, {1, 2, 0, 0, false, Course::always, false, false, true, {{8, 1}, {4, 1}, {2, 1}, {1, 1}}}},
      {36, {0, 0, 0, 0, false, Course::always, false, false, true, {{6, 1}, {4, 1}, {2, 1}, {1, 1}}}},
      {34, {1, 2, 2, 0, false, Course::final_only, false, false, true, {{4, 1}, {2, 1}, {1, 1}}}},
      {35, {1, 2, 0, 0, false, Course::always, false, false, true, {{4, 1}, {2, 1}, {1, 1}}}}};
  std::map<std::string, int> decided;
  for (const Case& c : cases) {
    Mode m;
    m.kind = Mode::Kind::cup, m.competition = c.competition, m.people = {team(c.person)};
    const ml::World empty = platform::world_of_competition(s.vfs, s.exe, base, m);
    const int first = ml::entrants_regulation(m);
    for (int run = 0; run < 6; ++run) {   // the teams of the files, then five draws by lot
      const bool by_lot = run > 0;
      ml::Career game;
      game.world = empty;
      game.rng = ml::creation_generator(uint32_t(c.competition + 100 * run));
      platform::draw_teams(s.vfs, s.exe, base, game.world, s.tables, game.rng, by_lot);
      const auto list = ml::entrants_of(game.world);
      const std::set<uint32_t> each(list.begin(), list.end());
      const auto groups = ml::groups_of(game.world, first);
      std::printf("cup %d %s: %zu teams, %zu groups, %zu regulations\n", c.competition, by_lot ? "by lot" : "of the files", list.size(), groups.size(), game.world.regs.size());
      CHECK(list.size() == c.teams && each.size() == c.teams && groups.size() == c.groups && each.count(m.people[0]) && !each.count(pes::competition::kInvalidTeamHandle));
      const auto group = [&](size_t g) { Names out; for (size_t i = 0; i < ml::kGroupSize; ++i) out.push_back(s.names.team(list.at(g * ml::kGroupSize + i))); return out; };
      for (size_t i = 0; i < list.size(); ++i) std::printf("%s%s", s.names.team(list[i]).c_str(), c.groups && i % ml::kGroupSize == ml::kGroupSize - 1 ? "\n" : ", ");
      std::printf("\n");
      if (!by_lot && c.competition == 33) {
        CHECK((group(0) == Names{"TURKEY", "ITALY", "WALES", "SWITZERLAND"}));
        CHECK((group(1) == Names{"DENMARK", "FINLAND", "BELGIUM", "RUSSIA"}));
      }
      if (by_lot && c.competition == 8)
        for (size_t i = 0; i < list.size(); ++i) {
          const int32_t a = ml::association_key(base, list[i]);
          CHECK(!ml::in_asian_half(i < list.size() / 2 ? 0 : 1, a));   // the west in the first four groups, the east in the others
        }

      auto trouble = platform::begin_competition(s.vfs, s.exe, base, game.world, s.tables, game.rng);
      for (const auto& x : platform::validate_world(game.world)) trouble.push_back(x);
      int stops = 0;
      for (; stops < 60 && !ml::cup_over(game.world); ++stops) {
        const uint32_t before = game.world.date;
        ml::competition_next(game, s.tables, ml::make_date(2030, 1, 1), [&](const ml::RunEvent& e, const ml::World&, const pes::competition::Xorshift128&) {
          if (e.day) trouble.insert(trouble.end(), e.day->unsupported.begin(), e.day->unsupported.end());
        });
        if (game.world.date == before) break;
      }
      std::printf("  over %d on %d.%d.%d after %d stops, %zu matches\n", ml::cup_over(game.world), ml::date_day(game.world.date), ml::date_month(game.world.date), ml::date_year(game.world.date),
                  stops, game.world.matches.size());
      size_t left = 0;
      std::map<int, int> open_;
      for (const ml::Match& x : game.world.matches) if (!x.played) ++left, ++open_[x.reg];
      for (const auto& [reg, n] : open_) std::printf("  regulation %d: %d matches never played\n", reg, n);
      CHECK(ml::cup_over(game.world) && game.world.matches.size() == c.matches && left == 0);
      const int failed = fails;
      check_course(game.world, first, courses.at(c.competition), list, decided);
      if (fails != failed) std::printf("  cup %d, run %d: its course is wrong\n", c.competition, run);
      for (const auto& x : std::set<std::string>(trouble.begin(), trouble.end())) { std::printf("  trouble: %s\n", x.c_str()); ++fails; }
    }
  }
  for (const auto& [how, n] : decided) std::printf("decided by %s: %d\n", how.c_str(), n);
  for (const char* how : {"one match, goals", "one match, extra time", "one match, penalties", "two legs, goals", "two legs, away goals", "two legs, extra time", "two legs, penalties"})
    CHECK(decided[how] > 0);   // a way that never came up was not tried
  {
    // The AFC Champions League shows who was drawn together before a person's first quarter-final, and on no other day.
    int shown = 0, reached = 0;
    std::vector<uint32_t> clubs{team("SEOUL")};   // each of the cup's clubs in turn, until one comes so far
    for (uint32_t seed = 0; seed < clubs.size() && !reached; ++seed) {
      Mode m;
      m.kind = Mode::Kind::cup, m.competition = 8, m.people = {clubs[seed]};
      ml::Career game;
      game.world = platform::world_of_competition(s.vfs, s.exe, base, m);
      game.rng = ml::creation_generator(seed);
      platform::draw_teams(s.vfs, s.exe, base, game.world, s.tables, game.rng, false);
      if (!seed) clubs = ml::entrants_of(game.world), game.world.mode.people = {team("SEOUL")};
      platform::begin_competition(s.vfs, s.exe, base, game.world, s.tables, game.rng);
      for (int stops = 0; stops < 60 && !ml::cup_over(game.world); ++stops) {
        const ml::Match* const today = ml::match_of_today(game.world);
        const bool first = today && today->round == 51 && today->rules.leg == 0;
        const auto drawn = ml::view::drawn_today(game.world);
        CHECK(bool(drawn) == first);
        if (drawn) {
          ++shown;
          CHECK(drawn->ties.size() == 4 && std::count_if(drawn->ties.begin(), drawn->ties.end(), [&](const auto& x) { return x.teams[0] == m.people[0] || x.teams[1] == m.people[0]; }) == 1);
          std::printf("seed %u: %s\n", seed, s.names.line(game.world, drawn->title, {}).c_str());
        }
        reached += first;
        ml::competition_next(game, s.tables, ml::make_date(2030, 1, 1), nullptr);
      }
    }
    std::printf("quarter-finals reached %d, draw shown %d\n", reached, shown);
    CHECK(reached == 1 && shown == 1);
  }
  std::printf("%s\n", fails ? "FAILED" : "ok");
  return fails ? 1 : 0;
} catch (const std::exception& e) {
  std::printf("error: %s\n", e.what());
  return 1;
}
