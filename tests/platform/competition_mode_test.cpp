// The modes League and Cup on the installed files, played to their ends by the rules alone (every match simulated). Needs PES_DATA (77 otherwise).
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <map>
#include <set>
#include <string>

#include "career_session.h"
#include "ml/calendar.h"
#include "ml/career_view.h"
#include "ml/competition_day.h"
#include "ml/competition_mode.h"
#include "ml/competition_view.h"
#include "ml/date.h"
#include "ml/regulation_queries.h"
#include "ml/standings_world.h"
#include "ml/world_save.h"
#include "ml/world_state.h"
#include "pc/construct_competition.h"
#include "pc/construct_world.h"

using namespace pes;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("line %d: %s\n", __LINE__, #c); ++fails; } } while (0)

namespace {
using Mode = ml::World::Mode;

std::string date_text(uint32_t d) { return std::to_string(ml::date_day(d)) + "/" + std::to_string(ml::date_month(d)) + "/" + std::to_string(ml::date_year(d)); }

struct Game {
  const platform::CareerSession& s;
  ml::Career c;
  std::vector<std::string> trouble;

  Game(const platform::CareerSession& session, const ml::World& base, const Mode& mode, uint32_t seed) : s(session) {
    c.world = platform::world_of_competition(s.vfs, s.exe, base, mode);
    c.rng = ml::creation_generator(seed);
    if (ml::own_rules(mode)) platform::draw_teams(s.vfs, s.exe, base, c.world, s.tables, c.rng, true);
    trouble = platform::begin_competition(s.vfs, s.exe, base, c.world, s.tables, c.rng);
    for (const auto& x : platform::validate_world(c.world)) trouble.push_back(x);
  }
  void on(uint32_t until = ml::make_date(2030, 1, 1)) {
    ml::competition_next(c, s.tables, until, [&](const ml::RunEvent& e, const ml::World&, const pes::competition::Xorshift128&) {
      if (e.day) trouble.insert(trouble.end(), e.day->unsupported.begin(), e.day->unsupported.end());
    });
  }
  void report(const char* name) {
    std::set<std::string> each(trouble.begin(), trouble.end());
    for (const auto& x : each) { std::printf("%s: %s\n", name, x.c_str()); ++fails; }
  }
};

// A season of a League has no transfers, money, growth, objectives, messages or news: only what the matches and the calendar decide may differ.
void nothing_of_a_career(const ml::World& first, const ml::World& last) {
  // Changed by matches, by the days and by the turn of the season itself: results, tables, players' state and records, line-ups made again around injured and
  // barred players, the clubs' ranking, the season's first day. Everything else of the world stays as it was.
  static const std::set<std::string> by_matches{"all", "calendar", "competition_slots", "competitions", "duty", "match_results", "matches", "misc", "player_13c", "players", "team_captain", "teams"};
  const pes::competition::Xorshift128 none{};
  const auto a = world_state::snapshot(first, none), b = world_state::snapshot(last, none);
  const std::map<std::string, std::string> before(a.begin(), a.end()), after(b.begin(), b.end());
  for (const auto& [part, bytes] : after)
    if (!by_matches.count(part) && (!before.count(part) || before.at(part) != bytes)) std::printf("changed by a season of a League: %s\n", part.c_str()), ++fails;
  CHECK(first.players.size() == last.players.size());
  for (size_t i = 0; i < std::min(first.players.size(), last.players.size()); ++i) {
    const ml::Player &x = first.players[i], &y = last.players[i];
    if (x.age != y.age || x.wage != y.wage || x.contract_year != y.contract_year || x.contract_month != y.contract_month || x.loan_end != y.loan_end || x.loan_owner != y.loan_owner ||
        x.growth != y.growth || x.age_adj != y.age_adj || x.morale != y.morale) { std::printf("player %zu is another\n", i), ++fails; break; }
  }
  uint32_t word = 0;
  for (size_t i = 0; i < std::min(first.players.size(), last.players.size()); ++i) word |= first.players[i].w13c ^ last.players[i].w13c;
  std::printf("bits of the players' state word changed: %08x\n", word);
  CHECK(first.teams.size() == last.teams.size());
  size_t rosters = 0, budgets = 0;
  for (size_t i = 0; i < std::min(first.teams.size(), last.teams.size()); ++i) rosters += first.teams[i].roster != last.teams[i].roster, budgets += first.teams[i].cpu_budget != last.teams[i].cpu_budget;
  std::printf("squads changed: %zu, budgets changed: %zu\n", rosters, budgets);
  CHECK(!rosters && !budgets && first.cpu_club_budgets == last.cpu_club_budgets && first.renew_thr == last.renew_thr);
  CHECK(last.news.empty() && last.mailbox.empty() && last.talks_news.empty() && last.training_news.empty() && last.transfer_news.empty());
}
}  // namespace

int main(int argc, char** argv) try {
  const char* data = std::getenv("PES_DATA");
  if (!data || !*data) { std::printf("PES_DATA unset: skipped\n"); return 77; }
  if (argc < 2) return 2;
  platform::CareerSession s(data, argv[1], "eng");
  const ml::World base = platform::world_of_matches(s.vfs, s.exe);
  const auto team = [&](const char* name) {
    const auto at = std::find_if(base.teams.begin(), base.teams.end(), [&](const ml::Team& x) { return s.names.team(x.handle) == name; });
    if (at == base.teams.end()) throw std::runtime_error(name);
    return at->handle;
  };
  const uint32_t anderlecht = team("ANDERLECHT"), arsenal = team("ARSENAL");
  const auto show = [&](const ml::World& w) {
    for (const ml::Match& m : w.matches)
      std::printf("  %s reg %d round %d: %s %d-%d %s%s\n", date_text(m.date).c_str(), m.reg, m.round, s.names.team(m.home).c_str(), m.goals.home, m.goals.away, s.names.team(m.away).c_str(), m.played ? "" : " to come");
  };

  const auto events = [](const ml::World& w) { for (int e : ml::calendar_day_events(w, w.date)) std::printf("    event %d\n", e); };
  {  // four teams in a knockout with a match for the third place: the dates the original plays it on
    Mode m;
    m.kind = Mode::Kind::cup, m.competition = ml::kKonamiCup, m.people = {anderlecht}, m.format = Mode::Format::knockout, m.teams = 4, m.third_place = 1;
    Game g(s, base, m, 7);
    CHECK(ml::entrants_of(g.c.world).size() == 4);
    int stops = 0;
    while (!ml::cup_over(g.c.world) && stops < 5) { g.on(), ++stops; if (std::getenv("SHOW")) std::printf("stop %s\n", date_text(g.c.world.date).c_str()), show(g.c.world); }
    show(g.c.world);
    CHECK(g.c.world.matches.size() == 4 && ml::cup_over(g.c.world) && stops <= 3);
    const uint32_t end = g.c.world.date;
    g.on();
    CHECK(g.c.world.date == end);
    g.report("cup of four");
  }
  for (const int teams : {8, 32}) {
    Mode m;
    m.kind = Mode::Kind::cup, m.competition = ml::kKonamiCup, m.people = {anderlecht, arsenal}, m.format = Mode::Format::groups, m.teams = uint8_t(teams);
    Game g(s, base, m, 11);
    for (int i = 0; i < 40 && !ml::cup_over(g.c.world); ++i) g.on();
    std::printf("groups of %d: over %d on %s, %zu matches\n", teams, ml::cup_over(g.c.world), date_text(g.c.world.date).c_str(), g.c.world.matches.size());
    CHECK(ml::cup_over(g.c.world) && g.c.world.matches.size() == size_t(teams / 4 * 6 + teams / 2 - 1));
    g.report("cup with groups");
  }
  for (const int teams : {3, 20}) {
    Mode m;
    m.kind = Mode::Kind::league, m.competition = ml::kKonamiLeague, m.people = {anderlecht}, m.teams = uint8_t(teams), m.cards = 4;
    Game g(s, base, m, 5);
    g.on();
    std::printf("KONAMI League of %d: first stop %s\n", teams, date_text(g.c.world.date).c_str());
    int stops = 1;
    while (!ml::regulation_complete(g.c.world, ml::kKonamiLeagueTable) && stops < 60) g.on(), ++stops;
    std::printf("  over on %s after %d stops, %zu matches\n", date_text(g.c.world.date).c_str(), stops, g.c.world.matches.size());
    for (int i = 0; i < 4; ++i) g.on(), std::printf("  then %s\n", date_text(g.c.world.date).c_str()), events(g.c.world);
    g.report("KONAMI League");
  }
  for (const bool two : {false, true}) {
    Mode m;
    const auto table = platform::load_regulations(s.vfs, s.exe);
    const auto league = std::find_if(table.begin(), table.end(), [](const ml::Regulation& r) { return r.id == 17; });
    m.kind = Mode::Kind::league, m.competition = league->comp, m.people = {arsenal};
    if (two) m.people.push_back(base.reg_teams.at(league->id)[3]);
    Game g(s, base, m, 5);
    const auto counts = [&](const char* when) {
      if (!std::getenv("SHOW")) return;
      for (const int reg : {51, 166, 167, 119, 168, 169}) {
        int n = 0, last = 0;
        for (const ml::Match& x : g.c.world.matches) if (x.reg == reg) ++n, last = std::max(last, int(x.round));
        std::printf("%s reg %d: %zu teams, %d matches, last round %d\n", when, reg, g.c.world.reg_teams.count(reg) ? g.c.world.reg_teams.at(reg).size() : 0, n, last);
      }
    };
    counts("start");
    const ml::World first = g.c.world;
    CHECK(ml::view::game_competition(first) == league->id);
    if (!two) CHECK(ml::view::own_competitions(first).front().competition != league->id);   // of one person a European cup stands first; two play no cups
    std::printf("league %d: %zu regulations, %zu matches\n", m.competition, g.c.world.regs.size(), g.c.world.matches.size());
    for (int i = 0; i < 160 && ml::date_before(g.c.world.date, ml::make_date(std::getenv("SHOW") ? 2021 : 2022, std::getenv("SHOW") ? 7 : 9, 1)); ++i) g.on(), std::printf("%s ", date_text(g.c.world.date).c_str());
    std::printf("\n");
    if (std::getenv("SHOW")) {
      std::map<int, int> undated;
      for (const ml::Match& x : g.c.world.matches) if (!ml::has_date(x.date)) ++undated[x.reg];
      counts("later");
      for (const auto& [reg, n] : undated) std::printf("undated: reg %d, %d matches\n", reg, n);
    }
    g.report("league");
    nothing_of_a_career(first, g.c.world);
  }
  std::printf("%s\n", fails ? "FAILED" : "ok");
  return fails ? 1 : 0;
} catch (const std::exception& e) {
  std::printf("exception: %s\n", e.what());
  return 1;
}
