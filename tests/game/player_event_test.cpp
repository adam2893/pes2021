// Daily player-event roll (src/game/ml/player_event.h). Part 1: synthetic cases (window, age curve, draw order and
// bounds). Part 2 (needs PES_DATA and PES_PRIVATE, skips the part otherwise): probe 45, 68 logged days, 1303 draws
// (PE lines: player record index, type, Below(10000) result). Each day's world is the dump taken at its start (days
// 324..364 have dumps 1..20; the January and February days reuse dump 20 with +0x13C bits 4 and 5 cleared, see below).
// The model is driven with the logged results as the generator; pending events and the manager-list types come from
// the log (shortcut documented in player_event.h), so what is checked is: gates, record order, type order, hit stop,
// the age-curve condition (18), the date windows (8, 9, 10, 13, 16, 19) and the draw counts.
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <map>
#include <regex>
#include <set>
#include <string>
#include <vector>

#include "pc/editdata.h"
#include "pc/exe_tables.h"

using namespace pes::ml;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++fails; } } while (0)

static void synthetic() {
  // wrap window Jul 1 .. Jan 31, plain window Jan 1 .. Jun 30
  CHECK(in_window(make_date(2021, 7, 1), make_date(2021, 1, 31), make_date(2021, 12, 31)));
  CHECK(in_window(make_date(2021, 7, 1), make_date(2021, 1, 31), make_date(2022, 1, 31)));
  CHECK(!in_window(make_date(2021, 7, 1), make_date(2021, 1, 31), make_date(2022, 2, 1)));
  CHECK(!in_window(make_date(2021, 7, 1), make_date(2021, 1, 31), make_date(2022, 6, 30)));
  CHECK(in_window(make_date(2021, 1, 1), make_date(2021, 6, 30), make_date(2022, 1, 1)));
  CHECK(in_window(make_date(2021, 1, 1), make_date(2021, 6, 30), make_date(2022, 6, 30)));
  CHECK(!in_window(make_date(2021, 1, 1), make_date(2021, 6, 30), make_date(2021, 12, 31)));
  // age curve: position 0 row, first zero at index 13; ages 15.. map to idx = age - 15
  PlayerEventTables t;
  t.curve_pos = {0};
  t.curves = {{16, 14, 13, 11, 10, 8, 7, 5, 4, 3, 2, 1, 1, 0, 0, 1, 1, 1, 1, 2, 3, 3, 4, 5, 5, 6}};
  CHECK(age_curve_class(t, 0, 20, 0) == 0);   // idx 5, before the first zero
  CHECK(age_curve_class(t, 0, 28, 0) == 1);   // idx 13, on a zero
  CHECK(age_curve_class(t, 0, 32, 0) == 2);   // idx 17, past it
  CHECK(age_curve_class(t, 0, 31, -1) == 2);  // adjustment of -1 makes him a year older: idx 17
  CHECK(age_curve_class(t, 5, 40, 0) == 0);   // no row for the position
  // order, stop at the first hit, Below(hi - lo) only after a hit: players 1 (window open, hits type 19), 2 (misses)
  t.rows[19] = {0.007f, 5, 15, false};
  t.rows[18] = {0.06f, 5, 15, false};
  PlayerEventDay day;
  day.today = make_date(2022, 1, 5);
  day.event_date = {{6, make_date(2021, 1, 1)}, {25, make_date(2021, 6, 30)}};
  const std::vector<PlayerEventCandidate> c = {{1, 0, 32, 0, 0}, {2, 0, 20, 0, 0}, {3, 3, 32, 0, 0}};
  std::vector<uint32_t> bounds, vals = {599, 69, 5000, 7};  // player 1: type 18 hits (599 < 600); player 2: 19 misses
  std::vector<std::pair<uint32_t, int>> drawn;
  PlayerEventHooks hk;
  hk.on_draw = [&](uint32_t p, int ty) { drawn.push_back({p, ty}); };
  size_t k = 0;
  const auto posts = roll_player_events(c, t, day, hk, [&](uint32_t n) { bounds.push_back(n); return vals[k++ % vals.size()]; });
  // player 1: age-curve type 18 hits at 599 (< 600) -> Below(10) -> value 69 -> param 5 + 69 (bound 10 is not applied by the stub)
  CHECK(posts.size() == 1 && posts[0].player == 1 && posts[0].type == 18 && posts[0].param == 5 + 69);
  // player 2 (class 0): only type 19 (5000 miss); player 3 (state 3): no allowed type -> no draw
  CHECK((drawn == std::vector<std::pair<uint32_t, int>>{{1, 18}, {2, 19}}));
  CHECK((bounds == std::vector<uint32_t>{10000, 10, 10000}));
}

struct Day { int day = 0; uint32_t date = 0; int dump = 0; std::vector<std::array<int, 3>> pe; };  // pe: {index, type, r}

static std::vector<Day> read_log(const std::string& path) {
  std::ifstream f(path);
  std::vector<Day> out;
  int dump = 0;
  const std::regex re_pe(R"(^PE p ([0-9a-f]+) t (\d+) r (\d+) m)"), re_day(R"(^DAY day=(\d+) date=([0-9a-f]+) edit=\w+ n=(\d+))");
  for (std::string l; std::getline(f, l);) {
    std::smatch m;
    if (l.rfind("DUMP ", 0) == 0) { dump = std::stoi(l.substr(5)); continue; }
    if (std::regex_search(l, m, re_day)) {
      Day d;
      d.day = std::stoi(m[1]);
      d.date = uint32_t(std::stoul(m[2], nullptr, 16));
      d.dump = dump > 0 && dump == std::stoi(m[3]) ? dump : 0;
      out.push_back(d);
    } else if (!out.empty() && std::regex_search(l, m, re_pe)) {
      out.back().pe.push_back({int(std::stoull(m[1], nullptr, 16) & 0xFFFF), std::stoi(m[2]), std::stoi(m[3])});
    }
  }
  return out;
}

static std::vector<uint8_t> slurp(const std::string& p) {
  std::ifstream f(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), {}};
}

int main() {
  synthetic();
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !*data || !priv || !*priv) {
    std::printf("PES_DATA or PES_PRIVATE unset: probe 45 part skipped\n");
    return fails ? 1 : 0;
  }
  const auto pe = pes::platform::read_player_event_tables(std::string(data) + "/../PES2021.exe");
  CHECK(pe.complete());
  CHECK(pe.rows[19].lo == 5 && pe.rows[19].hi == 15 && pe.rows[21].p == 1.0f);
  const std::string dir = std::string(priv) + "/probe45/";
  const auto days = read_log(dir + "run45.log");
  CHECK(days.size() == 68);
  std::map<int, pes::ml::World> worlds;
  bool started = false;
  std::map<int, int> type_draws, type_ok;
  int n_days = 0, seq_ok_days = 0, draws_all = 0, draws_ok = 0, pending_cands = 0;
  PlayerEventHooks hk;
  for (size_t i = 0; i + 1 < days.size(); ++i) {
    const Day& d = days[i];
    if (d.pe.empty()) continue;
    // Days 324..363 use the dump taken at their start. The step of day 364 ends on 1 January: the game then bumps
    // every age by one and clears +0x13C bits 4 and 5 before the roll (dump 20 against edit45_se8, taken on 1 January:
    // 35 of 35 user players' ages +1, flags cleared), so that day and the later ones use edit45_se8.
    if (d.dump) started = true;
    if (!started) continue;  // days before the first dump (24 Oct to 14 Nov)
    const int key = d.dump && (d.date & 0xFFFF) == 2021 && d.day != 364 ? d.dump : 21;
    if (!worlds.count(key))
      worlds[key] = pes::platform::load_ml_world(slurp(dir + (key == 21 ? std::string("edit45_se8") : "edit45_" + std::to_string(key)) + ".bin"));
    const auto& w = worlds[key];
    const auto cands = player_event_candidates(w);
    std::set<uint32_t> logged;
    std::set<std::pair<uint32_t, int>> logged_pairs;
    for (const auto& r : d.pe) { logged.insert(uint32_t(r[0])); logged_pairs.insert({uint32_t(r[0]), r[1]}); }
    PlayerEventDay day;
    day.today = days[i + 1].date;  // the roll sees the step's end date
    day.event_date = w.event_first;
    if (const int dd = day_of_year(day.today); dd >= 0 && dd < int(w.events.size()))
      for (uint16_t ty : w.events[size_t(dd)]) day.today_has_event_5_or_8 = day.today_has_event_5_or_8 || ty == 5 || ty == 8;
    hk.pending = [&](uint32_t p) { return !logged.count(p); };
    hk.manager = [&](int ty, uint32_t p) { return logged_pairs.count({p, ty}) > 0; };
    std::vector<std::pair<uint32_t, int>> model;
    hk.on_draw = [&](uint32_t p, int ty) { model.push_back({p, ty}); };
    size_t k = 0;
    roll_player_events(cands, pe, day, hk, [&](uint32_t n) { return n == 10000 && k < d.pe.size() ? uint32_t(d.pe[k++][2]) : 0u; });
    std::vector<std::pair<uint32_t, int>> want;
    for (const auto& r : d.pe) want.push_back({uint32_t(r[0]), r[1]});
    ++n_days;
    draws_all += int(want.size());
    // draws equal in player, type and order, and the model consumed every logged result
    const bool same = model == want;
    seq_ok_days += same;
    if (!same) {
      std::printf("day %d (dump %d, roll date %08x): model %zu draws, log %zu\n", d.day, d.dump, day.today, model.size(), want.size());
      for (size_t j = 0; j < std::max(model.size(), want.size()) && j < 400; ++j)
        if (j >= model.size() || j >= want.size() || model[j] != want[j]) {
          std::printf("  first difference at %zu: model %s, log %u:%d\n", j, j < model.size() ? (std::to_string(model[j].first) + ":" + std::to_string(model[j].second)).c_str() : "-", j < want.size() ? want[j].first : 0, j < want.size() ? want[j].second : 0);
          break;
        }
    } else draws_ok += int(want.size());
    for (size_t j = 0; j < want.size() && j < model.size(); ++j) { ++type_draws[want[j].second]; type_ok[want[j].second] += model[j] == want[j]; }
    // candidates the model would roll without the pending hook: the unexplained absentees are the pending events
    {
      PlayerEventHooks h2 = hk;
      h2.pending = nullptr;
      std::set<uint32_t> would;
      h2.on_draw = [&](uint32_t p, int) { would.insert(p); };
      roll_player_events(cands, pe, day, h2, [](uint32_t) { return 9999u; });
      for (uint32_t p : would) pending_cands += !logged.count(p);
    }
  }
  std::printf("probe 45: %d days, %d of %d days equal in player, type and order (%d of %d draws), absent-but-eligible player-days (pending events): %d\n",
              n_days, seq_ok_days, n_days, draws_ok, draws_all, pending_cands);
  for (const auto& [ty, n] : type_draws) std::printf("  type %2d: %d draws, %d equal\n", ty, n, type_ok[ty]);
  CHECK(n_days > 40);
  return fails ? 1 : 0;
}
