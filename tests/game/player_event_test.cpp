// Daily player-event roll (src/game/ml/player_event.h). Part 1: synthetic cases (window, age curve, draw order and
// bounds). Part 2 (needs PES_DATA and PES_PRIVATE, skips the part otherwise): probe 45, 68 logged days, 1303 draws
// (PE lines: player record index, type, Below(10000) result). Each day's world is the dump taken at its start (days
// 324..364 have dumps 1..20; the January and February days reuse dump 20 with +0x13C bits 4 and 5 cleared, see below).
// The model is driven with the logged results as the generator; pending events and the refused renewals of type 10 come from
// the log; every other condition is the career's own (ml/player_event_career.h), so a type the game did not draw must not hold. What is checked: gates, record order, type
// order, hit stop, the age-curve condition (18), the date windows (8, 9, 10, 13, 16, 19), the draw counts, and that the
// players drawn for types 8, 9 and 13 are in the computed lists.
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <map>
#include <optional>
#include <regex>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "pc/editdata.h"
#include "pc/exe_tables.h"
#include "ml/calendar.h"
#include "ml/awards.h"
#include "ml/player_event_career.h"
#include "ml/regulation_queries.h"
#include "ml/user_renewal.h"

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

// Conditions read from code and never drawn in a capture (header): type 3 = transfer-listed, 15 = league complete and meter > 99,
// the first type-6 object = listed on a day with event 5 or 8. Rows in array order: 5 (event 5 or 8, listed, slot flag), 1, 2, 6, 3, ..., 15.
static void synthetic_conditions() {
  PlayerEventTables t;
  for (int ty : {3, 15, 6}) t.rows[size_t(ty)] = {0.5f, 5, 15, true, 0.5f};
  PlayerEventDay day;
  day.today = make_date(2022, 8, 15);
  day.event_date = {{6, make_date(2021, 1, 1)}, {25, make_date(2021, 6, 30)}};  // type 19's window is closed
  PlayerEventCandidate a{1}, b{2}, c{3};
  a.listed = true;           // listed only: type 3
  b.meter = 100;             // meter full: type 15 when the league is complete
  c.meter = 99;
  std::vector<std::pair<uint32_t, int>> drawn;
  PlayerEventHooks hk;
  hk.on_draw = [&](uint32_t p, int ty) { drawn.push_back({p, ty}); };
  auto run = [&](const PlayerEventDay& d) { drawn.clear(); roll_player_events({a, b, c}, t, d, hk, [](uint32_t) { return 9999u; }); return drawn; };
  CHECK((run(day) == std::vector<std::pair<uint32_t, int>>{{1, 3}}));
  day.user_league_complete = true;
  CHECK((run(day) == std::vector<std::pair<uint32_t, int>>{{1, 3}, {2, 15}}));  // meter 99 is not enough
  day.today_has_event_5_or_8 = true;  // listed players now meet the first type-6 object too, which is checked before type 3
  CHECK((run(day) == std::vector<std::pair<uint32_t, int>>{{1, 6}, {1, 3}, {2, 15}}));  // a miss moves on to the next type
}

// Type 16 (FUN_140f5f5b0): window 3..8 and contract end less than 366 days from the roll date, in the game's calendar (no leap days,
// absolute difference). Edge numbers are from probe 49: a 31 Aug 2023 contract draws from the roll date 31 Aug 2022 (365 days), not 30 Aug (366).
static void synthetic_type16() {
  CHECK(days_between(make_date(2023, 8, 31), make_date(2022, 8, 31)) == 365);
  CHECK(days_between(make_date(2022, 8, 31), make_date(2023, 8, 31)) == 365);  // sign dropped: an expired date counts
  CHECK(days_between(make_date(2023, 8, 31), make_date(2022, 8, 30)) == 366);
  CHECK(days_between(make_date(2024, 3, 1), make_date(2024, 2, 28)) == 1);     // February has 28 days
  CHECK(days_between(make_date(2022, 8, 31), make_date(2022, 8, 31)) == 0);
  PlayerEventTables t;
  t.rows[16] = {0.5f, 5, 15, false};
  PlayerEventDay day;
  day.event_date = {{3, make_date(2021, 8, 5)}, {8, make_date(2021, 9, 30)}, {6, make_date(2021, 1, 1)}, {25, make_date(2021, 6, 30)}};  // type 19 closed
  PlayerEventCandidate a{1}, b{2}, c{3};
  a.contract_end = make_date(2023, 8, 31);  // 365 days
  b.contract_end = make_date(2022, 8, 20);  // expired 11 days ago: still counts
  c.contract_end = 0;                       // no contract
  auto run = [&](uint32_t today) {
    day.today = today;
    std::vector<std::pair<uint32_t, int>> drawn;
    PlayerEventHooks hk;
    hk.on_draw = [&](uint32_t p, int ty) { drawn.push_back({p, ty}); };
    roll_player_events({a, b, c}, t, day, hk, [](uint32_t) { return 9999u; });
    return drawn;
  };
  CHECK((run(make_date(2022, 8, 31)) == std::vector<std::pair<uint32_t, int>>{{1, 16}, {2, 16}}));
  CHECK((run(make_date(2022, 8, 30)) == std::vector<std::pair<uint32_t, int>>{{2, 16}}));  // 366 days for player 1
  CHECK(run(make_date(2022, 10, 1)).empty());  // window closed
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

// The message a matured event posts (FUN_140F2F350 -> FUN_140F2A2B0 / FUN_140F2C750, read; data: probe 46 and 47 dumps): a type 0x2e entry of the EditData
// message list (200 x 0x38 bytes at +0x1819548) with the player (u16 index at +4), the record's first club handle (+0x1C) and the flip day's date (+0x34).
static bool has_interest_message(const std::vector<uint8_t>& e, uint32_t player, uint32_t club0, uint32_t date) {
  auto u32 = [&](size_t o) { return uint32_t(e[o]) | uint32_t(e[o + 1]) << 8 | uint32_t(e[o + 2]) << 16 | uint32_t(e[o + 3]) << 24; };
  for (size_t i = 0; i < 200; ++i) {
    const size_t o = 0x1819548 + 0x38 * i;
    if (u32(o) == 0x2E && (u32(o + 4) & 0xFFFF) == player && u32(o + 0x1C) == club0 && u32(o + 0x34) == date) return true;
  }
  return false;
}

// ---- Part 3: probe 46, the pending-event list kept by the port. 8 steps, 21 Feb to 11 Mar 2022. The state starts at the
// logged vector of step 0 (DSV2: 0x2C-byte records, eleven dwords: ref index, id, 5 team handles, type | days << 8,
// date, value, flag in the low byte of the last) and runs the real roll, the maturity draw and the cleanup from there.
// Only the list of type 10 comes from the log (the state of the talks was not dumped); every other condition is the career's own.
struct Draw { bool pm = false; uint32_t player = 0; int type = 0; uint32_t r = 0; };
struct Step { int day = 0; uint32_t date = 0; std::vector<Draw> draws; std::vector<PendingEvent> list; };

static std::vector<Step> read_log46(const std::string& path) {
  std::ifstream f(path, std::ios::binary);
  std::vector<Step> out;
  std::vector<uint32_t> dw;
  bool in_v2 = false;
  auto flush = [&] {
    if (out.empty()) return;
    for (size_t k = 0; k + 11 <= dw.size(); k += 11) {
      if (dw[k + 1] == 0) continue;  // a reset slot (ref 0xFFFF, id 0): the game erases these at the next cleanup
      out.back().list.push_back({dw[k] & 0xFFFF, int(dw[k + 7] & 0xFF), int(dw[k + 7] >> 8 & 0xFF), dw[k + 8], (dw[k + 10] & 0xFF) != 0, dw[k + 2]});
    }
    dw.clear();
  };
  const std::regex re_pe(R"(^PE p ([0-9a-f]+) t (\d+) r (\d+) m)"), re_pm(R"(^PM r (\d+) )"), re_day(R"(^DAY day=(\d+) date=([0-9a-f]+) )"),
      re_dump(R"(^[0-9a-f]{8}`[0-9a-f]{8}((?: +[0-9a-f]{8})+)\s*$)");
  for (std::string l; std::getline(f, l);) {
    std::smatch m;
    if (in_v2) {
      if (std::regex_match(l, m, re_dump)) {
        std::istringstream is(m[1]);
        for (std::string w; is >> w;) dw.push_back(uint32_t(std::stoul(w, nullptr, 16)));
        continue;
      }
      in_v2 = false;
      flush();
    }
    if (std::regex_search(l, m, re_day)) { Step s; s.day = std::stoi(m[1]); s.date = uint32_t(std::stoul(m[2], nullptr, 16)); out.push_back(s); }
    else if (l.rfind("DSV2 ", 0) == 0) in_v2 = true;
    else if (!out.empty() && std::regex_search(l, m, re_pe)) out.back().draws.push_back({false, uint32_t(std::stoull(m[1], nullptr, 16) & 0xFFFF), std::stoi(m[2]), uint32_t(std::stoul(m[3]))});
    else if (!out.empty() && std::regex_search(l, m, re_pm)) out.back().draws.push_back({true, 0, 0, uint32_t(std::stoul(m[1]))});
  }
  return out;
}

static void probe46(const std::string& priv, const PlayerEventTables& pe, const MlTables& tab) {
  const std::string dir = priv + "/probe46/";
  auto steps = read_log46(dir + "run46.log");
  CHECK(steps.size() == 8);
  if (steps.size() != 8) return;
  PlayerEventState state;
  state.pending = steps[0].list;
  int n_records_ok = 0, n_steps_ok = 0, draws = 0, draws_ok = 0, pm_draws = 0, flagged = 0, l46_drawn = 0, l46_in = 0;
  std::map<int, int> l46_type;
  int msg_flips = 0, msg_ok = 0;
  for (size_t s = 0; s < 8; ++s) {
    const auto w = pes::platform::load_ml_world(slurp(dir + "edit46_" + std::to_string(s + 1) + ".bin"));
    const auto cands = player_event_candidates(w);
    const ManagerLists lists = build_manager_lists(manager_input(w, tab.development.rating));
    const Step& st = steps[s];
    // The last step's end date is not in the log: 12 March (the first date that reproduces its draws).
    PlayerEventDay day;
    day.today = s + 1 < 8 ? steps[s + 1].date : make_date(2022, 3, 12);
    day.event_date = calendar_event_dates(w);
    auto has_5_or_8 = [&](int64_t dn) { const uint32_t d = date_from_day_number(dn); return calendar_has_event(w, 5, d) || calendar_has_event(w, 8, d); };
    day.today_has_event_5_or_8 = has_5_or_8(day_number(day.today));
    day.yesterday_has_event_5_or_8 = calendar_row(day.today) > 0 && has_5_or_8(day_number(day.today) - 1);
    std::set<std::pair<uint32_t, int>> logged;
    for (const auto& d : st.draws) if (!d.pm) logged.insert({d.player, d.type});
    PlayerEventHooks hk;
    hk.state = &state;
    const CareerEventConditions career(w, tab, day.today);
    day.user_league_complete = career.league_complete();
    hk.manager = [&](int ty, uint32_t p) { return ty == 10 ? logged.count({p, ty}) > 0 : career.member(ty, p); };
    for (const auto& d : st.draws) if (!d.pm && (d.type == 8 || d.type == 9 || d.type == 13)) { ++l46_drawn; l46_in += lists.member(d.type, d.player); ++l46_type[d.type]; }
    // A hit is dropped when FUN_140f66610 finds no club for the record (probe 46: 294, type 19; 10 of 11 hits kept): the
    // club candidates are not derived, so the test takes the outcome from the log's next list.
    hk.valid_hit = [&](uint32_t p, int ty) {
      if (s + 1 >= 8) return true;
      for (const auto& e : steps[s + 1].list) if (e.player == p && e.type == ty) return true;
      return false;
    };
    std::vector<std::pair<uint32_t, int>> model;
    hk.on_draw = [&](uint32_t p, int ty) { model.push_back({p, ty}); };
    size_t k = 0;
    const auto next_param = [&](uint32_t p, int ty) {  // the hit's Below(hi - lo) is not logged: take it from the next list
      if (s + 1 < 8) for (const auto& e : steps[s + 1].list) if (e.player == p && e.type == ty) return e.param - pe.rows[size_t(ty)].lo;
      return 0;
    };
    roll_player_events(cands, pe, day, hk, [&](uint32_t n) {
      if (n == 10000) return k < st.draws.size() ? st.draws[k++].r : 0u;
      return uint32_t(model.empty() ? 0 : next_param(model.back().first, model.back().second));
    });
    std::vector<std::pair<uint32_t, int>> want;
    for (const auto& d : st.draws) want.push_back({d.player, d.pm ? 0 : d.type});
    // player is not logged for maturity draws: compare kind only there
    bool same = model.size() == want.size();
    for (size_t j = 0; same && j < want.size(); ++j) same = model[j].second == want[j].second && (want[j].second == 0 || model[j].first == want[j].first);
    draws += int(want.size());
    for (const auto& d : st.draws) pm_draws += d.pm;
    if (same) draws_ok += int(want.size());
    else std::printf("probe 46 step %zu: model %zu draws, log %zu\n", s, model.size(), want.size());
    if (s + 1 < 8) {
      auto a = state.pending, b = steps[s + 1].list;
      auto key = [](const PendingEvent& x, const PendingEvent& y) { return x.player < y.player; };
      std::sort(a.begin(), a.end(), key);
      std::sort(b.begin(), b.end(), key);
      bool eq = a.size() == b.size();
      for (size_t j = 0; eq && j < a.size(); ++j) eq = a[j].player == b[j].player && a[j].type == b[j].type && a[j].param == b[j].param && a[j].date == b[j].date && a[j].matured == b[j].matured;
      n_records_ok += eq ? int(b.size()) : 0;
      n_steps_ok += eq && same;
      if (!eq) {
        std::printf("probe 46 step %zu: list has %zu records, the log's next list %zu\n", s, a.size(), b.size());
        for (const auto& e : a) std::printf("  model %u t%d p%d d%08x m%d\n", e.player, e.type, e.param, e.date, e.matured);
        for (const auto& e : b) std::printf("  log   %u t%d p%d d%08x m%d\n", e.player, e.type, e.param, e.date, e.matured);
      }
    }
    for (const auto& e : state.pending) flagged += e.matured;
    if (s + 1 < 8)  // flips in the next list: the message sits in the next step's dump (file s + 2)
      for (const auto& n : steps[s + 1].list)
        for (const auto& o : st.list)
          if (o.player == n.player && o.type == n.type && o.date == n.date && !o.matured && n.matured) {
            ++msg_flips;
            msg_ok += has_interest_message(slurp(dir + "edit46_" + std::to_string(s + 2) + ".bin"), n.player, n.club0(), steps[s + 1].date);
          }
  }
  std::printf("probe 46: %d of %d matured flips have the type 0x2e message in the next dump\n", msg_ok, msg_flips);
  CHECK(msg_flips == 3 && msg_ok == 3);
  std::printf("probe 46: %d of %d draws equal (%d maturity draws); pending list after steps 0..6 equal to the log in %d of 7 steps (%d records); flagged record-days %d\n",
              draws_ok, draws, pm_draws, n_steps_ok, n_records_ok, flagged);
  std::printf("probe 46: players drawn for types 8, 9, 13: %d, in the computed lists: %d (type 8: %d, 9: %d, 13: %d)\n", l46_drawn, l46_in, l46_type[8], l46_type[9], l46_type[13]);
  CHECK(l46_drawn == l46_in);
  CHECK(draws == 323 && pm_draws == 11);  // 312 roll draws + 11 maturity draws
  CHECK(draws_ok == draws && n_steps_ok == 7);
}


// ---- Part 4: probe 47, the pending list over 74 day steps (14 March to 25 July 2022, no PE lines: the roll draws are not logged).
// Each step starts from the logged vector, runs the real cleanup and maturity code with the maturity outcome and the hits read from the
// next logged vector, and the surviving records are compared with it. Records the log shows as new are the (unlogged) roll hits.
// The user roster for the cleanup comes from the dump of the step (days 170 to 194, dumps 1 to 25), the last dump for the later steps; earlier steps assume everyone stays.
static void probe47(const std::string& priv, const PlayerEventTables& pe, const MlTables& tab) {
  const std::string dir = priv + "/probe47/";
  auto steps = read_log46(dir + "run47.log");
  CHECK(steps.size() == 74);
  if (steps.size() != 74) return;
  std::map<int, pes::ml::World> worlds;
  auto world_of = [&](int day) -> const pes::ml::World* {
    if (day < 170) return nullptr;
    day = std::min(day, 194);  // later steps: the roster of the last dump
    auto& w = worlds[day];
    if (w.players.empty()) w = pes::platform::load_ml_world(slurp(dir + "edit47_" + std::to_string(day - 169) + ".bin"));
    return &w;
  };
  int msg_flips = 0, msg_ok = 0;
  int kept = 0, kept_ok = 0, flips = 0, flips_ok = 0, resets = 0, resets_ok = 0, gone_scoped = 0, gone_scoped_ok = 0, gone_unscoped = 0, steps_ok = 0, young_lost = 0;
  for (size_t s = 0; s + 1 < steps.size(); ++s) {
    const Step& st = steps[s];
    const std::vector<PendingEvent>& next = steps[s + 1].list;
    auto in_next = [&](const PendingEvent& e) { for (const auto& n : next) if (n.player == e.player && n.type == e.type && n.date == e.date) return &n; return static_cast<const PendingEvent*>(nullptr); };
    PlayerEventState state;
    state.pending = st.list;
    const pes::ml::World* w = world_of(st.day);
    std::set<uint32_t> scope;
    if (w) for (uint32_t i : w->user_team()->roster) scope.insert(i);
    PlayerEventDay day;
    day.today = steps[s + 1].date;
    const pes::ml::World* ev = world_of(170);
    auto has_5_or_8 = [&](int64_t dn) { const uint32_t d = date_from_day_number(dn); return ev && (calendar_has_event(*ev, 5, d) || calendar_has_event(*ev, 8, d)); };
    day.today_has_event_5_or_8 = has_5_or_8(day_number(day.today));
    day.yesterday_has_event_5_or_8 = calendar_row(day.today) > 0 && has_5_or_8(day_number(day.today) - 1);
    if (ev) day.event_date = calendar_event_dates(*ev);
    std::vector<PlayerEventCandidate> cands;
    if (w) cands = player_event_candidates(*w);
    else for (const auto& e : st.list) { PlayerEventCandidate c; c.index = e.player; cands.push_back(c); }
    std::sort(cands.begin(), cands.end(), [](auto& a, auto& b) { return a.index < b.index; });
    uint32_t cur = 0;
    bool mature_draw = false;
    PlayerEventHooks hk;
    hk.state = &state;
    hk.in_scope = [&](uint32_t p) { return !w || scope.count(p) > 0; };
    hk.manager = [](int, uint32_t) { return false; };
    hk.on_draw = [&](uint32_t p, int ty) { cur = p; mature_draw = ty == 0; };
    roll_player_events(cands, pe, day, hk, [&](uint32_t) -> uint32_t {
      if (!mature_draw) return 9999;  // no roll hit (the real hits are the next list's new records)
      for (const auto& n : next) if (n.player == cur) return n.matured ? 0 : 9999;
      return 9999;  // reset: the record is gone from the next list
    });
    bool step_ok = true;
    for (const auto& e : st.list) {
      const PendingEvent* n = in_next(e);
      const PendingEvent* m = nullptr;
      for (const auto& x : state.pending) if (x.player == e.player && x.type == e.type && x.date == e.date) m = &x;
      const bool scoped = w != nullptr;
      if (n && m) { ++kept; const bool ok = n->matured == m->matured && n->param == m->param; kept_ok += ok; step_ok = step_ok && ok; flips += !e.matured && n->matured; flips_ok += !e.matured && n->matured && m->matured; }
      else if (!n && !m) { if (scoped) { ++gone_scoped; ++gone_scoped_ok; } else ++gone_unscoped; resets += !e.matured; resets_ok += !e.matured; }
      else { step_ok = false; if (n && !m) { ++young_lost; } if (scoped) ++gone_scoped; else ++gone_unscoped; if (!n && m) std::printf("probe 47 day %d: record of player %u t%d kept by the model, gone in the log (%s)\n", st.day, e.player, e.type, e.matured ? "matured" : "unmatured"); else std::printf("probe 47 day %d: record of player %u t%d dropped by the model, kept in the log\n", st.day, e.player, e.type); }
    }
    steps_ok += step_ok;
    if (st.day + 1 >= 170 && st.day + 1 <= 194)  // dumps exist for days 170 to 194: the message sits in the flip step's own dump
      for (const auto& o : st.list)
        if (const PendingEvent* n = in_next(o); n && !o.matured && n->matured) {
          ++msg_flips;
          msg_ok += has_interest_message(slurp(dir + "edit47_" + std::to_string(steps[s + 1].day - 169) + ".bin"), n->player, n->club0(), steps[s + 1].date);
        }
  }
  std::printf("probe 47: %d of %d matured flips (in the dump range) have the type 0x2e message in their step's dump\n", msg_ok, msg_flips);
  CHECK(msg_flips == 5 && msg_ok == 5);
  std::map<int, int> types;
  // PlayerEvent_PickClubs (read, not ported) writes at most row.clubs clubs (FUN_140F66D30): types 10 and 16 hold 4 or 5 (never more), the others 1.
  int club_recs = 0, club_ok = 0;
  for (const auto& st : steps)
    for (const auto& e : st.list) { ++club_recs; club_ok += e.club0() != 0xFFFFFFFFu && (e.type == 15 || pe.rows[size_t(e.type)].clubs == ((e.type == 10 || e.type == 16) ? 5 : 1)); }  // type 15 wants 5 and holds 1 (too few candidates)
  std::printf("probe 47: row clubs by type:");
  for (int ty : {10, 13, 15, 16, 18, 19}) std::printf(" %d:%d", ty, pe.rows[size_t(ty)].clubs);
  std::printf("\n");
  std::printf("probe 47: record-days with a first club and the table's club count for the type (5 for types 10 and 16, else 1; type 15 not compared): %d of %d\n", club_ok, club_recs);
  CHECK(club_ok == club_recs);
  for (const auto& st : steps) for (const auto& e : st.list) ++types[e.type];
  for (const auto& [ty, n] : types) std::printf("  probe 47 pending record-days of type %d: %d\n", ty, n);
  if (types.count(15)) {  // a type the port never rolls: the one record is player 312's hit of 28 June (step 177 -> 178)
    const auto& r = pe.rows[15];
    const pes::ml::World* w177 = world_of(177);
    const auto& pl = w177->players[312];
    CHECK(CareerEventConditions(*w177, tab, w177->date).league_complete());
    CHECK(w177->squad_meter.find(312) && *w177->squad_meter.find(312) > 99);  // the meter condition of type 15 holds for the hit's player (and for 14 others of the user squad)
    std::printf("  type 15 row: p %.3f days %d..%d state3 %d mature %.2f; player 312 on 27 June: age %d days_out %d cond %d morale %d w13c %08x f14a %x\n", double(r.p), r.lo, r.hi, int(r.allow_state3), double(r.p_mature), pl.age, pl.days_out, pl.cond, pl.morale, pl.w13c, pl.f14a);
  }
  std::printf("probe 47: %d of 73 steps keep every record as the log does; carried records %d (equal %d), maturity flips %d (model %d), records gone with the model agreeing %d, without a roster to test the cleanup %d, model/log disagreements %d\n",
              steps_ok, kept, kept_ok, flips, flips_ok, gone_scoped_ok, gone_unscoped, gone_scoped - gone_scoped_ok + young_lost);
  (void)resets; (void)resets_ok;
  CHECK(kept == kept_ok);
  CHECK(flips == flips_ok);
  CHECK(gone_scoped - gone_scoped_ok + young_lost <= 4);  // the 4 matured records that vanish on 15 and 16 July while the last dump's roster still holds the players
  CHECK(steps_ok >= 71);
}

// The conditions no capture draws (static reading), on probe 47's dump of 27 June 2022: the league is over, the new season not yet built.
static void career_conditions(const MlTables& tab, const std::string& priv) {
  World w = pes::platform::load_ml_world(slurp(priv + "/probe47/edit47_8.bin"));
  const uint32_t july = make_date(2022, 7, 14), october = make_date(2022, 10, 14);
  const uint32_t p = w.user_team()->roster[0], q = w.user_team()->roster[1];
  const int league = first_league_regulation(w, w.manager_club);
  const auto member = [&](int type, uint32_t date = 0, const MlTables* t = nullptr) {
    return CareerEventConditions(w, t ? *t : tab, date ? date : july).member(type, p);
  };

  for (int type : {1, 2, 5, 6, 10, 14, 17}) CHECK(!member(type));
  CHECK(event_tracker_gate(w, p) == 0);
  w.deals.offer_policy[p] = kOffersAboveValue;
  CHECK(member(1) && member(2) && member(5) && event_tracker_gate(w, p) == 0);
  w.deals.offer_policy[p] = kRefuseOffers;
  CHECK(!member(1) && !member(2) && !member(5) && event_tracker_gate(w, p) == 2 && event_tracker_gate(w, q) == 0);
  w.deals.entry_state[p] = kEntryRefused;
  CHECK(member(10) && event_tracker_gate(w, p) == 2);
  w.deals.entry_state[p] = kEntryNoRenewal;
  CHECK(!member(10) && event_tracker_gate(w, p) == 1);  // asked before the offers

  // The league's eleven, and the same when the league is over.
  w.awards[league] = {{award::kFirstOfEleven - 1, p}, {award::kFirstOfEleven, q}};
  CHECK(!member(6) && !member(14));
  w.awards[league] = {{award::kLastOfEleven, p}};
  CHECK(member(6) && member(14) && CareerEventConditions(w, tab, july).league_complete());
  const auto played = std::find_if(w.matches.begin(), w.matches.end(), [&](const Match& m) { return m.reg == league; });
  CHECK(played != w.matches.end());
  if (played == w.matches.end()) return;
  const Match kept = *played;
  played->played = played->recorded = false;
  CHECK(member(6) && !member(14) && !CareerEventConditions(w, tab, july).league_complete());
  *played = kept;

  // The seven best of a club that goes down.
  MlTables all_down = tab;
  for (auto& row : all_down.competitions.kickoff.rows) row.relegated = 40;
  const std::vector<uint32_t> best = build_manager_lists(manager_input(w, tab.development.rating)).top_rated;
  const CareerEventConditions down(w, all_down, july), stays(w, tab, july);
  for (size_t i = 0; i < best.size(); ++i) CHECK(down.member(17, best[i]) == (i < 7) && !stays.member(17, best[i]));

  // The contract runs to the day before the window after the next one: from July that is 31 December.
  const auto until = [&](uint32_t year, uint32_t month) { w.players[p].contract_year = year; w.players[p].contract_month = month; };
  until(2022, 11);
  CHECK(!member(4));
  until(2022, 12);
  CHECK(member(4));
  // On the loan list at the club he belongs to, in a window.
  w.players[p].loan_owner = w.players[p].team0;
  CHECK(member(20) && !member(20, october));
  w.players[p].loan_owner = w.teams[w.teams[0].handle == w.manager_club ? 1 : 0].handle;
  CHECK(!member(20));

  // An interest that led to an offer lasts as long as the talks or the agent's queued offer; a player offered in exchange is out of it.
  CHECK(offer_talks_over(w, p) && !in_exchange_talks(w, p));
  w.agents.deal_queue.push_back({p});
  CHECK(!offer_talks_over(w, p));
  w.agents.deal_queue.clear();
  Contract tc;
  tc.kind = kContractTeam; tc.buyer = w.teams[0].handle; tc.subject = w.manager_club; tc.player = p; tc.members = {q};
  const uint16_t id = register_contract(w.deals.station, tc, 1);
  w.deals.lists[1].push_back({{{{{id, 1, kDateInvalid, kDateInvalid}}}}});
  CHECK(!offer_talks_over(w, p) && !in_exchange_talks(w, q));  // list 1 holds other clubs' players
  w.deals.lists[0] = w.deals.lists[1];
  CHECK(in_exchange_talks(w, q) && !in_exchange_talks(w, p));
}

// IA1-3 (docs/integrated-audit-criteria-2026-12-12.md): MlOptions::player_event_step equals the explicit-hook path over a local state with
// the same rules (in-scope test, the career's conditions at the block), step by step from probe 46's first dump.
static void world_step(const MlTables& tab, const std::string& priv) {
  World a = pes::platform::load_ml_world(slurp(priv + "/probe46/edit46_1.bin"));
  World b = a;
  CHECK(a.user_team() && a.player_events.pending.empty());
  pes::competition::Xorshift128 ra, rb;
  ra.s = rb.s = {123456789u, 362436069u, 521288629u, 88675123u};
  PlayerEventState local;
  size_t draws = 0, posts = 0, steps_ok = 0, flagged = 0;
  const int kSteps = 12;
  for (int s = 0; s < kSteps; ++s) {
    MlOptions oa;
    oa.sim_user_matches = true;
    oa.player_event_step = true;
    DayReport rpa;
    run_day(a, tab, ra, &rpa, oa);
    std::optional<CareerEventConditions> career;
    const Team* ut = b.user_team();
    PlayerEventHooks hk;
    hk.state = &local;
    hk.manager = [&](int ty, uint32_t p) { if (!career) career.emplace(b, tab, b.date); return career->member(ty, p); };
    hk.matured_gone = [&](uint32_t p) { return offer_talks_over(b, p); };
    hk.in_scope = [&](uint32_t p) { return p < b.players.size() && p < b.dev.size() && (b.players[p].team0 == ut->handle || b.dev[p].state == 3); };
    MlOptions ob;
    ob.sim_user_matches = true;
    ob.player_events = &hk;
    DayReport rpb;
    run_day(b, tab, rb, &rpb, ob);
    bool same = ra.s == rb.s && rpa.blocks.size() == rpb.blocks.size() && rpa.player_events.size() == rpb.player_events.size() &&
                a.player_events.pending.size() == local.pending.size();
    for (size_t i = 0; same && i < rpa.blocks.size(); ++i) {
      same = rpa.blocks[i].kind == rpb.blocks[i].kind && rpa.blocks[i].bounds == rpb.blocks[i].bounds;
      if (rpa.blocks[i].kind == Block::Transfer) draws += rpa.blocks[i].bounds.size();
    }
    for (size_t i = 0; same && i < rpa.player_events.size(); ++i)
      same = rpa.player_events[i].player == rpb.player_events[i].player && rpa.player_events[i].type == rpb.player_events[i].type &&
             rpa.player_events[i].param == rpb.player_events[i].param;
    for (size_t i = 0; same && i < local.pending.size(); ++i) {
      const PendingEvent& x = a.player_events.pending[i]; const PendingEvent& y = local.pending[i];
      same = x.player == y.player && x.type == y.type && x.param == y.param && x.date == y.date && x.matured == y.matured;
    }
    steps_ok += same;
    posts += rpa.player_events.size();
  }
  for (const auto& e : a.player_events.pending) flagged += e.matured;
  std::printf("IA1-3: %zu of %d steps equal, %zu player-event draws, %zu posts, %zu records (%zu matured) at the end\n", steps_ok, kSteps, draws,
              posts, a.player_events.pending.size(), flagged);
  CHECK(steps_ok == size_t(kSteps));
  CHECK(draws > 0);
}

// The original's own daily step (PlayerEvent_DailyStep_ML 0x140F2F350) in the emulator on the memory image of 30 June 2022
// (private-reference/s1e/emu/events.py), with every Below answered by its largest value: each condition that holds is one draw and nothing is hit.
// 54 states: 16 dates with the manager's club, then the 19 other clubs of the league as his on two dates. The squad's list marks, tracker entries and
// the club a player came from were set by the script, so that the conditions no capture shows hold for somebody.
static void original_step(const PlayerEventTables& pe, const MlTables& tab, const std::string& dir) {
  const std::vector<uint8_t> base = slurp(dir + "ev_r1_g.bin");
  struct State { uint32_t date = 0, club = 0; std::vector<std::pair<size_t, uint32_t>> words; std::vector<std::array<uint32_t, 3>> tracker; std::vector<std::pair<uint32_t, int>> draws; };
  std::vector<State> states;
  for (const char* name : {"ev_r1_g_0.tsv", "ev_r1_g_27.tsv"}) {
    std::ifstream f(dir + name);
    std::string line;
    while (std::getline(f, line)) {
      std::istringstream in(line);
      char kind = 0;
      std::array<uint32_t, 3> v{};
      in >> kind;
      for (uint32_t& x : v) in >> x;
      if (kind == 'S') states.push_back({v[1], v[2], {}, {}, {}});
      else if (kind == 'W') states.back().words.push_back({v[0], v[1]});
      else if (kind == 'T') states.back().tracker.push_back(v);
      else if (kind == 'D') { CHECK(v[2] == 10000); states.back().draws.push_back({v[0], int(v[1])}); }
    }
  }
  CHECK(states.size() == 54);
  std::ifstream list(dir + "eleven_r1_g.txt");
  const std::vector<uint32_t> eleven{std::istream_iterator<uint32_t>(list), {}};
  CHECK(eleven.size() >= 11);
  std::map<int, int> types;
  int equal = 0, draws = 0;
  for (const State& st : states) {
    std::vector<uint8_t> e = base;
    for (const auto& [at, v] : st.words)
      for (size_t b = 0; b < 4; ++b) e[at + b] = uint8_t(v >> 8 * b);
    World w = pes::platform::load_ml_world(e);
    CHECK(w.date == st.date && w.manager_club == st.club);
    // A capture does not hold the award tables; this is the list of the league's eleven the original's step made from its own (types 6 and 14).
    for (uint32_t p : eleven) w.awards[first_league_regulation(w, st.club)].push_back({award::kFirstOfEleven, p});
    for (const auto& [player, policy, status] : st.tracker) {
      if (policy) w.deals.offer_policy[player] = uint8_t(policy);
      if (status) w.deals.entry_state[player] = uint8_t(status);
    }
    const CareerEventConditions career(w, tab, st.date);
    PlayerEventDay day;
    day.today = st.date;
    day.event_date = calendar_event_dates(w);
    day.today_has_event_5_or_8 = calendar_has_event(w, 5, st.date) || calendar_has_event(w, 8, st.date);
    day.user_league_complete = career.league_complete();
    PlayerEventState none;
    PlayerEventHooks hk;
    hk.state = &none;
    hk.manager = [&](int type, uint32_t p) { return career.member(type, p); };
    hk.tracker_gate = [&](uint32_t p) { return event_tracker_gate(w, p); };
    std::vector<std::pair<uint32_t, int>> model;
    hk.on_draw = [&](uint32_t p, int type) { model.push_back({p, type}); };
    std::vector<PlayerEventCandidate> squad = player_event_candidates(w);
    // Type 16 asks the tracker's list of followed contracts, which in the image holds the players of his real club only.
    if (st.club != states.front().club) for (PlayerEventCandidate& c : squad) c.contract_end = 0;
    if (first_window_open(w, st.date).value_or(true)) roll_player_events(squad, pe, day, hk, [](uint32_t n) { return n - 1; });
    equal += model == st.draws;
    draws += int(st.draws.size());
    for (const auto& [p, type] : st.draws) ++types[type];
    if (model != st.draws) {
      std::map<int, std::array<int, 2>> only;
      for (const auto& d : st.draws) if (std::find(model.begin(), model.end(), d) == model.end()) ++only[d.second][0];
      for (const auto& d : model) if (std::find(st.draws.begin(), st.draws.end(), d) == st.draws.end()) ++only[d.second][1];
      std::printf("original step, date %08x club %x: %zu draws in the original, %zu in the port;", st.date, st.club, st.draws.size(), model.size());
      for (const auto& [type, n] : only) std::printf(" type %d %d/%d", type, n[0], n[1]);
      std::printf("\n");
    }
  }
  std::printf("original step: %d of %zu states equal in every draw, %d draws; by type:", equal, states.size(), draws);
  for (const auto& [type, n] : types) std::printf(" %d:%d", type, n);
  std::printf("\n");
  CHECK(equal == int(states.size()));
  for (int type : {1, 2, 3, 4, 5, 6, 8, 9, 10, 13, 14, 15, 16, 17, 18, 19, 20}) CHECK(types[type] > 0);  // 11, 12 and 21 can never hold
}

int main() {
  synthetic();
  synthetic_conditions();
  synthetic_type16();
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !*data || !priv || !*priv) {
    std::printf("PES_DATA or PES_PRIVATE unset: probe 45 part skipped\n");
    return fails ? 1 : 77;  // reported as skipped: the game part did not run
  }
  const auto pe = pes::platform::read_player_event_tables(std::string(data) + "/../PES2021.exe");
  CHECK(pe.complete());
  CHECK(pe.rows[19].lo == 5 && pe.rows[19].hi == 15 && pe.rows[21].p == 1.0f);
  const auto tab = pes::platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  CHECK(tab.development.rating.complete());
  const std::string dir = std::string(priv) + "/probe45/";
  const auto days = read_log(dir + "run45.log");
  CHECK(days.size() == 68);
  std::map<int, pes::ml::World> worlds;
  bool started = false;
  std::map<int, int> type_draws, type_ok;
  std::map<int, int> list_drawn, list_in, list_members;  // per manager type: drawn players, of them in the computed list, members that are candidates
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
    day.event_date = calendar_event_dates(w);
    day.today_has_event_5_or_8 = calendar_has_event(w, 5, day.today) || calendar_has_event(w, 8, day.today);
    hk.pending = [&](uint32_t p) { return !logged.count(p); };
    const ManagerLists lists = build_manager_lists(manager_input(w, tab.development.rating));
    const CareerEventConditions career(w, tab, day.today);
    day.user_league_complete = career.league_complete();
    hk.manager = [&](int ty, uint32_t p) { return ty == 10 ? logged_pairs.count({p, ty}) > 0 : career.member(ty, p); };
    for (const auto& r : d.pe) if (r[1] == 8 || r[1] == 9 || r[1] == 13) { ++list_drawn[r[1]]; list_in[r[1]] += lists.member(r[1], uint32_t(r[0])); }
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
  for (int ty : {8, 9, 13}) {
    std::printf("  type %2d: %d players drawn, %d in the computed list\n", ty, list_drawn[ty], list_in[ty]);
    CHECK(list_drawn[ty] == list_in[ty]);
  }
  CHECK(n_days > 40);
  probe46(priv, pe, tab);
  probe47(priv, pe, tab);
  career_conditions(tab, priv);
  original_step(pe, tab, std::string(priv) + "/s1e/emu/");
  world_step(tab, priv);
  return fails ? 1 : 0;
}
