// The weather and the season of the manager's next match, on small made-up worlds.
#include <cstdio>

#include "ml/date.h"
#include "ml/match_weather.h"

using namespace pes::ml;
using Weather = World::MatchWeather;

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++fails; } } while (0)

namespace {

constexpr uint32_t kHome = 100u << 14, kAway = 101u << 14 | 1;
constexpr int kLeague = 17, kCup = 30;
enum : int { league_type = 1, knockout_type = 3 };

World world(int type, int kind) {
  World w;
  w.teams.resize(2);
  w.teams[0].handle = kHome, w.teams[0].stadium = 5;
  w.teams[1].handle = kAway, w.teams[1].stadium = 6;
  for (const int id : {kLeague, kCup}) {
    World::RegWords r;
    r.type = id == kLeague ? league_type : type, r.kind = kind;
    r.w300 = 1u << 25;                       // a European one
    r.w308 = id == kLeague ? 1u << 23 : 0;   // where the home club's league is looked for
    w.regs.push_back({id, 0});
    w.reg_words[id] = r;
  }
  w.reg_teams[kLeague] = {kHome, kAway};
  return w;
}
Match match(int reg, int round, int leg = 0) {
  Match m;
  m.reg = reg, m.round = round, m.home = kHome, m.away = kAway, m.rules.leg = leg;
  return m;
}
MlTables tables() {
  MlTables t;
  t.competitions.weather.part_of_league = {{kLeague, 4}};
  t.competitions.weather.rows = {{.part = 2, .months = {1, 2, 3}, .shares = {100, 0, 0, 0, 0}}, {.part = 4, .months = {1, 2, 12}, .shares = {40, 20, 15, 15, 10}}};
  t.competitions.weather.snow = {5};
  return t;
}
bool is(const Weather& w, Weather::Sky sky, int strength) { return w.sky == sky && w.strength == strength; }

void weather() {
  World w = world(knockout_type, 1);
  MlTables t = tables();
  const uint32_t january = make_date(2021, 1, 9);
  const Match m = match(kCup, 0);
  const auto at = [&](int roll) { return match_weather(w, t, m, january, roll); };
  CHECK(is(at(0), Weather::fine, 0) && is(at(39), Weather::fine, 0));
  CHECK(is(at(40), Weather::rain, 0) && is(at(59), Weather::rain, 0) && is(at(60), Weather::rain, 1) && is(at(74), Weather::rain, 1) && is(at(75), Weather::rain, 2) && is(at(89), Weather::rain, 2));
  CHECK(is(at(90), Weather::snow, 2) && is(at(99), Weather::snow, 2));
  t.competitions.weather.snow.clear();
  CHECK(is(at(90), Weather::fine, 0));        // where no snow can lie it is fine
  t.competitions.weather.part_of_league.clear();
  CHECK(is(at(99), Weather::fine, 0));        // a league without a part of the world has the second
  t = tables();
  t.competitions.weather.roofed = {5};
  CHECK(is(at(99), Weather::fine, 2));
  t = tables();
  CHECK(is(match_weather(w, t, m, make_date(2021, 7, 9), 99), Weather::fine, 2));   // no row for the month
  CHECK(is(match_weather(w, MlTables{}, m, january, 99), Weather::fine, 2));
}

void always_fine() {
  const MlTables t = tables();
  const uint32_t january = make_date(2021, 1, 9);
  const auto fine = [&](const World& w, const Match& m) { return is(match_weather(w, t, m, january, 99), Weather::fine, 2); };
  for (const int kind : {2, 8, 48, 91, 97}) CHECK(fine(world(knockout_type, kind), match(kCup, 0)));
  for (const int kind : {1, 9, 47, 92}) CHECK(!fine(world(knockout_type, kind), match(kCup, 0)));
  const World cup = world(knockout_type, 1);
  CHECK(fine(cup, match(kCup, 0x34)) && fine(cup, match(kCup, 0x35)) && !fine(cup, match(kCup, 0x33)));
  CHECK(fine(cup, match(kCup, 0x2E)) && !fine(cup, match(kCup, 0x2E, 1)));
  World nations = cup;
  nations.reg_words[kCup].w230 = 1;
  CHECK(fine(nations, match(kCup, 0)));
  World league = cup;
  for (int i = 0; i < 4; ++i) league.matches.push_back(match(kLeague, i));
  CHECK(fine(league, match(kLeague, 0)) && !fine(league, match(kLeague, 1)) && !fine(league, match(kLeague, 2)) && fine(league, match(kLeague, 3)));
}

void winter() {
  World w = world(knockout_type, 1);
  const Match m = match(kCup, 0);
  const auto in = [&](int month) { return match_in_winter(w, m, make_date(2021, uint32_t(month), 9)); };
  for (int month = 1; month <= 12; ++month) CHECK(in(month) == (month <= 3 || month >= 10));
  w.reg_words[kCup].w300 = 5u << 25;          // South America: in July and August a number decides
  for (int month = 1; month <= 12; ++month) CHECK(in(month) == (month == 7 || month == 8 ? std::nullopt : std::optional(false)));
  w.reg_words[kCup].w300 = 6u << 25;
  for (int month = 1; month <= 12; ++month) CHECK(in(month) == false);
}

void own_ground() {
  World w = world(league_type, 1);
  const Match m = match(kLeague, 3);
  CHECK(!on_own_ground(w, m));
  keep_own_ground(w, m, {2, 0});
  CHECK(w.own_ground.grass == 1 && w.own_ground.pitch == 1);
  w.teams[0].user = true;
  CHECK(on_own_ground(w, m));
  keep_own_ground(w, m, {2, 0});
  CHECK(w.own_ground.grass == 2 && w.own_ground.pitch == 0);
  CHECK(!hour_is_fixed(w, m));
  for (const int kind : {2, 3, 4}) CHECK(hour_is_fixed(world(league_type, kind), m));
}

}  // namespace

int main() {
  weather();
  always_fine();
  winter();
  own_ground();
  std::printf("match_weather: %d failures\n", fails);
  return fails != 0;
}
