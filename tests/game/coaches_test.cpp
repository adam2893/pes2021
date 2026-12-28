// S1e package B: the coaches against captures.
//  1. The draws of the coach market on 1 July 2022, from the generator state probe 48 logged before them: countries, clubs, their order and the day.
//  2. The nine captured changes with both states at hand: coaches, line-ups, recent coaches and messages after make_coach_move equal the later capture.
//  3. The coach of the year: the winners noted on the day of a final, the decision and the publication.
// Skips (77) without PES_DATA / PES_PRIVATE.
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "ml/calendar.h"
#include "ml/coaches.h"
#include "ml/date.h"
#include "ml/messages.h"
#include "ml/ml_day.h"
#include "ml/regulation_queries.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"

namespace {
using namespace pes::ml;

int g_bad = 0;
void check(bool ok, const std::string& what) { std::printf("%s %s\n", ok ? "ok  " : "BAD ", what.c_str()); g_bad += !ok; }

World load(const std::string& path) {
  std::ifstream f(path, std::ios::binary);
  const std::vector<uint8_t> e{std::istreambuf_iterator<char>(f), {}};
  return pes::platform::load_ml_world(e);
}

// The generator before the first draw made at `site` in the step of day 180 (a line "S <state>", then one line per draw with its return address).
std::optional<pes::competition::Xorshift128> state_before(const std::string& log, const std::string& site) {
  std::ifstream f(log);
  pes::competition::Xorshift128 r;
  bool in = false, have = false;
  for (std::string l; std::getline(f, l);) {
    if (l.rfind("DAY ", 0) == 0) { in = l.find("day=180 ") != std::string::npos; have = false; continue; }
    if (!in) continue;
    if (!have && l.rfind("S ", 0) == 0) { for (size_t k = 0; k < 4; ++k) r.s[k] = uint32_t(std::stoul(l.substr(2 + 9 * k, 8), nullptr, 16)); have = true; }
    else if (have && ((l.rfind("B ", 0) == 0 && l.size() > 10) || l.rfind("N ", 0) == 0)) {
      if (l.find(site) != std::string::npos) return r;
      r.next();
    }
  }
  return std::nullopt;
}

void market_draw(const std::string& dir, const MlTables& t) {
  World w = load(dir + "probe48/edit48_5.bin");
  const auto countries = coach_market_clubs(w);
  check(countries.size() == 21 && std::all_of(countries.begin(), countries.end(), [](const auto& c) { return c.size() == 3; }), "21 countries give three clubs each");
  auto rng = state_before(dir + "probe48/run48.log", "140fa1e66");
  check(rng.has_value(), "the log holds the draws");
  if (!rng) return;
  coach_market_day(w, t, countries, make_date(2022, 7, 1), *rng);
  std::string got;
  for (const CoachMove& m : w.coach_moves) got += " " + std::to_string(m.coach) + ">" + std::to_string(m.to & 0x3FFF) + "@" + std::to_string(day_of_year(m.date));
  check(got == " 152>344@182 344>360@182 360>152@182", "probe 48, drawn moves:" + got);
}

struct Case { const char* before; const char* after; const char* tables = nullptr; bool season_switch = false; };  // tables: the last capture before the draw
const Case kCases[] = {
    {"probe42/edit42_15.bin", "probe42/edit42_16.bin", "probe42/edit42_7.bin"},
    {"probe47/edit47_11.bin", "probe47/edit47_12.bin", "probe47/edit47_11.bin", true},
    {"probe48/edit48_6.bin", "probe48/edit48_7.bin", "probe48/edit48_5.bin"},
    {"probe51/edit51_2.bin", "probe51/edit51_3.bin"},
    {"probe70/out/edit70_lay.bin", "probe70/out/edit70_aug.bin"},
    {"probe74/out/edit74_1.bin", "probe74/out/edit74_2.bin"},
    {"probe113/out/edit113_2.bin", "probe113/out/edit113_3.bin"},
    {"probe114/out/edit114_20230701.bin", "probe114/out/edit114_20230802.bin", "probe114/out/edit114_20230630.bin"},
    {"probe114/out/edit114_20240103.bin", "probe114/out/edit114_20240201.bin", "probe114/out/edit114_20231231.bin"},
};

std::vector<World::Message> notices(const World& w) {
  std::vector<World::Message> out;
  for (const auto& m : w.messages) if (m.id == msg::kCoachChanged) out.push_back(m);
  std::sort(out.begin(), out.end(), [](const auto& a, const auto& b) { return a.w20 < b.w20; });
  return out;
}

void captured_move(const std::string& dir, const Case& c, const MlTables& t) {
  World w = load(dir + c.before);
  const World ref = load(dir + c.after);
  const std::string name = c.after;
  // The ring as the later capture's recent coaches tell it: the first move, then the coach who follows him, and so on.
  if (ref.recent_coaches.size() < 3) return check(false, name + ": recent coaches");
  const std::vector<uint16_t> order(ref.recent_coaches.end() - 3, ref.recent_coaches.end());
  std::vector<uint32_t> clubs;
  std::map<uint32_t, bool> origin_kept;  // club -> the squad his new coach had is the same in the later capture (a sale there changes the takers he brings)
  for (const uint16_t coach : order) {
    const Team* from = team_of_coach(w, coach);
    const Team* to = team_of_coach(ref, coach);
    if (!from || !to || from->handle == to->handle) return check(false, name + ": the recent coaches moved");
    clubs.push_back(from->handle);
    origin_kept[to->handle] = from->roster == ref.team_of(from->handle)->roster;
    w.coach_moves.push_back({coach, to->handle, from->handle, w.date});
  }
  check(w.coach_moves[1].to == clubs[0] && w.coach_moves[2].to == clubs[1] && w.coach_moves[0].to == clubs[2], name + ": every move fills the club of the one before");
  std::swap(w.coach_moves[1], w.coach_moves[2]);  // as the market queues them
  const uint32_t notice = notices(ref).empty() ? ref.date : notices(ref)[0].date;
  if (c.season_switch) w.players = ref.players, w.dev = ref.dev;  // the players develop before the coaches move
  const bool one_day = day_number(ref.date) - day_number(w.date) <= 1;
  for (CoachMove& m : w.coach_moves) m.date = notice;
  pes::competition::Xorshift128 none;
  coach_moves_day(w, t, notice, none);
  check(w.coach_moves.empty() && w.recent_coaches == ref.recent_coaches, name + ": recent coaches in order");
  if (c.tables) {
    size_t listed = 0;
    for (const auto& country : coach_market_clubs(load(dir + c.tables)))
      listed += size_t(std::count_if(country.begin(), country.end(), [&](uint32_t h) { return std::count(clubs.begin(), clubs.end(), h) != 0; }));
    check(listed == 3, name + ": " + std::to_string(listed) + " of 3 clubs among the last three of their leagues");
  }
  size_t coaches = 0, tactics = 0, squads = 0, lineups = 0, brought = 0, takers = 0;
  for (const uint32_t h : clubs) {
    const Team &a = *w.team_of(h), &b = *ref.team_of(h);
    coaches += a.coach == b.coach;
    tactics += a.tactics.blocks == b.tactics.blocks;  // all 160 bytes of each
    std::vector<uint32_t> x = a.roster, y = b.roster;
    if (!one_day || x != y) continue;  // the squad changed too
    ++squads;
    lineups += a.slots == b.slots && a.captain == b.captain;
    if (origin_kept[h]) ++brought, takers += a.tactics.takers == b.tactics.takers;
  }
  check(coaches == 3 && tactics == 3, name + ": coaches and tactics of 3 clubs");
  if (squads) check(lineups == squads, name + ": slots and captain of " + std::to_string(lineups) + " of " + std::to_string(squads) + " clubs with the same squad");
  if (brought) check(takers == brought, name + ": set-piece takers of " + std::to_string(takers) + " of " + std::to_string(brought) + " of them, whose coach left an unchanged squad");
  size_t others = 0;
  for (const Team& t : ref.teams) others += t.coach != w.team_of(t.handle)->coach;
  check(others == 0, name + ": every other coach stays");
  if (one_day) {
    const auto a = notices(w), b = notices(ref);
    check(b.size() == 3 && a == b, name + ": 3 messages");
  }
}

// The day of the last match of a competition, its parts included.
uint32_t last_day(const World& w, int reg) {
  uint32_t last = 0;
  for (const Match& m : w.matches)
    if (m.recorded && regulation_parent_or_self(w, m.reg) == reg && (last == 0 || date_before(last, m.date))) last = m.date;
  return last;
}

uint32_t event_day(const World& w, int type, int year) {
  for (uint32_t d = make_date(year, 9, 1); date_year(d) == year; d = date_from_day_number(day_number(d) + 1))
    if (calendar_has_event(w, type, d)) return d;
  return 0;
}

void coach_of_year(const std::string& dir) {
  pes::competition::Xorshift128 rng;
  struct Final { const char* capture; CoachOfYear::Title title; int reg; };
  for (const Final& f : {Final{"probe40/edit40_2.bin", CoachOfYear::ChampionsLeague, 4}, Final{"probe49/edit49_1.bin", CoachOfYear::WorldCup, 35},
                         Final{"probe45/edit45_19.bin", CoachOfYear::ClubWorldCup, 1}}) {
    World w = load(dir + f.capture);
    const CoachOfYear ref = w.coach_of_year;
    w.coach_of_year.winners[f.title] = {};
    w.date = last_day(w, f.reg);
    w.day = calendar_row(w.date);
    if (w.date) coach_of_year_day(w, rng);
    check(ref.winners[f.title].coach != kNoCoach && w.coach_of_year == ref, std::string(f.capture) + ": winner of competition " + std::to_string(f.reg));
  }
  World w = load(dir + "probe41/edit41_s2.bin");  // August 2021; the decision and the publication of that autumn
  const World decided = load(dir + "probe45/edit45_1.bin"), published = load(dir + "probe45/edit45_19.bin");
  w.date = event_day(w, 41, 2021);
  if (w.date) coach_of_year_day(w, rng);
  check(w.date && w.coach_of_year == decided.coach_of_year, "2021: decided, as captured on 18 November");
  w.date = event_day(w, 42, 2021);
  if (w.date) coach_of_year_day(w, rng);
  check(w.date && w.coach_of_year.published == published.coach_of_year.published && w.coach_of_year.year == 2021, "2021: published, as captured in December");

  // The first year goes by the club ranking. Its state in November 2020 is not captured: the coach captured in March must be one the draw can give.
  World y = load(dir + "probe33/edit33.bin");
  const CoachOfYear::Prize first = y.coach_of_year.published;
  size_t hits = 0;
  if (const uint32_t day = event_day(w, 41, 2021)) {
    y.date = make_date(2020, date_month(day), int(day >> 24));
    y.calendar[size_t(calendar_row(y.date))][0] = {41, 0xFFFF, y.date};
    for (uint32_t seed = 1; seed <= 200; ++seed) {
      rng.s = {seed, seed * 7, seed * 13, seed * 31};
      World x = y;
      x.coach_of_year = {};
      coach_of_year_day(x, rng);
      hits += x.coach_of_year.decided == first;
    }
  }
  check(hits > 0, "2020: the captured coach is one of the three (" + std::to_string(hits) + " of 200 states)");
}
}  // namespace

int main() {
  const char *data = std::getenv("PES_DATA"), *priv = std::getenv("PES_PRIVATE");
  if (!data || !priv) { std::puts("skipped: PES_DATA / PES_PRIVATE not set"); return 77; }
  const std::string dir = std::string(priv) + "/";
  MlTables t;
  t.development.rating = pes::platform::read_rating_tables(std::string(data) + "/../PES2021.exe");
  market_draw(dir, t);
  for (const Case& c : kCases) captured_move(dir, c, t);
  coach_of_year(dir);
  std::printf("%d bad\n", g_bad);
  return g_bad != 0;
}
