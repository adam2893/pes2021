// Italy promotion playoff (reg 85): bracket records from synthetic league tables of reg 82, 2 to 6 entrants. No game
// data: the date table is a synthetic table of the same shape as date case 30 (days differ), the bye tables are the
// shapes read from Competition_Knockout_HasByeAfter (checked against the exe when PES_DATA is set).
#include <cstdio>
#include <cstdlib>
#include <string>
#include <tuple>
#include <vector>

#include "ml/ml_day.h"
#include "ml/standings_world.h"
#include "pc/exe_tables.h"

using namespace pes::ml;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++fails; } } while (0)

constexpr uint32_t X = 0xFFFFFFFFu;
using Rec = std::tuple<int, int, uint32_t, uint32_t, int>;  // round, leg, home, away, day of year

static MlTables tables() {
  MlTables t;
  t.competitions.formats[85].lists = {{{210, 46, 2}, {212, 46, 0}, {214, 46, 1}, {212, 52, 0}, {214, 52, 1}, {216, 53, 0}, {218, 53, 1}}};
  t.competitions.bye_tables[2] = {0, 0};
  t.competitions.bye_tables[3] = {0, 0, 1, 0};
  t.competitions.bye_tables[4] = {0, 0, 0, 0};
  t.competitions.bye_tables[5] = {1, 0, 0, 1, 1, 0};
  t.competitions.bye_tables[6] = {1, 0, 0, 0, 0, 1};
  return t;
}

// Reg 82 with club 100 + k on `pts[k]` points: wins and draws against fresh opponents; the last match is played today.
static World world(const std::vector<int>& pts) {
  World w;
  w.year = 2021;
  w.day = 150;
  w.date = make_date(2021, 5, 30);
  w.day_matches.resize(366);
  w.reg_words[82] = {};
  w.reg_words[85] = {};
  w.reg_words[85].w300 = 0x62010016;  // date mode 3 (bits 29-31)
  w.reg_words[85].w304 = 0x1DC90;
  w.reg_words[85].type = 3;
  uint32_t opp = 5000, rec = 0;
  for (size_t k = 0; k < pts.size(); ++k)
    for (int i = 0; i < pts[k] / 3 + pts[k] % 3; ++i) {
      Match m;
      m.record = rec++;
      m.reg = 82;
      m.date = make_date(2021, 5, 1);
      m.home = uint32_t(100 + k);
      m.away = opp++;
      const bool draw = i >= pts[k] / 3;
      m.goals.home = draw ? 1 : 2;
      m.goals.away = 1;
      m.played = true;
      w.matches.push_back(m);
    }
  w.matches.back().date = w.date;
  // The standings come from the clubs' competition slots: every club enters reg 82 and each result goes through the slot writer.
  w.teams.resize(opp);
  std::vector<uint32_t> clubs;
  for (uint32_t i = 0; i < opp; ++i) {
    w.teams[i].handle = i;
    if ((i >= 100 && i < 100 + pts.size()) || i >= 5000) clubs.push_back(i);
  }
  enter_competition(w, 82, clubs);
  for (const Match& m : w.matches) update_competition_slots(w, m, SlotUpdateSource::Record);
  return w;
}

static std::vector<Rec> records(const World& w, int reg) {
  std::vector<Rec> out;
  for (const Match& m : w.matches)
    if (m.reg == reg) out.push_back({m.round, m.rules.leg, m.home, m.away, day_of_year(m.date)});
  return out;
}

int main() {
  const MlTables t = tables();
  struct Case { std::vector<int> pts; std::vector<uint32_t> entrants; std::vector<Rec> want; };
  const std::vector<Case> cases = {
    {{80, 75, 70, 65, 50}, {103, 102},  // 2: the final only, two legs (round 53)
     {{0x35, 0, 103, 102, 216}, {0x35, 1, 102, 103, 218}}},
    {{80, 75, 70, 65, 60, 50}, {104, 103, 102},  // 3: bracket [e2 e1 e0 bye]: semi-final tie two legs, e0 waits in the final
     {{0x2E, 0, 104, 103, 212}, {0x2E, 1, 103, 104, 214}, {0x35, 0, X, 102, 216}, {0x35, 1, 102, X, 218}}},
    {{80, 75, 70, 69, 68, 67, 50}, {104, 103, 105, 102},  // 4: no byes, two two-legged ties
     {{0x2E, 0, 104, 103, 212}, {0x2E, 1, 103, 104, 214}, {0x2E, 0, 105, 102, 212}, {0x2E, 1, 102, 105, 214},
      {0x35, 0, X, X, 216}, {0x35, 1, X, X, 218}}},
    {{80, 75, 70, 69, 68, 67, 66, 50}, {102, 105, 106, 104, 103},  // 5: one single-leg tie (round 0x2E), byes for e0, e2, e1
     {{0x2E, 2, 105, 106, 210}, {0x34, 0, 102, X, 212}, {0x34, 1, X, 102, 214}, {0x34, 0, 104, 103, 212},
      {0x34, 1, 103, 104, 214}, {0x35, 0, X, X, 216}, {0x35, 1, X, X, 218}}},
    {{80, 75, 70, 69, 68, 67, 66, 65, 50}, {102, 105, 106, 104, 107, 103},  // 6: two single-leg ties, byes for e0 and e1
     {{0x2E, 2, 105, 106, 210}, {0x2E, 2, 104, 107, 210}, {0x34, 0, 102, X, 212}, {0x34, 1, X, 102, 214},
      {0x34, 0, X, 103, 212}, {0x34, 1, 103, X, 214}, {0x35, 0, X, X, 216}, {0x35, 1, X, X, 218}}},
  };
  for (const Case& c : cases) {
    World w = world(c.pts);
    const size_t n82 = w.matches.size();
    std::vector<uint32_t> recs;
    CHECK(create_italy_playoff(w, t.competitions, recs));
    CHECK(w.reg_teams[85] == c.entrants);
    const auto got = records(w, 85);
    CHECK(got == c.want);
    CHECK(recs.size() == c.want.size());
    if (got != c.want) {
      std::printf("n=%zu got:\n", c.entrants.size());
      for (const auto& r : got) std::printf("  %x leg %d %x v %x day %d\n", std::get<0>(r), std::get<1>(r), std::get<2>(r), std::get<3>(r), std::get<4>(r));
    }
    for (const Match& m : w.matches)  // lowest free records after reg 82's; the rules follow +0x304 (extra time, no penalties)
      if (m.reg == 85) CHECK(m.record >= n82 && m.rules.extra_time == (m.rules.leg != 0) && !m.rules.penalties);
    std::vector<uint32_t> again;
    CHECK(!create_italy_playoff(w, t.competitions, again) && again.empty());  // reg 85 exists now: nothing more
  }
  {  // an 11 point gap after 3rd (season 1): no entrants, no records
    World w = world({80, 75, 70, 59, 58, 50});
    std::vector<uint32_t> recs;
    CHECK(!create_italy_playoff(w, t.competitions, recs) && recs.empty() && records(w, 85).empty() && !w.reg_teams.count(85));
  }
  {  // the league's last match is not today, or one is still to play: nothing
    World w = world({80, 75, 70, 65, 50});
    w.matches.back().date = make_date(2021, 5, 29);
    std::vector<uint32_t> recs;
    CHECK(!create_italy_playoff(w, t.competitions, recs));
    w.matches.back().date = w.date;
    w.matches[0].played = false;
    CHECK(!create_italy_playoff(w, t.competitions, recs) && records(w, 85).empty());
  }
  {  // without the date and bye tables only the entrants are chosen
    World w = world({80, 75, 70, 65, 50});
    std::vector<uint32_t> recs;
    CHECK(create_italy_playoff(w, CompetitionTables{}, recs) && recs.empty() && w.reg_teams[85].size() == 2);
  }
  const char* data = std::getenv("PES_DATA");
  if (data && *data) {  // the exe's tables have the shapes used above
    const auto real = pes::platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
    const auto mine = tables();
    CHECK(real.competitions.rounds(85).size() == 7);
    for (const auto& [n, tab] : mine.competitions.bye_tables)  // the reader also loads the larger cups' tables; compare the 2-to-6-team ones used here
      CHECK(real.competitions.bye_tables.count(n) && real.competitions.bye_tables.at(n) == tab);
    for (size_t i = 0; i < real.competitions.rounds(85).size() && i < 7; ++i)  // same rounds and legs, other days
      CHECK(real.competitions.rounds(85)[i].round == mine.competitions.rounds(85)[i].round && real.competitions.rounds(85)[i].flags == mine.competitions.rounds(85)[i].flags);
  } else {
    std::printf("PES_DATA unset: exe table shapes not checked\n");
  }
  std::printf(fails ? "FAILED\n" : "ml_italy ok\n");
  return fails ? 1 : (data && *data) ? 0 : 77;  // 77: the exe table check did not run (reported as skipped)
}
