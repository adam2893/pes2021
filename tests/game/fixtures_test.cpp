// league_round_table: structural properties of a round robin, for even and odd team counts and 1-3 legs.
#include <cstdio>
#include <fstream>
#include <algorithm>
#include <map>
#include <sstream>
#include <string>
#include <set>
#include <cstdlib>
#include "competition/fixtures.h"
#include "pe_read.h"
#include "formats/pesdb/pesdb.h"
#include "vfs/vfs.h"

using namespace pes::competition;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

static void check(uint32_t n, uint32_t legs, bool first_home) {
  const auto t = league_round_table(n, legs, first_home);
  const uint32_t size = n + (n & 1), rounds = league_round_count(n, legs), per_leg = size - 1;
  CHECK(t.size() == legs && rounds == per_leg * legs);
  for (uint32_t leg = 0; leg < legs; ++leg) {
    const auto& m = t[leg];
    std::vector<std::set<uint32_t>> playing(rounds);  // teams playing in each round
    for (uint32_t i = 0; i < n; ++i) {
      CHECK(m[i][i].round == 55 && m[i][i].home == 2);
      for (uint32_t j = 0; j < n; ++j) {
        if (i == j) continue;
        const auto a = m[i][j], b = m[j][i];
        CHECK(a.round == b.round && a.home + b.home == 1);           // mirrored, one side at home
        CHECK(a.round >= per_leg * leg && a.round < per_leg * (leg + 1));  // inside this leg's rounds
        if (i < j) { CHECK(playing[a.round].insert(i).second && playing[a.round].insert(j).second); }  // once per round
        if (leg > 0) { CHECK(t[leg - 1][i][j].home + a.home == 1); }  // home and away swap between legs
      }
      if (n & 1) { CHECK(m[i][n].round == 55 && m[i][n].home == 2); }  // the dummy column stays empty (bye)
    }
    for (uint32_t r = per_leg * leg; r < per_leg * (leg + 1); ++r) {
      CHECK(playing[r].size() == ((n & 1) ? n - 1 : n));  // everyone plays, except one bye when odd
    }
  }
}

// Replay of tests/behaviour/competition/fixtures_2026-11-03.txt: every league's table at RoundTable's return,
// cell by cell (shape and flag from its RTE line); with PES_DATA also the big-league calendars (case 5 ids).
struct Shape { uint32_t legs = 0, teams = 0; bool flag = false; };
static std::map<unsigned, Shape> shapes;
static void replay(const char* path) {
  std::ifstream f(path);
  int cells = 0;
  std::map<unsigned, RoundTable> tables;
  for (std::string l; std::getline(f, l);) {
    if (l.rfind("RTE ", 0) == 0) {
      unsigned n, id, fl, legs, size, odd;
      if (std::sscanf(l.c_str(), "RTE n=%u id=%u flag=%u legs=%u size=%u odd=%u", &n, &id, &fl, &legs, &size, &odd) == 6)
        shapes[id] = {legs, size - odd, fl != 0};
      continue;
    }
    if (l.rfind("RTR ", 0) != 0) continue;
    std::istringstream in(l.substr(4));
    unsigned id = 0, leg = 0, row = 0; char colon = 0;
    in >> id >> leg >> row >> colon;
    CHECK(shapes.count(id) == 1);
    auto& t = tables[id];
    if (t.empty()) t = league_round_table(shapes[id].teams, shapes[id].legs, shapes[id].flag);
    for (unsigned j = 0;; ++j) {
      unsigned r = 0, h = 0; char comma = 0;
      if (!(in >> r >> comma >> h)) break;
      CHECK(leg < t.size() && row < t[leg].size() && j < t[leg][row].size() && t[leg][row][j].round == r && t[leg][row][j].home == h);
      ++cells;
    }
  }
  CHECK(shapes.size() == 20 && cells == 12416);
  std::printf("replay: %zu leagues, %d cells\n", shapes.size(), cells);
}

static void calendar_unit() {
  std::vector<RoundDate> base;
  for (int r = 0; r < 6; ++r) base.push_back({100 + r, r, 2});
  const int32_t d14[] = {1, 3}, d16[] = {4}, d18[] = {5};
  auto c = big_league_calendar(base, 14, d14, d16, d18);
  CHECK(c.size() == 4 && c[0].day == 100 && c[1].day == 102 && c[2].day == 104 && c[3].day == 105);
  CHECK(c[0].round == 0 && c[1].round == 1 && c[2].round == 2 && c[3].round == 3);
  CHECK(big_league_calendar(base, 16, d14, d16, d18).size() == 5);
  CHECK(big_league_calendar(base, 18, d14, d16, d18).back().day == 104);
  CHECK(big_league_calendar(base, 19, d14, d16, d18).size() == 6);
}

// The game's own tables (pinned exe, FINDINGS 2026-11-03 fixture dates): 38-entry base and the three drop lists.
static void calendar_exe(const char* data, const char* capture) {
  const std::string exe = std::string(data) + "/../PES2021.exe";
  const std::string b = pe_read(exe, 0x14298ed80, 38 * 12), l14 = pe_read(exe, 0x14298ef78, 48),
                    l16 = pe_read(exe, 0x14298ef58, 32), l18 = pe_read(exe, 0x14298ef48, 16);
  const int f0 = fails;
  CHECK(b.size() == 38 * 12 && l14.size() == 48 && l16.size() == 32 && l18.size() == 16);
  if (fails != f0) return;
  std::vector<RoundDate> base;
  for (int i = 0; i < 38; ++i) base.push_back({int32_t(pe_u32(b, i * 12)), int32_t(pe_u32(b, i * 12 + 4)), int32_t(pe_u32(b, i * 12 + 8))});
  auto list = [](const std::string& s) { std::vector<int32_t> v; for (size_t i = 0; i < s.size(); i += 4) v.push_back(int32_t(pe_u32(s, i))); return v; };
  const auto d14 = list(l14), d16 = list(l16), d18 = list(l18);
  CHECK(base.front().day == 233 && base.back().day == 142);  // season from 21 Aug to 22 May (day of year)
  for (int i = 0; i < 38; ++i) CHECK(base[i].round == i && base[i].flags == 2);
  CHECK(big_league_calendar(base, 20, d14, d16, d18).size() == 38);
  CHECK(big_league_calendar(base, 18, d14, d16, d18).size() == 34);
  CHECK(big_league_calendar(base, 16, d14, d16, d18).size() == 30);
  CHECK(big_league_calendar(base, 14, d14, d16, d18).size() == 26);
  // A double round robin of n teams needs 2(n-1) rounds: the calendar sizes match 20, 18, 16, 14 teams exactly.
  for (uint32_t n : {20u, 18u, 16u, 14u}) CHECK(big_league_calendar(base, n, d14, d16, d18).size() == league_round_count(n, 2));
  // Game's date lists for the case-5 ids (FootballLife: 17-22, 50, 99, 116, 118), teams from the RTE shapes.
  std::ifstream f(capture);
  int lists = 0;
  for (std::string l; std::getline(f, l);) {
    unsigned id = 0, n = 0;
    if (std::sscanf(l.c_str(), "DT id=%u n=%u:", &id, &n) != 2) continue;
    if (!((id >= 17 && id <= 22) || id == 50 || id == 99 || id == 116 || id == 118) || !shapes.count(id)) continue;
    const auto want = big_league_calendar(base, shapes[id].teams, d14, d16, d18);
    std::istringstream in(l.substr(l.find(':') + 1));
    size_t k = 0;
    for (int d, r, fl;; ++k) {
      char c1, c2;
      if (!(in >> d >> c1 >> r >> c2 >> fl)) break;
      CHECK(k < want.size() && want[k].day == d && want[k].round == r && want[k].flags == fl);
    }
    CHECK(k == n && n == want.size());
    ++lists;
  }
  CHECK(lists == 9);
  {  // Premier League schedule from the captured team handles: every match gets a day, no team twice a day.
    std::ifstream g(capture);
    std::vector<uint32_t> teams;
    for (std::string l; std::getline(g, l);)
      if (l.rfind("RTT id=17 ", 0) == 0) {
        std::istringstream in(l.substr(l.find("flag=") + 7));
        for (std::string h; in >> h;) teams.push_back(uint32_t(std::stoul(h, nullptr, 16)));
      }
    CHECK(teams.size() == 20);
    const auto cal = big_league_calendar(base, 20, d14, d16, d18);
    std::map<int32_t, std::set<uint32_t>> busy;
    int placed = 0;
    for (const auto& m : league_matches(league_round_table(20, 2, false), teams)) {
      const int32_t day = match_day(cal, m.round);
      CHECK(day >= 0);
      CHECK(busy[day].insert(m.slot14).second && busy[day].insert(m.slot18).second);
      ++placed;
    }
    CHECK(placed == 380 && busy.size() == 38);
  }
  {  // Replay of the game's own Premier League schedule (tests/behaviour/competition/schedule_2026-11-03.txt):
     // every match in creation order, its round and kind bits, both team slots and its day.
    std::vector<uint32_t> teams;
    std::ifstream g(capture);
    for (std::string l; std::getline(g, l);)
      if (l.rfind("RTT id=17 ", 0) == 0) {
        std::istringstream in(l.substr(l.find("flag=") + 7));
        for (std::string h; in >> h;) teams.push_back(uint32_t(std::stoul(h, nullptr, 16)));
      }
    const auto ms = league_matches(league_round_table(20, 2, false), teams);
    const auto cal = big_league_calendar(base, 20, d14, d16, d18);
    std::ifstream sch(std::string(SOURCE_DIR) + "/tests/behaviour/competition/schedule_2026-11-03.txt");
    size_t k = 0;
    for (std::string l; std::getline(sch, l);) {
      unsigned day, id, rec0, w4, a, b;
      if (std::sscanf(l.c_str(), "PM day=%u id=%u rec0=%u w4=%x a=%x b=%x", &day, &id, &rec0, &w4, &a, &b) != 6) continue;
      CHECK(k < ms.size() && id == k && rec0 == id && (w4 & 0xffff) == 17 && ((w4 >> 16) & 0xfff) == ms[k].round &&
            ((w4 >> 28) & 3) == 2 && a == ms[k].slot14 && b == ms[k].slot18 && int32_t(day) == match_day(cal, ms[k].round));
      ++k;
    }
    CHECK(k == 380);
    std::printf("schedule: %zu Premier League matches replayed\n", k);
  }
  {  // Replay of a regular Master League's Premier League (tests/behaviour/competition/regular_2026-11-04.txt): the
     // user's club first, the others in the game's shuffled order. Order, round and kind bits, both slots; every
     // match of a round shares one date.
    std::vector<uint32_t> teams;
    std::ifstream g(std::string(SOURCE_DIR) + "/tests/behaviour/competition/regular_2026-11-04.txt");
    std::vector<std::string> lines;
    for (std::string l; std::getline(g, l);) lines.push_back(l);
    for (const auto& l : lines) {
      unsigned i, h;
      if (std::sscanf(l.c_str(), "RTH %u %x", &i, &h) == 2) { CHECK(i == teams.size()); teams.push_back(h); }
    }
    CHECK(teams.size() == 20 && teams[0] == 0x194000);  // Arsenal (101 << 14) first
    const auto ms = league_matches(league_round_table(20, 2, false), teams);
    std::map<uint32_t, uint32_t> round_date;
    size_t k = 0;
    for (const auto& l : lines) {
      unsigned id, w4, a, b, w8;
      if (std::sscanf(l.c_str(), "MR %u w4=%x a=%x b=%x w8=%x", &id, &w4, &a, &b, &w8) != 5) continue;
      CHECK(k < ms.size() && id == k && (w4 & 0xffff) == 17 && ((w4 >> 16) & 0xfff) == ms[k].round && ((w4 >> 28) & 3) == 2 &&
            a == ms[k].slot14 && b == ms[k].slot18);
      CHECK(round_date.emplace(ms[k].round, w8).first->second == w8);
      ++k;
    }
    CHECK(k == 380 && round_date.size() == 38);
    std::printf("schedule: %zu regular-ML Premier League matches replayed\n", k);
  }
  {  // Replay of the 24-team 2nd Division (regulation 79) of an Original Lineup run
     // (tests/behaviour/competition/champ_2026-11-04.txt). The capture has no team list, so the builder order is
     // solved from the matches: run the builder on team indices, then every match must name one consistent handle
     // per index. Also order, round and kind bits, and one date per round.
    std::ifstream g(std::string(SOURCE_DIR) + "/tests/behaviour/competition/champ_2026-11-04.txt");
    std::vector<uint32_t> idx(24);
    for (uint32_t i = 0; i < 24; ++i) idx[i] = i;
    const auto ms = league_matches(league_round_table(24, 2, false), idx);
    std::vector<uint32_t> team(24, 0);
    std::map<uint32_t, uint32_t> round_date;
    size_t k = 0;
    uint32_t first = ~0u;
    for (std::string l; std::getline(g, l);) {
      unsigned id, w4, a, b, w8;
      if (std::sscanf(l.c_str(), "MR %u w4=%x a=%x b=%x w8=%x", &id, &w4, &a, &b, &w8) != 5 || (w4 & 0xffff) != 79) continue;
      if (first == ~0u) first = id;
      CHECK(k < ms.size() && id == first + k && ((w4 >> 16) & 0xfff) == ms[k].round && ((w4 >> 28) & 3) == 2);
      for (auto [i, h] : {std::pair{ms[k].slot14, a}, std::pair{ms[k].slot18, b}}) {
        if (!team[i]) team[i] = h;
        CHECK(team[i] == h);
      }
      CHECK(round_date.emplace(ms[k].round, w8).first->second == w8);
      ++k;
    }
    CHECK(k == 552 && round_date.size() == 46 && std::set<uint32_t>(team.begin(), team.end()).size() == 24);
    CHECK(team[0] == 0x194000);  // the user's club (Arsenal) first, as in the regular-ML Premier League
    std::printf("schedule: %zu 2nd Division matches replayed (team order solved)\n", k);
  }
  std::printf("calendar: %d big-league date lists replayed\n", lists);
}

// Full replay of the date lookup (all 58 DT lines): the byte table that maps id-1 to a case, and every static
// list the ported cases read, come from the pinned exe (addresses live here only).
struct Src { uint32_t kase; uint64_t va; int n; };
static std::vector<RoundDate> read_rows(const std::string& exe, uint64_t va, int n) {
  const std::string b = pe_read(exe, va, size_t(n) * 12);
  std::vector<RoundDate> v;
  CHECK(b.size() == size_t(n) * 12);
  for (size_t i = 0; i + 12 <= b.size(); i += 12) v.push_back({int32_t(pe_u32(b, i)), int32_t(pe_u32(b, i + 4)), int32_t(pe_u32(b, i + 8))});
  return v;
}
static std::vector<int32_t> read_ints(const std::string& exe, uint64_t va, int n) {
  const std::string b = pe_read(exe, va, size_t(n) * 4);
  std::vector<int32_t> v;
  CHECK(b.size() == size_t(n) * 4);
  for (size_t i = 0; i + 4 <= b.size(); i += 4) v.push_back(int32_t(pe_u32(b, i)));
  return v;
}

// Runtime state of the regulation that is not in the capture and not mapped to the file: record +0x300 >> 29
// per id. Each value reproduces the captured list (checked below; 0 and 1 coincide for lists whose flag pairs sit in rounds 53/54).
static const std::map<unsigned, uint32_t> kMode = {
  {23, 0}, {24, 1}, {25, 1}, {26, 0}, {27, 0}, {28, 0}, {53, 0}, {123, 0}, {125, 1}, {122, 1}, {124, 0},
  {137, 0}, {142, 0}, {86, 0}, {87, 2}, {88, 0}, {89, 0}, {90, 0}, {91, 0}, {95, 0}, {128, 0}, {129, 0},
  {130, 0}, {92, 0}, {59, 1}, {83, 1}, {161, 2}};

static void dates_exe(const char* data, const char* capture) {
  std::map<unsigned, uint32_t> file_mode;  // regulation id -> date_mode, from CompetitionRegulation.bin via the VFS
  {
    pes::vfs::Vfs vfs;
    vfs.mount_game(data);
    const auto b = vfs.read("common/etc/pesdb/CompetitionRegulation.bin");
    for (const auto& g : pes::pesdb::parse_regulations(b.data(), b.size())) file_mode[g.id] = g.date_mode;
  }
  const std::string exe = std::string(data) + "/../PES2021.exe";
  const int f0 = fails;
  const std::string bt = pe_read(exe, 0x1415802e8, 175);
  CHECK(bt.size() == 175);
  if (bt.size() != 175) return;
  struct Spec { uint32_t kase; std::vector<std::pair<uint64_t, int>> rows; std::vector<std::pair<uint64_t, int>> drop; };
  const std::vector<Spec> specs = {
    {1, {{0x14298e018, 2}, {0x14298dfd0, 6}, {0x14298df00, 7}, {0x14298df60, 9}}, {}},
    {2, {{0x14298dee8, 1}}, {}},
    {5, {{0x14298ed80, 38}}, {{0x14298ef78, 12}, {0x14298ef58, 8}, {0x14298ef48, 4}}},
    {6, {{0x14298e950, 14}}, {}},
    {8, {{0x1429900a0, 25}}, {{0x1429901d0, 2}}},
    {22, {{0x1429908c0, 38}}, {{0x142990ab8, 12}, {0x142990a98, 8}, {0x142990a88, 4}}},
    {25, {{0x14298e6b0, 12}}, {}},
    {27, {{0x142990710, 12}}, {}},
    {28, {{0x14298fb50, 46}}, {{0x14298fd88, 8}, {0x14298fd78, 4}}},
    {29, {{0x14298fda8, 4}}, {}},
    {30, {{0x14298fde0, 7}}, {}},
    {31, {{0x14298e7c0, 2}}, {}},
    {32, {{0x14298e7f0, 2}}, {}},
    {34, {{0x14298e760, 3}}, {}},
    {37, {{0x14298f830, 36}}, {}},
    {38, {{0x14298ea00, 10}}, {}},
    {39, {{0x14298ec80, 10}}, {}},
    {42, {{0x14298f660, 33}, {0x14298f7f0, 5}}, {}},
    {43, {{0x14298ec00, 10}}, {}},
    {47, {{0x14298ea80, 10}}, {}},
    {51, {{0x14298f180, 22}, {0x14298f290, 10}}, {}},
    {54, {{0x14298efb0, 30}, {0x14298f120, 6}}, {}},
    {57, {{0x142990be0, 8}}, {}},
  };
  std::map<uint32_t, std::vector<std::vector<RoundDate>>> rows;
  std::map<uint32_t, std::vector<std::vector<int32_t>>> drops;
  for (const Spec& sp : specs) {
    for (auto [va, n] : sp.rows) rows[sp.kase].push_back(read_rows(exe, va, n));
    for (auto [va, n] : sp.drop) drops[sp.kase].push_back(read_ints(exe, va, n));
  }
  if (fails != f0) return;
  auto data_for = [&](uint32_t k) {
    DateCaseData d;
    for (size_t i = 0; i < rows[k].size(); ++i) d.rows[i] = rows[k][i];
    for (size_t i = 0; i < drops[k].size(); ++i) d.drop[i] = drops[k][i];
    return d;
  };
  std::ifstream f(capture);
  int lists = 0;
  std::map<uint32_t, int> per_case;
  for (std::string l; std::getline(f, l);) {
    unsigned id = 0, n = 0;
    if (std::sscanf(l.c_str(), "DT id=%u n=%u:", &id, &n) != 2) continue;
    const uint32_t kase = uint8_t(bt[id - 1]);
    CHECK(rows.count(kase) || kase == 62);
    std::vector<RoundDate> got;
    std::istringstream in(l.substr(l.find(':') + 1));
    for (int d, r, fl; ;) {
      char c1, c2;
      if (!(in >> d >> c1 >> r >> c2 >> fl)) break;
      got.push_back({d, r, fl});
    }
    CHECK(got.size() == n);
    DateRegulation reg;
    reg.teams = shapes.count(id) ? shapes[id].teams : id == 120 ? 16 : 0;  // 120: no RTE line; 15 or 16 give the same list
    reg.period = 12;
    reg.mode = file_mode.count(id) ? file_mode.at(id) : 2;  // from the update file (bits 137-139)
    if (kMode.count(id)) CHECK(file_mode.count(id) && file_mode.at(id) == kMode.at(id));
    const auto want = fixture_dates(kase, id, reg, data_for(kase));
    CHECK(want.has_value());
    if (!want) continue;
    bool same = want->size() == got.size();
    for (size_t k = 0; same && k < got.size(); ++k)
      same = (*want)[k].day == got[k].day && (*want)[k].round == got[k].round && (*want)[k].flags == got[k].flags;
    CHECK(same);
    if (!same) std::printf("  id %u case %u mismatch\n", id, kase);
    // The mode input is not free: where a filter applies, 'no filter' does not reproduce the list (and vice versa); modes 0 and 1 may coincide.
    if (kMode.count(id) && kase != 62)
      for (uint32_t m : {0u, 1u, 2u}) {
        if (m == reg.mode || (m < 2 && reg.mode < 2)) continue;  // modes 0 and 1 can coincide (round-53/54-only lists)
        DateRegulation o = reg; o.mode = m;
        const auto alt = fixture_dates(kase, id, o, data_for(kase));
        CHECK(!(alt && alt->size() == got.size() && std::equal(alt->begin(), alt->end(), want->begin(), [](auto& a, auto& b) { return a.day == b.day && a.round == b.round && a.flags == b.flags; })));
      }
    ++lists; ++per_case[kase];
  }
  CHECK(lists == 58 && per_case.size() == 23);
  std::printf("dates: %d lists in %zu cases replayed\n", lists, per_case.size());
}

// Branches the capture does not reach.
static void dates_unit() {
  const std::vector<RoundDate> a = {{10, 46, 0}, {11, 46, 1}, {12, 53, 0}, {13, 53, 1}, {14, 54, 1}};
  auto m0 = apply_date_mode(a, 0), m1 = apply_date_mode(a, 1);
  CHECK(m0.size() == 3 && m0[0].day == 11 && m0[0].flags == 2 && m0[2].flags == 2);
  CHECK(m1.size() == 4 && m1[0].flags == 0 && m1[1].flags == 1 && m1[2].day == 13 && m1[2].flags == 2);
  CHECK(apply_date_mode(a, 2).size() == 5);
  DateCaseData d; d.rows[0] = a;
  DateRegulation r; r.mode = 0;
  CHECK(fixture_dates(27, 59, r, d)->size() == 3);
  r.found = false;
  CHECK(fixture_dates(27, 59, r, d)->empty() && fixture_dates(57, 161, r, d)->empty());   // find-first cases: nothing
  CHECK(fixture_dates(31, 86, r, d)->size() == 5);                                         // push-first: base unfiltered
  const std::vector<RoundDate> alt = {{1, 0, 2}};
  d.rows[1] = alt;
  r = {}; r.period = 12;
  CHECK(fixture_dates(42, 134, r, d)->size() == 5);
  for (uint32_t p : {13u, 14u, 15u}) { r.period = p; CHECK(fixture_dates(42, 134, r, d)->size() == 1); }
  for (uint32_t p : {0u, 11u, 16u}) { r.period = p; CHECK(fixture_dates(54, 155, r, d)->empty()); }
  // Trim cases: tier selection by team count and the untrimmed base without a regulation record.
  std::vector<RoundDate> base;
  for (int i = 0; i < 6; ++i) base.push_back({100 + i, i, 2});
  const int32_t d0[] = {1}, d1[] = {2, 3};
  DateCaseData t; t.rows[0] = base; t.drop[0] = d0; t.drop[1] = d1;
  DateRegulation g; g.teams = 20;
  CHECK(fixture_dates(28, 79, g, t)->size() == 5);   // < 21: first list
  g.teams = 22; CHECK(fixture_dates(28, 79, g, t)->size() == 4);
  g.teams = 23; CHECK(fixture_dates(28, 79, g, t)->size() == 6);
  g.teams = 24; g.found = false; CHECK(fixture_dates(8, 30, g, t)->size() == 6);
  g.teams = 24; g.found = true; CHECK(fixture_dates(8, 30, g, t)->size() == 5);
  g.teams = 25; CHECK(fixture_dates(8, 30, g, t)->size() == 6);
  // Case 1: id 5 is shifted a day, id 3 is not.
  const std::vector<RoundDate> six = {{50, 0, 2}};
  DateCaseData c1; c1.rows[1] = six;
  CHECK(fixture_dates(1, 3, {}, c1)->at(0).day == 50 && fixture_dates(1, 5, {}, c1)->at(0).day == 51);
  CHECK(!fixture_dates(1, 7, {}, c1).has_value() && !fixture_dates(63, 1, {}, c1).has_value());
  CHECK(fixture_dates(62, 115, {}, c1)->empty());
}

static void matches_unit() {
  // 20-team double round robin: 380 matches, each ordered pair once, rounds 0..37 in order, 10 per round.
  std::vector<uint32_t> teams;
  for (uint32_t k = 0; k < 20; ++k) teams.push_back(100 + k);
  const auto ms = league_matches(league_round_table(20, 2, false), teams);
  CHECK(ms.size() == 380);
  std::set<std::pair<uint32_t, uint32_t>> pairs;
  std::vector<int> per_round(38);
  uint32_t last = 0;
  for (const auto& m : ms) {
    CHECK(m.round >= last && m.round < 38 && m.slot14 != m.slot18);
    last = m.round;
    ++per_round[m.round];
    CHECK(pairs.insert({m.slot14, m.slot18}).second);  // the return leg swaps the slots
  }
  for (int c : per_round) CHECK(c == 10);
  // Odd count: 5 teams, 1 leg -> 10 matches, byes skipped.
  const auto odd = league_matches(league_round_table(5, 1, false), std::vector<uint32_t>{1, 2, 3, 4, 5});
  CHECK(odd.size() == 10);
  // Day lookup: first entry with the round and kind; -1 when absent.
  const RoundDate d[] = {{233, 0, 2}, {240, 1, 2}, {245, 1, 0}, {250, 1, 2}};
  CHECK(match_day(d, 1) == 240 && match_day(d, 1, 0) == 245 && match_day(d, 0) == 233 && match_day(d, 7) == -1);
}

// Knockout builder: round codes and a tiny hand-computed bracket (no exe needed).
static void knockout_unit() {
  const uint32_t codes[] = {0x2e, 0x2f, 0x30, 0x33, 0x34, 0x35};
  for (uint32_t i = 0, s = 64; i < 6; ++i, s /= 2) CHECK(knockout_round_code(64, s) == codes[i]);
  CHECK(knockout_round_code(8, 8) == 0x2e && knockout_round_code(8, 4) == 0x34 && knockout_round_code(4, 4) == 0x2e);
  CHECK(knockout_round_code(512, 2) == 0x35 && knockout_round_code(512, 16) == 0x37);
  const uint32_t t[] = {10, 11, 12, 13, 14, 15};
  const int32_t b[] = {1, 0, 0, 1, 0, 0};  // bracket 10 B 11 12 13 B 14 15
  const auto m = knockout_matches(t, b, [](uint32_t) { return true; });
  const KnockoutMatch want[] = {{0x2e, 2, 11, 12}, {0x2e, 2, 14, 15}, {0x34, 2, 10, kBye}, {0x34, 2, 13, kBye}, {0x35, 2, kBye, kBye}};
  CHECK(m.size() == 5);
  for (size_t i = 0; i < m.size() && i < 5; ++i)
    CHECK(m[i].round == want[i].round && m[i].kind == want[i].kind && m[i].slot14 == want[i].slot14 && m[i].slot18 == want[i].slot18);
  const auto two = knockout_matches(t, b, [](uint32_t) { return false; });  // two legs: kind 0 then 1, sides swapped
  CHECK(two.size() == 10 && two[0].kind == 0 && two[1].kind == 1 && two[1].slot14 == 12 && two[1].slot18 == 11);
}

// Replay of the 44-team England Cup (regulation 23) of the 2026-11-04 capture; the bye table is the game's.
static void knockout_exe(const char* data) {
  const std::string bt = pe_read(std::string(data) + "/../PES2021.exe", 0x1429895b0, 44 * 4);
  if (bt.empty()) { std::printf("knockout: exe table unreadable, skipped\n"); return; }
  std::vector<int32_t> bye(44);
  for (size_t i = 0; i < 44; ++i) bye[i] = int32_t(pe_u32(bt, i * 4));
  CHECK(std::count_if(bye.begin(), bye.end(), [](int32_t v) { return v != 0; }) == 20);
  std::vector<uint32_t> idx(44);
  for (uint32_t i = 0; i < 44; ++i) idx[i] = i;
  const auto ms = knockout_matches(idx, bye, [](uint32_t) { return true; });
  std::ifstream g(std::string(SOURCE_DIR) + "/tests/behaviour/competition/champ_2026-11-04.txt");
  std::map<uint32_t, uint32_t> handle, round_date;  // index -> handle
  std::set<uint32_t> distinct;
  size_t k = 0;
  uint32_t first = ~0u;
  for (std::string l; std::getline(g, l);) {
    unsigned id, w4, a, b, w8;
    if (std::sscanf(l.c_str(), "MR %u w4=%x a=%x b=%x w8=%x", &id, &w4, &a, &b, &w8) != 5 || (w4 & 0xffff) != 23) continue;
    if (first == ~0u) first = id;
    CHECK(k < ms.size() && id == first + k);
    if (k >= ms.size()) break;
    CHECK(((w4 >> 16) & 0xfff) == ms[k].round && ((w4 >> 28) & 3) == ms[k].kind);
    for (auto [i, h] : {std::pair{ms[k].slot14, a}, std::pair{ms[k].slot18, b}}) {
      CHECK((i == kBye) == (h == kBye));
      if (i == kBye) continue;
      CHECK(handle.emplace(i, h).first->second == h);
      distinct.insert(h);
    }
    CHECK(round_date.emplace(ms[k].round, w8).first->second == w8);
    ++k;
  }
  CHECK(k == 43 && ms.size() == 43 && distinct.size() == 44 && round_date.size() == 6);
  std::printf("knockout: %zu England Cup matches replayed (%zu teams, %zu rounds)\n", k, distinct.size(), round_date.size());
}

// Branches of the per-round leg rule.
static void single_leg_unit() {
  CHECK(knockout_single_leg(1, 7, 0, 0x30) && knockout_single_leg(4, 7, 0, 0x30));
  CHECK(knockout_single_leg(3, 0, 2, 0x2e));
  CHECK(knockout_single_leg(3, 1, 2, 0x35) && knockout_single_leg(3, 1, 2, 0x36) && !knockout_single_leg(3, 1, 2, 0x34));
  CHECK(!knockout_single_leg(3, 2, 2, 0x35));
  CHECK(knockout_single_leg(3, 3, 8, 0x2e) && !knockout_single_leg(3, 3, 4, 0x2e) && !knockout_single_leg(3, 3, 8, 0x2f));
  CHECK(!knockout_single_leg(3, 4, 8, 0x2e) && !knockout_single_leg(3, 7, 8, 0x35));
  CHECK(!knockout_single_leg(2, 0, 8, 0x2e) && !knockout_single_leg(5, 0, 8, 0x2e) && !knockout_single_leg(0, 0, 8, 0x2e) && !knockout_single_leg(6, 0, 8, 0x2e));
}

// Replay of every knockout regulation (round code >= 0x2e) of tests/behaviour/competition/alldump_2026-11-04.txt.
// The team list is the capture's, the bye table the game's (pinned exe, per team count).
// Every league-style regulation in a regular Master League's setup (tests/behaviour/competition/alldump_2026-11-04.txt):
// its live team list (RTH) through league_round_table(n, legs = +0x308 >> 29, false) and league_matches must give its
// match records exactly (consecutive indices, round, kind 2, both slots), with one date per round.
static void leagues_all() {
  std::ifstream g(std::string(SOURCE_DIR) + "/tests/behaviour/competition/alldump_2026-11-04.txt");
  std::map<uint32_t, uint32_t> w308;
  std::map<uint32_t, std::vector<uint32_t>> teams;
  struct Rec { uint32_t id, w4, a, b, w8; };
  std::map<uint32_t, std::vector<Rec>> recs;
  for (std::string l; std::getline(g, l);) {
    unsigned id, n, i, h, w4, a, b, w8;
    unsigned t84, w300, w304, x308, below, parent;
    if (std::sscanf(l.c_str(), "REG id=%u t84=%x w300=%x w304=%x w308=%x below=%x parent=%x n=%u", &id, &t84, &w300, &w304,
                    &x308, &below, &parent, &n) == 8) w308[id] = x308;
    else if (std::sscanf(l.c_str(), "RTH %u %u %x", &id, &i, &h) == 3) { CHECK(i == teams[id].size()); teams[id].push_back(h); }
    else if (std::sscanf(l.c_str(), "MR %u w4=%x a=%x b=%x w8=%x", &id, &w4, &a, &b, &w8) == 5) recs[w4 & 0xffff].push_back({id, w4, a, b, w8});
  }
  int regs = 0;
  size_t total = 0;
  for (const auto& [reg, rs] : recs) {
    if (std::any_of(rs.begin(), rs.end(), [](const Rec& r) { return ((r.w4 >> 16) & 0xfff) >= 0x2e; })) continue;  // knockout
    const auto& t = teams[reg];
    const auto ms = league_matches(league_round_table(uint32_t(t.size()), w308[reg] >> 29, false), t);
    CHECK(ms.size() == rs.size());
    std::map<uint32_t, uint32_t> round_date;
    for (size_t k = 0; k < rs.size() && k < ms.size(); ++k) {
      CHECK(rs[k].id == rs[0].id + k && ((rs[k].w4 >> 16) & 0xfff) == ms[k].round && ((rs[k].w4 >> 28) & 3) == 2 &&
            rs[k].a == ms[k].slot14 && rs[k].b == ms[k].slot18);
      CHECK(round_date.emplace(ms[k].round, rs[k].w8).first->second == rs[k].w8);
    }
    ++regs;
    total += rs.size();
  }
  CHECK(regs == 20 && total == 6345 - 475);  // 18 leagues plus the two opening friendly cups (105, 107)
  std::printf("leagues all: %d regulations, %zu records replayed\n", regs, total);
}

static void knockout_all_exe(const char* data) {
  static const std::map<uint32_t, uint64_t> tab = {
    {1, 0x142988da8}, {2, 0x142988db0}, {3, 0x142988db8}, {4, 0x142988dc8}, {5, 0x142988dd8}, {6, 0x142988df0},
    {7, 0x142988e08}, {8, 0x142988e28}, {9, 0x142988e48}, {10, 0x142988e70}, {11, 0x142988e98}, {12, 0x142988ec8},
    {13, 0x142988ef8}, {14, 0x142988f30}, {15, 0x142988f68}, {16, 0x142988fb0}, {18, 0x142988ff0}, {20, 0x142989040},
    {24, 0x142989090}, {28, 0x1429890f0}, {30, 0x142989160}, {32, 0x1429891e0}, {39, 0x142989260}, {40, 0x142989300},
    {41, 0x1429893a0}, {42, 0x142989450}, {43, 0x142989500}, {44, 0x1429895b0}, {45, 0x142989660}, {46, 0x142989720},
    {47, 0x1429897e0}, {48, 0x1429898a0}};
  const std::string exe = std::string(data) + "/../PES2021.exe";
  struct Reg { uint32_t type = 0, mode = 0, entrants = 0, n = 0; std::vector<uint32_t> teams; std::vector<std::array<uint32_t, 5>> mr; };
  std::map<unsigned, Reg> regs;
  std::ifstream g(std::string(SOURCE_DIR) + "/tests/behaviour/competition/alldump_2026-11-04.txt");
  for (std::string l; std::getline(g, l);) {
    unsigned id, t, w300, w304, w308, below, parent, n, i, h, idx, w4, a, b, w8;
    if (std::sscanf(l.c_str(), "REG id=%u t84=%x w300=%x w304=%x w308=%x below=%x parent=%x n=%u", &id, &t, &w300, &w304, &w308, &below, &parent, &n) == 8) {
      regs[id] = {t, w300 >> 29, (w308 >> 16) & 0x7f, n, {}, {}};
    } else if (std::sscanf(l.c_str(), "RTH %u %u %x", &id, &i, &h) == 3) {
      CHECK(regs.count(id) && regs[id].teams.size() == i);
      regs[id].teams.push_back(h);
    } else if (std::sscanf(l.c_str(), "MR %u w4=%x a=%x b=%x w8=%x", &idx, &w4, &a, &b, &w8) == 5) {
      if (((w4 >> 16) & 0xfff) >= 0x2e) regs[w4 & 0xffff].mr.push_back({idx, w4, a, b, w8});
    }
  }
  std::map<uint32_t, std::vector<int32_t>> bye;
  for (auto& [id, r] : regs) {
    if (r.mr.empty() || bye.count(r.n) || !tab.count(r.n)) continue;
    const std::string bt = pe_read(exe, tab.at(r.n), r.n * 4);
    CHECK(bt.size() == r.n * 4);
    for (size_t i = 0; i + 4 <= bt.size(); i += 4) bye[r.n].push_back(int32_t(pe_u32(bt, i)));
  }
  int nreg = 0, nrec = 0;
  std::map<uint32_t, std::pair<int, int>> per_n;  // team count -> pass, fail
  for (auto& [id, r] : regs) {
    if (r.mr.empty()) continue;
    const int f0 = fails;
    CHECK(r.teams.size() == r.n);
    const std::vector<int32_t> none;
    const auto& by = bye.count(r.n) ? bye[r.n] : none;
    const auto ms = knockout_matches(r.teams, by, [&](uint32_t rc) { return knockout_single_leg(r.type, r.mode, r.entrants, rc); });
    bool ok = ms.size() == r.mr.size();
    std::map<std::pair<uint32_t, uint32_t>, uint32_t> date;
    for (size_t k = 0; ok && k < ms.size(); ++k) {
      const auto& m = r.mr[k];
      if (k) ok = m[0] == r.mr[k - 1][0] + 1;
      ok = ok && ((m[1] >> 16) & 0xfff) == ms[k].round && ((m[1] >> 28) & 3) == ms[k].kind && m[2] == ms[k].slot14 && m[3] == ms[k].slot18;
      ok = ok && date.emplace(std::pair{ms[k].round, ms[k].kind}, m[4]).first->second == m[4];
    }
    if (!ok) std::printf("  knockout reg %u (n=%u type=%u mode=%u): MISMATCH ours %zu records, game %zu\n", id, r.n, r.type, r.mode, ms.size(), r.mr.size());
    CHECK(ok);
    (fails == f0 ? per_n[r.n].first : per_n[r.n].second)++;
    ++nreg; nrec += int(r.mr.size());
  }
  std::printf("knockout all: %d regulations, %d records replayed\n", nreg, nrec);
  for (auto [n, pf] : per_n) std::printf("  n=%u pass=%d fail=%d\n", n, pf.first, pf.second);
}

static void regulation_unit() {
  using R = RegulationLegInfo;
  const std::vector<R> a = {{1, 0xFFFF, 2}, {2, 1, 1}, {3, 1, 1}};
  CHECK(regulation_single_leg(a, 1, 0x2e));
  const std::vector<R> mixed = {{1, 0xFFFF, 2}, {2, 1, 1}, {3, 1, 4}};
  CHECK(!regulation_single_leg(mixed, 1, 0x2e));
  const std::vector<R> none = {{1, 0xFFFF, 2}};
  CHECK(!regulation_single_leg(none, 1, 0x2e) && !regulation_single_leg(none, 9, 0x2e));
  const std::vector<R> t5 = {{1, 0xFFFF, 5}, {2, 1, 3, 2}};
  CHECK(!regulation_single_leg(t5, 1, 0x2e));
  const std::vector<R> zero = {{1, 0xFFFF, 2}, {2, 1, 0}, {3, 1, 3, 0}};
  CHECK(regulation_single_leg(zero, 1, 0x2e));
}

// BuildLeague's fixed group tables against the record orders measured before they were read (probe 43 dump 26 CL / EL,
// probe 38 dump 1 Libertadores and AFC, probe 43 dump 4 World Cup): {round, home, away} by index in the group.
static void group_builder_unit() {
  const std::vector<uint32_t> t{10, 11, 12, 13};
  auto run = [&](uint32_t reg, uint32_t legs, std::vector<std::array<uint32_t, 3>> want) {
    const auto got = group_builder_matches(reg, legs, t);
    CHECK(got && got->size() == want.size());
    if (!got) return;
    for (size_t i = 0; i < want.size() && i < got->size(); ++i)
      CHECK((*got)[i].round == want[i][0] && (*got)[i].slot14 == t[want[i][1]] && (*got)[i].slot18 == t[want[i][2]]);
  };
  const std::vector<std::array<uint32_t, 3>> cl{{0, 3, 0}, {0, 1, 2}, {1, 0, 1}, {1, 2, 3}, {2, 2, 0}, {2, 1, 3},
                                               {3, 0, 2}, {3, 3, 1}, {4, 0, 3}, {4, 2, 1}, {5, 1, 0}, {5, 3, 2}};
  std::vector<std::array<uint32_t, 3>> afc;
  for (const auto& m : cl) afc.push_back({m[0], m[2], m[1]});
  run(0x403, 2, cl);
  run(0x3005, 2, cl);
  run(0x2009, 2, {{0, 0, 1}, {0, 3, 2}, {1, 2, 0}, {1, 1, 3}, {2, 0, 3}, {2, 2, 1}, {3, 3, 0}, {3, 1, 2}, {4, 0, 2}, {4, 3, 1}, {5, 1, 0}, {5, 2, 3}});
  run(0x80F, 2, afc);
  run(0x822, 1, {{0, 0, 1}, {0, 2, 3}, {1, 0, 2}, {1, 3, 1}, {2, 3, 0}, {2, 1, 2}});
  CHECK(!group_builder_matches(0x2403, 2, t) && !group_builder_matches(17, 2, t) && !group_builder_matches(0x403, 2, std::vector<uint32_t>{1, 2, 3}));
  CHECK(!group_builder_matches(0x822, 3, t));
}

// Every REG line of alldump_2026-11-04.txt through regulation_single_leg.
static void regulation_all() {
  std::ifstream g(std::string(SOURCE_DIR) + "/tests/behaviour/competition/alldump_2026-11-04.txt");
  std::vector<RegulationLegInfo> regs;
  for (std::string l; std::getline(g, l);) {
    unsigned id, t, w300, w304, w308, below, parent, n;
    if (std::sscanf(l.c_str(), "REG id=%u t84=%x w300=%x w304=%x w308=%x below=%x parent=%x n=%u", &id, &t, &w300, &w304, &w308, &below, &parent, &n) == 8)
      regs.push_back({uint16_t(id), uint16_t(parent), t, w300 >> 29, (w308 >> 16) & 0x7f});
  }
  CHECK(!regs.empty());
  for (uint32_t round : {0x2eu, 0x35u, 0x37u}) {
    CHECK(!regulation_single_leg(regs, 2, round) && !regulation_single_leg(regs, 8, round));
    for (uint16_t id : {3, 5, 9, 15, 34, 36, 37, 38, 39, 40, 41, 44, 104, 51, 119}) CHECK(regulation_single_leg(regs, id, round));
    for (const auto& r : regs)
      if (r.type != 2 && r.type != 5)
        CHECK(regulation_single_leg(regs, r.id, round) == knockout_single_leg(r.type, r.date_mode, r.entrants, round));
  }
  std::printf("regulation all: %zu regulations\n", regs.size());
}

int main(int argc, char** argv) {
  matches_unit();
  calendar_unit();
  dates_unit();
  knockout_unit();
  single_leg_unit();
  regulation_unit();
  regulation_all();
  group_builder_unit();
  if (argc > 1) replay(argv[1]);
  leagues_all();
  const char* d = std::getenv("PES_DATA");
  const bool data = d && *d && argc > 1;
  if (data) { calendar_exe(d, argv[1]); dates_exe(d, argv[1]); knockout_exe(d); knockout_all_exe(d); }
  for (uint32_t n : {2u, 4u, 6u, 18u, 20u, 3u, 5u, 9u})
    for (uint32_t legs : {1u, 2u, 3u}) { check(n, legs, false); check(n, legs, true); }
  // Home balance for an even league: over two legs every team has n-1 home matches.
  const auto t = league_round_table(20, 2, false);
  for (uint32_t i = 0; i < 20; ++i) {
    int home = 0;
    for (const auto& m : t) for (uint32_t j = 0; j < 20; ++j) if (j != i) home += m[i][j].home == 1;
    CHECK(home == 19);
  }
  CHECK(league_round_table(1, 2, false).empty() && league_round_count(1, 2) == 0);
  std::printf(fails ? "%d failure(s)\n" : data ? "all passed\n" : "passed; skipped: the tables of the executable (PES_DATA unset)\n", fails);
  return fails ? 1 : data ? 0 : 77;
}
