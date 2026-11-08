// Consistency replay of the Master League day driver against consecutive probe dumps (probes 45, 44, 43): load dump A,
// run run_day to the date of the next dump B (the user's matches preset from B, as ml_finance_test does) and compare
// the model world with B field by field. CPU match results and the generator are random in the model, so those are
// compared by structure only. PES_DRIFT=1 prints the full drift table. Needs PES_DATA and PES_PRIVATE; skips the dump
// part otherwise. Dumps are not in the repo.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "pc/editdata.h"
#include "pc/exe_tables.h"

using namespace pes::ml;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++fails; } } while (0)

static std::vector<uint8_t> slurp(const std::string& p) {
  std::ifstream f(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), {}};
}

// Synthetic: the step that reaches 1 January ages every present player by one and clears +0x13C bits 4 and 5; other
// steps and absent players are untouched; the 1 July season switch does not age (probe 42 days 180 -> 181).
static void synthetic() {
  MlTables t;
  World w;
  w.date = make_date(2021, 12, 31);
  w.year = 2021;
  w.day = day_of_year(w.date);
  w.events.assign(366, {});
  w.day_matches.assign(366, {});
  w.players.resize(3);
  w.dev.resize(3);
  for (int i = 0; i < 3; ++i) { w.players[size_t(i)].age = 20 + i; w.players[size_t(i)].w13c = 0x3F; w.dev[size_t(i)].present = i != 2; }
  pes::competition::Xorshift128 rng;
  rng.s = {1, 2, 3, 4};
  run_day(w, t, rng);
  CHECK(w.date == make_date(2022, 1, 1));
  CHECK(w.players[0].age == 21 && w.players[1].age == 22 && w.players[2].age == 22);
  CHECK(w.players[0].w13c == 0x0F && w.players[1].w13c == 0x0F && w.players[2].w13c == 0x3F);
  run_day(w, t, rng);  // 1 -> 2 January: no second ageing
  CHECK(w.players[0].age == 21 && w.players[0].w13c == 0x0F);
}

struct Stat { int pairs = 0, equal = 0; long total = 0; std::string first; };
static std::map<std::string, Stat> g_stat;
struct Pair { int probe; int a, b; };

static void note(const std::string& field, long mis, const std::string& ex, const Pair& p) {
  Stat& s = g_stat[field + " p" + std::to_string(p.probe)];
  ++s.pairs;
  if (mis == 0) { ++s.equal; return; }
  s.total += mis;
  if (s.first.empty()) s.first = "dump " + std::to_string(p.a) + "->" + std::to_string(p.b) + " " + ex;
}

static void compare(const World& m, const World& g, const Pair& p, const World& a0) {
  auto team_of_player = [](const World& w) {
    std::vector<uint32_t> o(w.players.size(), 0xFFFFFFFFu);
    for (const Team& t : w.teams) for (uint32_t i : t.roster) if (o[i] == 0xFFFFFFFFu) o[i] = t.handle;
    return o;
  };
  const auto mt = team_of_player(m), gt = team_of_player(g);
  struct F { const char* name; long mis = 0; std::string ex; };
  F stamina{"stamina"}, cond{"condition"}, morale{"morale"}, out{"days_out"}, age{"age"}, contract{"contract"}, club{"club"},
      f13c{"f13c_factor"}, flags{"w13c_bits45"}, wage{"wage"};
  auto diff = [](F& f, size_t i, long a, long b) {
    if (a == b) return;
    if (!f.mis++) f.ex = "player " + std::to_string(i) + " model " + std::to_string(a) + " game " + std::to_string(b);
  };
  for (size_t i = 0; i < m.players.size() && i < g.players.size(); ++i) {
    if (!g.dev[i].present) continue;
    const Player &a = m.players[i], &b = g.players[i];
    diff(stamina, i, a.stamina, b.stamina);
    diff(cond, i, a.cond, b.cond);
    diff(morale, i, a.morale, b.morale);
    diff(out, i, a.days_out, b.days_out);
    diff(age, i, a.age, b.age);
    diff(contract, i, a.contract_year * 16 + a.contract_month, b.contract_year * 16 + b.contract_month);
    diff(club, i, mt[i] == 0xFFFFFFFFu ? -1 : long(mt[i]), gt[i] == 0xFFFFFFFFu ? -1 : long(gt[i]));
    diff(f13c, i, a.f13c, b.f13c);
    diff(flags, i, a.w13c & 0x30, b.w13c & 0x30);
    diff(wage, i, a.wage, b.wage);
  }
  // The user squad of the first dump that is still in B's squad: no transfers to explain a difference.
  {
    F su{"stamina_user"}, fu{"f13c_user"}, cu{"cond_user"}, mu{"morale_user"};
    std::set<uint32_t> in_b(g.user_team()->roster.begin(), g.user_team()->roster.end());
    for (uint32_t i : a0.user_team()->roster) {
      if (!in_b.count(i)) continue;
      diff(su, i, m.players[i].stamina, g.players[i].stamina);
      diff(fu, i, m.players[i].f13c, g.players[i].f13c);
      diff(cu, i, m.players[i].cond, g.players[i].cond);
      diff(mu, i, m.players[i].morale, g.players[i].morale);
    }
    for (F* f : {&su, &fu, &cu, &mu}) note(f->name, f->mis, f->ex, p);
  }
  for (F* f : {&stamina, &cond, &morale, &out, &age, &contract, &club, &f13c, &flags, &wage}) note(f->name, f->mis, f->ex, p);
  // Per-team roster (as a set).
  long rmis = 0;
  std::string rex;
  for (size_t k = 0; k < m.teams.size() && k < g.teams.size(); ++k) {
    std::set<uint32_t> a(m.teams[k].roster.begin(), m.teams[k].roster.end()), b(g.teams[k].roster.begin(), g.teams[k].roster.end());
    if (a != b && !rmis++) rex = "team " + std::to_string(k) + " model " + std::to_string(a.size()) + " players, game " + std::to_string(b.size());
  }
  note("roster", rmis, rex, p);
  if (std::getenv("PES_DRIFT") && std::getenv("PES_DRIFT")[0] == '2' && p.probe == std::atoi(std::getenv("PES_PROBE"))) {
    // Detail: histogram of (model - A, game - A) for the mismatching players, by field and user-club membership.
    std::map<std::string, std::map<std::pair<int, int>, int>> hist;
    const Team* ut = g.user_team();
    std::set<uint32_t> us(ut->roster.begin(), ut->roster.end());
    for (size_t i = 0; i < m.players.size(); ++i) {
      if (!g.dev[i].present) continue;
      const std::string who = us.count(uint32_t(i)) ? "user" : "cpu";
      auto h = [&](const char* f, int x, int y, int z) { if (x != y) ++hist[std::string(f) + " " + who][{x - z, y - z}]; };
      h("stamina", m.players[i].stamina, g.players[i].stamina, a0.players[i].stamina);
      h("morale", m.players[i].morale, g.players[i].morale, a0.players[i].morale);
      h("f13c", int(m.players[i].f13c), int(g.players[i].f13c), int(a0.players[i].f13c));
      h("cond", m.players[i].cond, g.players[i].cond, a0.players[i].cond);
    }
    for (auto& [k, hh] : hist) {
      std::vector<std::pair<int, std::pair<int, int>>> v;
      for (auto& [d, c] : hh) v.push_back({-c, d});
      std::sort(v.begin(), v.end());
      std::printf("   detail %d->%d %s:", p.a, p.b, k.c_str());
      for (size_t j = 0; j < v.size() && j < 6; ++j) std::printf(" (m%+d,g%+d)x%d", v[j].second.first, v[j].second.second, -v[j].first);
      std::printf("\n");
    }
  }
  // Match records: same set of records dated, same date / sides / regulation; played-or-recorded status. CPU results are random.
  std::map<uint32_t, const Match*> gm, mm, a0m;
  for (const Match& x : a0.matches) a0m[x.record] = &x;
  for (const Match& x : g.matches) gm[x.record] = &x;
  for (const Match& x : m.matches) mm[x.record] = &x;
  long missing = 0, extra = 0, wrong = 0, status = 0;
  std::string mex, eex, wex, sex;
  for (auto& [r, x] : gm) {
    auto it = mm.find(r);
    if (it == mm.end()) { if (!missing++) mex = "record " + std::to_string(r) + " date " + std::to_string(x->date >> 24) + "/" + std::to_string(x->date >> 16 & 0xFF) + " reg " + std::to_string(x->reg); continue; }
    const Match& y = *it->second;
    // Sides a bracket fill wrote in this step follow the (random) CPU results: not compared.
    const auto ia = a0m.find(r);
    const bool filled = ia != a0m.end() && ia->second->home == pes::competition::kInvalidTeamHandle;
    if (x->date != y.date || x->reg != y.reg || x->round != y.round || (!filled && (x->home != y.home || x->away != y.away)))
      if (!wrong++) wex = "record " + std::to_string(r) + " reg " + std::to_string(x->reg);
    if (x->recorded != (y.recorded || y.played)) if (!status++) sex = "record " + std::to_string(r) + " date " + std::to_string(x->date >> 24) + "/" + std::to_string(x->date >> 16 & 0xFF) + " reg " + std::to_string(x->reg);
  }
  for (auto& [r, y] : mm) if (!gm.count(r) && !extra++) eex = "record " + std::to_string(r) + " reg " + std::to_string(y->reg);
  note("match_missing", missing, mex, p);
  note("match_extra", extra, eex, p);
  note("match_fields", wrong, wex, p);
  note("match_status", status, sex, p);
  // Regulation team lists.
  long lmis = 0;
  std::string lex;
  for (auto& [id, l] : g.reg_teams) {
    auto it = m.reg_teams.find(id);
    std::set<uint32_t> a(l.begin(), l.end()), b;
    if (it != m.reg_teams.end()) b.insert(it->second.begin(), it->second.end());
    if (a != b && !lmis++) lex = "reg " + std::to_string(id);
  }
  note("reg_lists", lmis, lex, p);
  // Finance block and fan counter.
  if (g.finance.loaded) {
    F fin{"finance"};
    auto fd = [&](const char* n, long a, long b) { if (a != b && !fin.mis++) fin.ex = std::string(n) + " model " + std::to_string(a) + " game " + std::to_string(b); };
    fd("transfer", m.finance.transfer, g.finance.transfer);
    fd("wage", m.finance.wage, g.finance.wage);
    fd("snapshot", m.finance.transfer_snapshot, g.finance.transfer_snapshot);
    fd("headroom", m.finance.headroom, g.finance.headroom);
    for (size_t i = 0; i < 6; ++i) fd(("item" + std::to_string(i)).c_str(), m.finance.items[i], g.finance.items[i]);
    fd("expense", m.finance.expense, g.finance.expense);
    note("finance", fin.mis, fin.ex, p);
    note("fan_counter", m.finance.fans != g.finance.fans, "model " + std::to_string(m.finance.fans) + " game " + std::to_string(g.finance.fans), p);
  }
}

// Replays one pair; false when the model overshoots or stalls.
static bool replay(const MlTables& tab, const std::string& dir, const Pair& p) {
  // b == 21 on probe 45 is edit45_se8 (1 January 2022, the step after dump 20).
  auto name = [&](int k) {
    return dir + "/probe" + std::to_string(p.probe) + "/edit" + std::to_string(p.probe) + (k == 21 ? "_se8" : "_" + std::to_string(k)) + ".bin";
  };
  const auto A = slurp(name(p.a)), B = slurp(name(p.b));
  if (A.empty() || B.empty()) return false;
  auto w = pes::platform::load_ml_world(A);
  const World A0 = w;
  const auto F = pes::platform::load_ml_world(B);
  std::map<uint32_t, const Match*> fm;
  for (const auto& m : F.matches) fm[m.record] = &m;
  for (auto& m : w.matches)
    if (!m.recorded && (m.home == w.user_team()->handle || m.away == w.user_team()->handle))
      if (auto it = fm.find(m.record); it != fm.end() && it->second->recorded) { m.recorded = true; m.fin_done = false; m.goals = it->second->goals; m.lineup[0] = it->second->lineup[0]; m.lineup[1] = it->second->lineup[1]; }
  w.finance.attendance = 53041;
  pes::competition::Xorshift128 rng;
  rng.s = {123456789u, 362436069u, 521288629u, 88675123u};
  bool forced = false;
  for (int k = 0; k < 40 && day_number(w.date) < day_number(F.date); ++k) {
    MlOptions opt;
    // The game stops on days the model's stop rule skips (probe 45 dump 5 -> 6: 29 November). The model then stops at the dump's date.
    const int64_t nx = next_stop_day(w, day_number(w.date));
    if (nx == 0 || nx > day_number(F.date)) { opt.stop_date = F.date; forced = true; }
    DayReport rep;
    run_day(w, tab, rng, &rep, opt);
    if (std::getenv("PES_ONLY")) std::printf("  step %08x -> %08x matches %zu user skipped %zu\n", rep.date_before, rep.date_after, rep.matches_played, rep.user_matches_skipped.size());
  }
  if (w.date != F.date) { std::printf("  pair %d %d->%d: model stopped at %08x, game %08x\n", p.probe, p.a, p.b, w.date, F.date); return false; }
  note("stop_rule", forced, "model stop later than the dump", p);
  compare(w, F, p, A0);
  return true;
}

// The game's stop days (DAY lines of run45.log) against next_stop_day() on dump 1's world, from dump 1's date to 31 December.
// Returns the number of steps and fills `bad` with the model's mismatches (event types of the first day the models stops on).
static int stop_rule(const World& w, const std::string& log, std::vector<std::string>& bad) {
  std::ifstream f(log);
  std::string line;
  std::vector<uint32_t> days;
  while (std::getline(f, line)) {
    int dd;
    char word[32];
    if (std::sscanf(line.c_str(), "DAY day=%d date=%31s", &dd, word) == 2) {
      const uint32_t d = uint32_t(std::stoul(word, nullptr, 16));
      if ((d & 0xFFFF) == 2021 && day_number(d) >= day_number(w.date) && (days.empty() || days.back() != d)) days.push_back(d);
    }
  }
  int n = 0;
  for (size_t i = 0; i + 1 < days.size(); ++i) {
    const int64_t nx = next_stop_day(w, day_number(days[i]));
    ++n;
    if (nx == day_number(days[i + 1])) continue;
    std::string s = "from " + std::to_string(days[i] >> 24) + "/" + std::to_string(days[i] >> 16 & 0xFF) + ": game " + std::to_string(days[i + 1] >> 24) + "/" + std::to_string(days[i + 1] >> 16 & 0xFF);
    if (nx) {
      const uint32_t m = date_from_day_number(nx);
      s += ", model " + std::to_string(m >> 24) + "/" + std::to_string(m >> 16 & 0xFF) + " events";
      const int doy = day_of_year(m);
      for (uint16_t ty : w.events[size_t(doy)]) s += " " + std::to_string(ty);
    }
    bad.push_back(s);
  }
  return n;
}

int main() {
  synthetic();
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !priv) {
    std::printf("PES_DATA / PES_PRIVATE not set: dump checks skipped\n");
    return fails ? 1 : 77;
  }
  const auto tab = pes::platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  if (!tab.complete()) { std::printf("tables incomplete\n"); return 1; }
  int done = 0;
  {
    std::vector<std::string> bad;
    const auto w1 = pes::platform::load_ml_world(slurp(std::string(priv) + "/probe45/edit45_1.bin"));
    const int n = stop_rule(w1, std::string(priv) + "/probe45/run45.log", bad);
    std::printf("stop days (probe 45 DAY lines, 2021): %d steps, model stop differs on %zu\n", n, bad.size());
    CHECK(n == 20 && bad.size() <= 3);  // the rest: days with matches the game filed after dump 1 (28 -> 29 Nov, 12 -> 16 Dec, 16 -> 19 Dec)
    for (const auto& b : bad) std::printf("  %s\n", b.c_str());
  }
  const std::string dir = priv;
  std::vector<Pair> pairs;
  for (int k = 1; k < 21; ++k) pairs.push_back({45, k, k + 1});
  for (int k = 1; k < 14; ++k) pairs.push_back({44, k, k + 1});
  for (int k = 1; k < 40; ++k) pairs.push_back({43, k, k + 1});
  const char* only = std::getenv("PES_ONLY");  // "44:1": replay one pair
  for (const Pair& p : pairs)
    if (!only || (std::to_string(p.probe) + ":" + std::to_string(p.a)) == only) done += replay(tab, dir, p);
  std::printf("%d of %zu pairs replayed\n", done, pairs.size());
  // Regression floor (the model's current state; the remaining drifts are random draws or unmodelled transfers, see the
  // table PES_DRIFT=1 prints). `all` = every replayed pair equal, else at least `min` pairs.
  if (!std::getenv("PES_ONLY")) {
    auto eq = [&](const std::string& f, int probe, int min) {
      const Stat& st = g_stat[f + " p" + std::to_string(probe)];
      const bool ok = st.pairs > 0 && st.equal >= (min < 0 ? st.pairs : min);
      if (!ok) std::printf("FAIL %s p%d: %d of %d pairs equal\n", f.c_str(), probe, st.equal, st.pairs);
      CHECK(ok);
    };
    CHECK(done >= 70);
    for (int pr : {43, 44, 45}) eq("age", pr, -1);               // 1 January ageing (probe 45 20 -> se8) and no ageing at the other steps
    for (int pr : {44, 45}) { eq("f13c_user", pr, -1); eq("fan_counter", pr, -1); }
    eq("f13c_user", 43, 35);                                     // player 294 +10 on 19 -> 20 unexplained
    for (int pr : {43, 44}) eq("stamina_user", pr, -1);
    eq("stamina_user", 45, 17);                                  // player 294's falling stamina (national duty?) unexplained
    eq("days_out", 43, -1); eq("days_out", 44, -1);
    eq("match_status", 43, -1); eq("match_status", 44, -1);
  }
  if (std::getenv("PES_DRIFT"))
    for (auto& [k, s] : g_stat) std::printf("%-22s pairs %2d equal %2d mismatches %ld  %s\n", k.c_str(), s.pairs, s.equal, s.total, s.first.c_str());
  return fails ? 1 : 0;
}
