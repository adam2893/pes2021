// CPU contract renewals (ComAgent_RenewContracts 0x140F283B0, port in ml/renewal.cpp) against four captured steps: probe 48 dump 5 -> 6
// (30 June -> 1 July 2022, with the generator state and every Below draw logged), probes 42 (edit42_7 -> 8) and 47 (edit47_11 -> 12),
// and the 1 January 2022 step of probe 45 (edit45_20 -> edit45_se8). Needs PES_DATA and PES_PRIVATE.
//
// What is checked, and what is not. The one input a capture cannot give is the club's tier for each player: the game reads it from a
// per-club plan it caches until the squad changes (club_plan_tiers is the port of how the plan is built, from the current squad, and
// agrees with the game for only part of the players). So the rule is checked given the tier: every renewal outcome must be explained by
// one tier's row (eligibility by days, class, years, base year), wages must equal the wage rule, years of the fixed-length rows must equal
// the game's, and on probe 48 the Below(3) draws are replayed from the logged generator state in the game's club and squad order.
// The loans ending on the step go back first (return_due_loans), as in the game (2026-11-19, correction C1): a renewed returnee is priced
// at his owner's club. Without the returns, probe 48's returnees got the game's wage 0 times of 8 renewed; with them 124 of 124.
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <map>
#include <set>
#include <string>
#include <vector>
#include "ml/calendar.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"
#include "ml/renewal.h"
#include "ml/squad.h"
#include "season_awards_of.h"

using namespace pes::ml;

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++fails; } } while (0)

static std::vector<uint8_t> slurp(const std::string& p) {
  std::ifstream f(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), {}};
}
static World load(const std::string& p) {
  const auto raw = slurp(p);
  return raw.empty() ? World{} : pes::platform::load_ml_world(raw);
}

namespace {
struct Cand { int ext = -1; bool moved = false; };

// The loans that end on the step (before the returns), and the returns themselves: the world is set to the day before `today` so the
// loans ending that day are due.
std::vector<char> due_loans(const World& w, uint32_t today) {
  std::vector<char> due;
  for (const Player& q : w.players) due.push_back((q.f14a & 1) && q.loan_end && day_number(q.loan_end) < day_number(today));
  return due;
}
size_t return_loans_first(World& w, uint32_t today, const pes::team::RatingTables& rating) {
  w.date = date_from_day_number(day_number(today) - 1);
  return return_due_loans(w, rating);
}

// Alignment of the class-1 candidates (in the game's visiting order) with the logged draws: each candidate either took the next draw
// (its new year then is base + 3 + draw) or took none. The step touches some contracts again afterwards (transfers, listed and loaned
// players), so a few consumers disagree with their draw; the alignment minimises those.
std::vector<uint8_t> align(const std::vector<Cand>& c, const std::vector<int>& d) {
  const size_t n = c.size(), m = d.size();
  std::vector<int> prev(m + 1, 1 << 29), cur(m + 1);
  std::vector<uint8_t> back(n * (m + 1), 0);
  prev[0] = 0;
  for (size_t i = 0; i < n; ++i) {
    std::fill(cur.begin(), cur.end(), 1 << 29);
    const bool six = c[i].ext >= 3 && c[i].ext <= 5;
    for (size_t j = 0; j <= m; ++j) {
      if (prev[j] >= (1 << 29)) continue;
      const int skip = prev[j] + (six && !c[i].moved ? 5 : 0);
      if (skip < cur[j]) { cur[j] = skip; back[i * (m + 1) + j] = 0; }
      if (j < m) {
        const int take = prev[j] + (six && c[i].ext - 3 == d[j] ? 0 : c[i].moved ? 1 : 3);
        if (take < cur[j + 1]) { cur[j + 1] = take; back[i * (m + 1) + j + 1] = 1; }
      }
    }
    prev = cur;
  }
  std::vector<uint8_t> took(n, 0);
  size_t j = m;
  for (size_t i = n; i-- > 0;) { took[i] = back[i * (m + 1) + j]; if (took[i]) --j; }
  return took;
}

struct Stats {
  size_t renewed = 0, no_tier = 0, fixed = 0, fixed_eq = 0, wage_n = 0, wage_eq = 0, six = 0, six_range = 0, plan_eq = 0, plan_n = 0, kept_eq = 0, kept_total = 0;
  size_t own_total = 0, rng_draws = 0, free_n = 0, free_eq = 0, loan_bumped = 0, draws = 0, draw_eq = 0, set_n = 0, set_eq = 0;
  size_t ret_n = 0, ret_eq = 0;  // renewed returnees, and those whose wage equals the game's
};

// `draw_values`: the logged Below(3) results in order (empty = no log: the six-year rows are only range-checked).
Stats check_pair(const char* name, const World& Araw, const World& B, const MlTables& tab, uint32_t today, bool summer, const std::vector<int>& draw_values,
                 pes::competition::Xorshift128 rng, const std::vector<char>& due) {
  const int age_step = summer ? 0 : 1;  // the 1 January step ages the players before the agents run
  Stats st;
  World A = Araw;
  // The fame the wage reads is the one after the step (the rise is another block's: no rule yet): taken from the later dump.
  for (size_t i = 0; i < A.players.size(); ++i) {
    A.players[i].f13c = B.players[i].f13c;
    A.players[i].w13c = (A.players[i].w13c & ~(0xFFFu << 6)) | (B.players[i].w13c & (0xFFFu << 6));
  }
  // The threshold table is the first call's of the session (calendar unknown here): taken from the later dump's calendar.
  A.renew_thr = renew_thresholds(calendar_event_date(B, 3).value(), calendar_event_date(B, 5).value(), calendar_event_date(B, 6).value());
  A.renew_thr_set = true;
  const World A0 = A;
  const auto thr = A0.renew_thr;
  auto cls_of = [&](const Player& p) { return p.age + age_step > 23 ? 1 + (p.age + age_step > 29) : 0; };
  auto base_of = [&](const Player& p) { return int(today & 0xFFFF) + ((p.contract_month < int(today >> 16 & 0xFF)) ? 1 : 0); };
  auto days_of = [&](const Player& p) { return days_between(make_date(p.contract_year, p.contract_month, 31), today); };
  auto eligible_club = [&](const Team& tm) {
    return tm.handle != 0xFFFFFFFFu && !tm.non_club && !tm.user && (tm.handle >> 14) != 0x136B && (tm.handle >> 14) != 0x1409 && !tm.roster.empty();
  };
  // Class-1 candidates in the game's order, for the alignment with the draws.
  std::vector<Cand> cands;
  std::map<uint64_t, size_t> cand_of;
  if (!draw_values.empty())
    for (size_t k = 0; k < A0.teams.size(); ++k) {
      const Team& tm = A0.teams[k];
      if (!eligible_club(tm)) continue;
      for (size_t s = 0; s < tm.roster.size(); ++s) {  // the roster is the squad ref list in order (no null refs inside the count)
        const uint32_t i = tm.roster[s];
        const Player& p = A0.players[i];
        if (cls_of(p) != 1 || days_of(p) > thr[4] || (p.w13c >> 26 & 1)) continue;
        Cand c;
        c.moved = B.players[i].team0 != p.team0;
        c.ext = B.players[i].contract_year == p.contract_year ? -1 : B.players[i].contract_year - base_of(p);
        cand_of[uint64_t(k) << 32 | s] = cands.size();
        cands.push_back(c);
      }
    }
  const auto took = draw_values.empty() ? std::vector<uint8_t>() : align(cands, draw_values);
  auto fits = [&](size_t k, size_t s, uint32_t i) -> int {
    const Player& p = A0.players[i];
    const Player& q = B.players[i];
    const int cls = cls_of(p), days = days_of(p), ext = q.contract_year - base_of(p);
    const bool moved = q.team0 != p.team0;  // a transfer signs its own contract: the renewal cannot be read from it
    const bool renewed = !moved && (p.contract_year != q.contract_year || p.wage != q.wage);
    int first = 1;
    if (const auto it = cand_of.find(uint64_t(k) << 32 | s); it != cand_of.end()) {
      if (took[it->second]) return 1;  // this candidate took a draw: a six-year row (tiers 1 to 3)
      first = 4;                       // it did not: any other row, or none
    } else if (moved && cls == 1 && days <= thr[4] && !(p.w13c >> 26 & 1) && draw_values.empty()) {
      return 7;
    }
    for (int tier = first; tier < 8; ++tier) {
      const size_t row = size_t(cls + 3 * tier);
      const int years = tab.transfers.renew.years[row];
      if (renewed ? days <= thr[row] && (years == ext || (years == 6 && ext >= 3 && ext <= 5)) : days > thr[row]) return tier;
    }
    if (first == 1) ++st.no_tier;  // nothing explains it (a candidate left out of the draws is modified later in the step: not counted)
    return 7;
  };
  const auto rep = renew_contracts(A, tab, today, summer, {}, rng, fits, age_step);
  st.renewed = rep.renewed;
  st.loan_bumped = rep.loan_bumped;
  st.rng_draws = rep.draws;
  for (uint32_t i : rep.order) {
    const Player& a = A.players[i];
    const Player& p0 = A0.players[i];
    const Player& b = B.players[i];
    if (b.team0 != p0.team0) continue;  // moved: its contract is a transfer's
    const int base = base_of(p0), cls = cls_of(p0);
    const int e = b.contract_year - base;
    if (p0.wage != 0) { ++st.wage_n; st.wage_eq += a.wage == b.wage; }
    if (cls == 1 && a.contract_year - base >= 3 && a.contract_year - base <= 5) {
      ++st.six;
      st.six_range += e >= 3 && e <= 5;
      if (!draw_values.empty()) { ++st.draws; st.draw_eq += a.contract_year == b.contract_year; }
    } else {
      ++st.fixed;
      st.fixed_eq += a.contract_year == b.contract_year;
    }
  }
  if (summer) {  // free players: state 1 gets a contract ending 31 August two years on (event 3 day only)
    for (uint32_t i = 0; i < A.players.size(); ++i) {
      if ((A0.players[i].w13c & 0xF) != 1 || !A0.dev[i].present) continue;
      if (B.players[i].team0 != A0.players[i].team0 || B.players[i].age < A0.players[i].age || (A0.players[i].w13c >> 26 & 1)) continue;  // not transferred, not reset as a retiree
      ++st.free_n;
      st.free_eq += A.players[i].contract_year == B.players[i].contract_year && A.players[i].contract_month == B.players[i].contract_month;
    }
  }
  // The plan's own tiers (club_plan_tiers): how far the game's outcome agrees with them.
  {
    pes::competition::Xorshift128 r2 = rng;
    World C = A0;
    const auto own = renew_contracts(C, tab, today, summer, {}, r2, nullptr, age_step);
    std::set<uint32_t> mine(own.order.begin(), own.order.end());
    st.own_total = own.renewed;
    // The agent's plan (search on): built from this squad, so only plans older than the capture can differ.
    World K = A0;
    K.agents.index.built = true;
    pes::competition::Xorshift128 r3 = rng;
    const auto kept = renew_contracts(K, tab, today, summer, {}, r3, nullptr, age_step);
    const std::set<uint32_t> agent(kept.order.begin(), kept.order.end());
    st.kept_total = kept.renewed;
    for (uint32_t i : rep.order) {
      if (B.players[i].team0 != A0.players[i].team0) continue;
      const bool six = cls_of(A0.players[i]) == 1;
      const int base = base_of(A0.players[i]), ea = K.players[i].contract_year - base, eb = B.players[i].contract_year - base;
      st.kept_eq += agent.count(i) && (six && ea >= 3 && ea <= 5 ? eb >= 3 && eb <= 5 : ea == eb);
    }
    for (uint32_t i : rep.order) {
      if (B.players[i].team0 != A0.players[i].team0) continue;
      ++st.set_n;
      st.set_eq += mine.count(i) > 0;
      ++st.plan_n;
      const int cls = cls_of(A0.players[i]), base = base_of(A0.players[i]);
      const int ea = C.players[i].contract_year - base, eb = B.players[i].contract_year - base;
      st.plan_eq += mine.count(i) && (cls == 1 && ea >= 3 && ea <= 5 ? eb >= 3 && eb <= 5 : ea == eb);
    }
  }
  for (uint32_t i : rep.order)
    if (i < due.size() && due[i]) { ++st.ret_n; st.ret_eq += A.players[i].wage == B.players[i].wage; }
  std::printf("%s: renewed %zu (no tier explains %zu); fixed-length years equal %zu of %zu; six-year rows in range %zu of %zu", name, st.renewed, st.no_tier,
              st.fixed_eq, st.fixed, st.six_range, st.six);
  if (st.draws) std::printf(", draw years equal %zu of %zu", st.draw_eq, st.draws);
  std::printf("; wages equal %zu of %zu; returnees renewed %zu, wage equal %zu", st.wage_eq, st.wage_n, st.ret_n, st.ret_eq);
  if (summer) std::printf("; free players equal %zu of %zu", st.free_eq, st.free_n);
  std::printf("; with the plan's own tiers: renews %zu (game %zu), of the game's renewals %zu of %zu, same outcome %zu of %zu; with the agent's plan: renews %zu, same outcome %zu\n", st.own_total, st.renewed, st.set_eq, st.set_n, st.plan_eq, st.plan_n, st.kept_total, st.kept_eq);
  return st;
}
}  // namespace

int main() {
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !*data || !priv || !*priv) { std::printf("PES_DATA or PES_PRIVATE unset: skipped\n"); return 77; }
  const std::string exe = std::string(data) + "/../PES2021.exe", root = std::string(priv) + "/";
  const MlTables tab = pes::platform::read_ml_tables(exe);
  CHECK(tab.transfers.renew.loaded && tab.development.rating.complete());
  CHECK(renew_thresholds(make_date(2022, 7, 1), make_date(2022, 8, 31), make_date(2023, 1, 1))[3] == 61 + 730);
  CHECK(days_between(make_date(2022, 8, 31), make_date(2022, 7, 1)) == 61);
  CHECK(days_between(make_date(2024, 8, 31), make_date(2022, 7, 1)) == 791);  // no leap day
  std::ifstream log(root + "probe48/run48.log");
  if (!log) { std::printf("probe 48 files missing: skipped\n"); return 77; }
  struct Draw { uint32_t bound; uint64_t site; };
  std::vector<Draw> draws;
  pes::competition::Xorshift128 rng;
  bool in180 = false, want_state = false;
  for (std::string l; std::getline(log, l);) {
    if (!l.empty() && l.back() == 13) l.pop_back();
    if (l.rfind("DAY ", 0) == 0) { in180 = l.find("day=180 ") != std::string::npos; want_state = in180; continue; }
    if (!in180) continue;
    if (want_state && l.rfind("S ", 0) == 0) {
      for (size_t k = 0; k < 4; ++k) rng.s[k] = uint32_t(std::stoul(l.substr(2 + 9 * k, 8), nullptr, 16));
      want_state = false;
    } else if (l.rfind("B ", 0) == 0 && l.size() > 10) {
      const size_t sp = l.find(' ', 2);
      draws.push_back({uint32_t(std::stoull(l.substr(2, sp - 2))), std::stoull(l.substr(sp + 1), nullptr, 16)});
    } else if (l.rfind("N ", 0) == 0) {
      draws.push_back({0, std::stoull(l.substr(2), nullptr, 16)});
    }
  }
  constexpr uint64_t kSite = 0x140F28759;
  size_t i0 = 0, run = 0;
  while (i0 < draws.size() && draws[i0].site != kSite) ++i0;
  while (i0 + run < draws.size() && draws[i0 + run].site == kSite) ++run;
  CHECK(run == 1612 && i0 == 636);
  for (size_t i = 0; i < i0; ++i) rng.next();
  std::vector<int> values;
  {
    auto r = rng;
    for (size_t i = 0; i < run; ++i) values.push_back(int(r.below(3)));
  }

  // Probe 48, 30 June -> 1 July 2022, with the logged draws.
  {
    World A = load(root + "probe48/edit48_5.bin");
    if (A.players.empty()) { std::printf("dump 5 missing: skipped\n"); return 77; }
    const uint32_t today = make_date(2022, 7, 1);
    add_season_awards(A, tab.competitions);  // the best player of a league earns more (Finance_Player_StarTerms)
    const auto due = due_loans(A, today);
    CHECK(return_loans_first(A, today, tab.development.rating) == 406);
    const World B = load(root + "probe48/edit48_6.bin");
    const Stats s = check_pair("probe 48 (1 July 2022)", A, B, tab, today, true, values, rng, due);
    CHECK(s.no_tier == 0 && s.renewed >= 5000);
    CHECK(s.fixed_eq == s.fixed && s.six_range * 100 >= s.six * 99);
    CHECK(s.rng_draws == 1612);
    CHECK(s.wage_eq == s.wage_n);  // all, since the star players' last term (S1d): 5,151 of 5,153 before it
    CHECK(s.free_eq * 100 >= s.free_n * 99);
    CHECK(s.draws >= 1500 && s.draw_eq == s.draws);  // 1,607 of 1,607 with the returns first (1,564 of 1,600 without)
    CHECK(s.ret_n >= 100 && s.ret_eq == s.ret_n);
    CHECK(s.kept_eq * 100 >= s.plan_n * 95);
  }
  // Probes 42 and 47 (summer 2021 and 2022) and the winter step of probe 45: no draws logged, so the six-year rows are range-checked.
  struct Pair { const char* name; const char* a; const char* b; uint32_t today; bool summer; };
  const Pair pairs[] = {{"probe 42 (1 July 2021)", "probe42/edit42_7.bin", "probe42/edit42_8.bin", make_date(2021, 7, 1), true},
                        {"probe 47 (1 July 2022)", "probe47/edit47_11.bin", "probe47/edit47_12.bin", make_date(2022, 7, 1), true},
                        {"probe 45 (1 January 2022)", "probe45/edit45_20.bin", "probe45/edit45_se8.bin", make_date(2022, 1, 1), false}};
  for (const Pair& p : pairs) {
    World A = load(root + p.a);
    if (A.players.empty()) { std::printf("%s: dump missing, skipped\n", p.name); continue; }
    add_season_awards(A, tab.competitions);
    const auto due = due_loans(A, p.today);
    CHECK(return_loans_first(A, p.today, tab.development.rating) >= 400);
    const World B = load(root + p.b);
    const Stats s = check_pair(p.name, A, B, tab, p.today, p.summer, {}, pes::competition::Xorshift128{}, due);
    CHECK(s.no_tier == 0);
    CHECK(s.fixed_eq * 100 >= s.fixed * 99);
    CHECK(s.six_range * 100 >= s.six * 99);
    CHECK(s.wage_eq == s.wage_n);
    CHECK(s.ret_n >= 100 && s.ret_eq + 1 >= s.ret_n);  // probe 42: 104 of 105
    CHECK(s.kept_eq * 100 >= s.plan_n * 95);  // the search-off tiers: 82 to 88 %
  }
  // A club that loses one player and signs another before the renewal (state-duplication fix 3, 2026-11-18): the renewal must walk the squad
  // as it now stands. Before the fix it read the loaded squad refs whenever their count equalled the roster's, so it renewed the player who had
  // left. Probe 48 dump 5 (30 June 2022): club K loses player A, whom the unchanged renewal renews, and signs player B from another club.
  {
    const World A0 = load(root + "probe48/edit48_5.bin");
    if (!A0.players.empty()) {
      const uint32_t today = make_date(2022, 7, 1);
      World base = A0;
      pes::competition::Xorshift128 r0{};
      const auto rep0 = renew_contracts(base, tab, today, true, {}, r0);
      std::map<uint32_t, size_t> club_of;
      for (size_t k = 0; k < A0.teams.size(); ++k) if (is_club_team(A0.teams[k])) for (uint32_t i : A0.teams[k].roster) club_of[i] = k;
      uint32_t a = 0xFFFFFFFFu, b = 0xFFFFFFFFu;
      size_t K = 0;
      for (uint32_t i : rep0.order) {  // A: renewed at a CPU club of at least 20 players
        const auto it = club_of.find(i);
        if (it == club_of.end() || A0.teams[it->second].user || A0.teams[it->second].roster.size() < 20) continue;
        a = i; K = it->second; break;
      }
      for (const auto& [i, k] : club_of) if (k != K && !A0.teams[k].user && A0.teams[k].roster.size() > 20) { b = i; break; }
      CHECK(a != 0xFFFFFFFFu && b != 0xFFFFFFFFu);
      if (a != 0xFFFFFFFFu && b != 0xFFFFFFFFu) {
        World w = A0;
        roster_remove(w, w.teams[club_of[b]], b, tab.development.rating);
        roster_remove(w, w.teams[K], a, tab.development.rating);
        roster_add(w, w.teams[K], b, tab.development.rating);
        CHECK(w.teams[K].roster.size() == A0.teams[K].roster.size());  // the case the old count test could not tell apart
        CHECK(club_plan_tiers(w, tab, K).size() == w.teams[K].roster.size());
        pes::competition::Xorshift128 r1{};
        const auto rep1 = renew_contracts(w, tab, today, true, {}, r1);
        CHECK(std::find(rep1.order.begin(), rep1.order.end(), a) == rep1.order.end());
        std::printf("lose-one-sign-one at club %zu: player %u renewed before %d, after %d\n", K, a, 1,
                    int(std::find(rep1.order.begin(), rep1.order.end(), a) != rep1.order.end()));
      }
    }
  }
  return fails ? 1 : 0;
}
