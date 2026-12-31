// Consistency replay of the Master League day driver against consecutive probe dumps (probes 45, 44, 43): load dump A,
// run run_day to the date of the next dump B (the user's matches preset from B, as ml_finance_test does) and compare
// the model world with B field by field. CPU match results and the generator are random in the model, so those are
// compared by structure only. PES_DRIFT=1 prints the full drift table. Needs PES_DATA and PES_PRIVATE; skips the dump
// part otherwise. Dumps are not in the repo.
#include "pc/pe_read.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <map>
#include <optional>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "pc/editdata.h"
#include "pc/exe_tables.h"
#include "ml/calendar.h"
#include "ml/match_exchange.h"
#include "ml/played_match.h"
#include "ml/season_build.h"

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
  w.calendar.assign(365, CalendarRow{});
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

static bool g_wc_exact = false;  // the pair being replayed has the World Cup draw's generator state set
static long g_morale_changed[2];  // user-squad players whose morale moved over the replayed pairs: model, game
struct Stat { int pairs = 0, equal = 0; long total = 0; std::string first; };
static std::map<std::string, Stat> g_stat;
struct Pair { int probe; int a, b; bool narrow = false; };  // narrow: only the event outputs named in replay() are checked

// "played" as the argument: the manager's matches go in as reports of a match (MlOptions::play_match, ml/played_match.h) instead of being marked as recorded.
static bool g_played = false;
static int g_reports = 0, g_no_result = 0;
static int g_marked = 0;  // his matches marked as recorded, the other way
static void note(const std::string& field, long mis, const std::string& ex, const Pair& p) {
  Stat& s = g_stat[field + " p" + std::to_string(p.probe)];
  ++s.pairs;
  if (mis == 0) { ++s.equal; return; }
  if (std::getenv("PES_PAIRS") && p.probe == std::atoi(std::getenv("PES_PAIRS"))) std::printf("    pair %d->%d %s: %ld %s\n", p.a, p.b, field.c_str(), mis, ex.c_str());
  s.total += mis;
  if (s.first.empty()) s.first = "dump " + std::to_string(p.a) + "->" + std::to_string(p.b) + " " + ex;
}

static void compare_switch(const World& m, const World& g, const World& a0, const SwitchReport& sw, const Pair& p);
static void check_build(const World& m, const World& g, const World& a0, const SeasonBuildReport& br, const CompetitionTables& tab, const Pair& p);
static SeasonBuildReport g_build;
static const MlTables* g_tab = nullptr;

// SetEntrants lists (log lines "SE reg <id> n <count>" followed by the list dwords) of the step that starts on DAY `day`; the last list of a reg wins.
static std::map<int, std::vector<uint32_t>> read_se_lists(const std::string& log, int day) {
  std::ifstream f(log);
  std::map<int, std::vector<uint32_t>> out;
  bool in_day = false, in_list = false;
  int reg = 0;
  size_t want = 0;
  for (std::string l; std::getline(f, l);) {
    int d;
    if (std::sscanf(l.c_str(), "DAY day=%d ", &d) == 1) { in_day = d == day; in_list = false; continue; }
    if (!in_day) continue;
    unsigned n;
    if (std::sscanf(l.c_str(), "SE reg %d n %u", &reg, &n) == 2) { out[reg].clear(); want = n; in_list = true; continue; }
    if (in_list && out[reg].size() < want && l.size() > 18 && l[8] == '`') {  // "00000000`5d688360  0019000c 001dc01b ..."
      std::istringstream is(l.substr(l.find("  ") + 2));
      for (std::string w; is >> w && out[reg].size() < want;) out[reg].push_back(uint32_t(std::stoul(w, nullptr, 16)));
      continue;
    }
    in_list = false;
  }
  return out;
}

// The two Below(21) draws of the 1 July finance reset (sites 0x14133D717 and 0x14133D778, inline in Finance_AccrueStepIncome) replayed from the
// generator state logged at the start of probe 48's day-180 step (the log lists bound and site of every draw; draws consume one step each).
static std::optional<std::array<int, 2>> logged_finance_draws(const std::string& log) {
  std::ifstream f(log);
  if (!f) return std::nullopt;
  pes::competition::Xorshift128 r;
  bool in = false, want = false;
  std::vector<std::pair<uint32_t, uint64_t>> d;
  for (std::string l; std::getline(f, l);) {
    if (!l.empty() && l.back() == 13) l.pop_back();
    if (l.rfind("DAY ", 0) == 0) { in = l.find("day=180 ") != std::string::npos; want = in; continue; }
    if (!in) continue;
    if (want && l.rfind("S ", 0) == 0) { for (size_t k = 0; k < 4; ++k) r.s[k] = uint32_t(std::stoul(l.substr(2 + 9 * k, 8), nullptr, 16)); want = false; }
    else if (l.rfind("B ", 0) == 0 && l.size() > 10) { const size_t sp = l.find(' ', 2); d.push_back({uint32_t(std::stoull(l.substr(2, sp - 2))), std::stoull(l.substr(sp + 1), nullptr, 16)}); }
    else if (l.rfind("N ", 0) == 0) d.push_back({0, std::stoull(l.substr(2), nullptr, 16)});
  }
  std::array<int, 2> out{-1, -1};
  for (const auto& [bound, site] : d) {
    const uint32_t v = r.below(bound ? bound : 1);
    if (site == 0x14133D717) out[0] = int(v);
    if (site == 0x14133D778) out[1] = int(v);
  }
  if (out[0] < 0 || out[1] < 0) return std::nullopt;
  return out;
}

// The team ratings the build's cup sort saw: the squads after the step's transfers (the game's, dump after) with the records the end-of-step block
// replaces still on their old club, the ratings of the dump before the step (the development comes after the build); players flagged to retire
// do not count (season_team_keys). The model's own transfers differ from the game's, and the sort is sensitive to them.
static std::map<uint32_t, int> build_time_keys(const World& A0, const World& F, const DevelopmentTables& tab) {
  World X = A0;
  std::vector<char> replaced(A0.players.size(), 0);
  for (size_t i = 0; i < A0.players.size() && i < F.players.size(); ++i) replaced[i] = F.players[i].age == 16 && A0.players[i].age >= 20;
  for (size_t ti = 0; ti < X.teams.size(); ++ti) {
    std::vector<uint32_t> r;
    for (uint32_t idx : F.teams[ti].roster) if (idx < replaced.size() && !replaced[idx]) r.push_back(idx);
    for (uint32_t idx : A0.teams[ti].roster) if (idx < replaced.size() && replaced[idx]) r.push_back(idx);
    X.teams[ti].roster = r;
  }
  return season_team_keys(X, tab);
}

// The generator state before draw number `index` (0-based) of probe 48's day-180 step: the logged start state advanced one step per logged draw.
static std::optional<std::array<uint32_t, 4>> logged_state_at(const std::string& log, size_t index) {
  std::ifstream f(log);
  if (!f) return std::nullopt;
  pes::competition::Xorshift128 r;
  bool in = false, want = false, have = false;
  size_t n = 0;
  for (std::string l; std::getline(f, l);) {
    if (l.rfind("DAY ", 0) == 0) { in = l.find("day=180 ") != std::string::npos; want = in; continue; }
    if (!in) continue;
    if (want && l.rfind("S ", 0) == 0) { for (size_t k = 0; k < 4; ++k) r.s[k] = uint32_t(std::stoul(l.substr(2 + 9 * k, 8), nullptr, 16)); want = false; have = true; }
    else if (have && ((l.rfind("B ", 0) == 0 && l.size() > 10) || l.rfind("N ", 0) == 0)) {
      if (n == index) return r.s;
      r.next();
      ++n;
    }
  }
  return std::nullopt;
}

// PES_DEVFIT: counts of the switch's ability moves (+1 / -1) by band, per probe, to refit src/game/team/development.cpp.
struct DevCount { long n[2][17][25] = {}, up[2][17][25] = {}, dn[2][17][25] = {}; };
static std::map<int, DevCount> g_devfit;
static std::string g_exe, g_dir;
struct RenCount { long n[2][3][2][4] = {}, r[2][3][2][4] = {}, ext[2][3][2][5] = {}; };  // as kRenewPct / kRenewExt in ml_day.cpp
static std::map<int, RenCount> g_renfit;

// The 1 January step: the flagged leavers are a rule (set equal), renewals, new flags and moves are draws (counts within 10 %).
static void compare_winter(const World& m, const World& g, const World& a0, const Pair& p) {
  auto club = [](const World& w) {
    std::vector<int> o(w.players.size(), -1);
    for (size_t k = 0; k < w.teams.size(); ++k)
      if (w.teams[k].kind != 0 && !w.teams[k].non_club) for (uint32_t i : w.teams[k].roster) if (o[i] < 0) o[i] = int(k);
    return o;
  };
  const auto ca = club(a0), cm = club(m), cg = club(g);
  std::set<uint32_t> lm, lg;
  long rm = 0, rg = 0, fm = 0, fg = 0, mm = 0, mg = 0;
  for (size_t i = 0; i < a0.players.size(); ++i) {
    if (!g.dev[i].present || ca[i] < 0 || a0.teams[size_t(ca[i])].user) continue;
    const Player &a = a0.players[i], &x = m.players[i], &y = g.players[i];
    if (a.w13c >> 26 & 1) { if (cm[i] < 0) lm.insert(uint32_t(i)); if (cg[i] < 0) lg.insert(uint32_t(i)); continue; }
    rm += x.contract_year > a.contract_year && cm[i] == ca[i];
    rg += y.contract_year > a.contract_year && cg[i] == ca[i];
    fm += (x.w13c >> 26 & 1) != 0;
    fg += (y.w13c >> 26 & 1) != 0;
    mm += cm[i] >= 0 && cm[i] != ca[i];
    mg += cg[i] >= 0 && cg[i] != ca[i];
  }
  auto near = [](long a, long b) { return std::labs(a - b) * 10 <= b; };
  note("winter_leave_set", long(lm != lg), "model " + std::to_string(lm.size()) + " game " + std::to_string(lg.size()), p);
  // The renewal rule is the game's (ml/renewal.cpp) but the club tier it reads comes from a plan the game caches between squad changes;
  // rebuilt from the current squad it renews about 8 to 12 % too many players (renewal_test prints the figures), so this count gets 15 %.
  note("winter_renewals_count", std::labs(rm - rg) * 100 > rg * 15, "model " + std::to_string(rm) + " game " + std::to_string(rg), p);
  note("winter_newflags_count", !near(fm, fg), "model " + std::to_string(fm) + " game " + std::to_string(fg), p);
  note("winter_moves_count", !near(mm, mg), "model " + std::to_string(mm) + " game " + std::to_string(mg), p);
  std::printf("  winter %d->%d: leavers model %zu game %zu, renewed model %ld game %ld, new flags model %ld game %ld, moves model %ld game %ld\n",
              p.a, p.b, lm.size(), lg.size(), rm, rg, fm, fg, mm, mg);
}
// Probe 47's 1 July build against the stored lists (SE log lines of the step that holds it) and the final tables of the season before.
static void check_p47_lists(const World& g, const World& a0, const Pair& p) {
  const auto se = read_se_lists("" + g_dir + "/probe47/run47.log", 180);
  long se_equal = 0, se_total = 0;
  for (const auto& [id, l] : se) {
    const auto it = g.reg_teams.find(id);
    if (it == g.reg_teams.end()) continue;
    ++se_total;
    se_equal += it->second == l;
    if (it->second != l && std::getenv("PES_SWDIFF")) std::printf("  se mismatch reg %d: log %zu dump %zu%s\n", id, l.size(), it->second.size(), std::set<uint32_t>(l.begin(), l.end()) == std::set<uint32_t>(it->second.begin(), it->second.end()) ? " same set" : "");
  }
  note("se_lists_equal_dump", se_total - se_equal, "SE lists of day 180 against the dump after the switch", p);
  // Leagues that neither promote nor relegate: the stored list is the final table in order.
  long bad = 0, n = 0;
  for (int id : {21, 22, 30, 50, 116, 117}) {
    const auto it = g.reg_teams.find(id);
    if (it == g.reg_teams.end()) continue;
    std::vector<uint32_t> tab;
    for (const auto& r : reg_table(a0, id)) tab.push_back(r.team);
    ++n;
    bad += tab != it->second;
  }
  note("list_rule_table_order", bad || !n, "leagues 21 22 30 50 116 117: stored list = final table", p);
  // Reg 17 (the user's league, shuffled) and reg 79 below it: the 3 clubs that left reg 17 come first, worst first, then the stayers of reg 79 in table order.
  const auto g17 = g.reg_teams.find(17), g79 = g.reg_teams.find(79);
  if (g17 != g.reg_teams.end() && g79 != g.reg_teams.end() && a0.reg_teams.count(17)) {
    const auto t17 = reg_table(a0, 17), t79 = reg_table(a0, 79);
    std::set<uint32_t> old17(a0.reg_teams.at(17).begin(), a0.reg_teams.at(17).end()), up;
    for (uint32_t h : g17->second) if (!old17.count(h)) up.insert(h);
    std::vector<uint32_t> want;
    for (size_t i = t17.size(); want.size() < up.size() && i-- > 0;) want.push_back(t17[i].team);
    for (const auto& r : t79) if (!up.count(r.team)) want.push_back(r.team);
    note("list_rule_17_79", want != g79->second || up.size() != 3, "reg 79 = 3 relegated from 17 worst first + stayers in table order", p);
  }
  // Reg 19 (and 18, 20): the stayers worst first, then the clubs that came up.
  for (int id : {18, 19}) {
    const auto it = g.reg_teams.find(id);
    if (it == g.reg_teams.end()) continue;
    const auto tab = reg_table(a0, id);
    std::vector<uint32_t> want;
    for (size_t i = tab.size() - 3; i-- > 0;) want.push_back(tab[i].team);
    note("list_rule_stayers_reversed_" + std::to_string(id), !std::equal(want.begin(), want.end(), it->second.begin()), "top 17 of the table worst first", p);
  }
}

static void compare(const World& m, const World& g, const Pair& p, const World& a0, const SwitchReport* sw = nullptr) {
  auto team_of_player = [](const World& w) {
    std::vector<uint32_t> o(w.players.size(), 0xFFFFFFFFu);
    for (const Team& t : w.teams) for (uint32_t i : t.roster) if (o[i] == 0xFFFFFFFFu) o[i] = t.handle;
    return o;
  };
  const auto mt = team_of_player(m), gt = team_of_player(g), at0 = team_of_player(a0);
  if (std::getenv("PES_FLAGCOUNT")) {
    long fa = 0, fg = 0, fb = 0;
    for (size_t i = 0; i < a0.players.size(); ++i) {
      if (!g.dev[i].present) continue;
      const bool ca = mt[i] != 0xFFFFFFFFu;
      fa += ca && a0.players[i].contract_month == 1 && (a0.players[i].w13c >> 26 & 1);
      fg += ca && g.players[i].contract_month == 1 && (g.players[i].w13c >> 26 & 1);
      fb += ca && a0.players[i].contract_month == 8 && (a0.players[i].w13c >> 26 & 1);
    }
    std::printf("  flagcount %d->%d: month-1 flagged A %ld B %ld; month-8 flagged A %ld\n", p.a, p.b, fa, fg, fb);
  }
  if (std::getenv("PES_MOVEBITS")) {
    const auto at = team_of_player(a0);
    long mv = 0, set = 0, other = 0, still = 0, nm = 0, nset = 0;
    for (size_t i = 0; i < a0.players.size(); ++i) {
      if (!g.dev[i].present) continue;
      const bool moved = at[i] != 0xFFFFFFFFu && gt[i] != 0xFFFFFFFFu && at[i] != gt[i];
      if (moved) { ++mv; set += (g.players[i].w13c & 0x30) == 0x30; other += (g.players[i].w13c & 0x30) != 0 && (g.players[i].w13c & 0x30) != 0x30; still += (a0.players[i].w13c & 0x30) != 0; }
      else { ++nm; nset += (g.players[i].w13c & 0x30) != 0 && (a0.players[i].w13c & 0x30) == 0; }
    }
    std::printf("  movebits p%d %d->%d: moved club-to-club %ld, bits45 == 3 after %ld (other %ld, already set before %ld); not moved but newly set %ld of %ld\n", p.probe, p.a, p.b, mv, set, other, still, nset, nm);
  }
  if (std::getenv("PES_SWDIFF") && p.probe == 47 && p.a == 11) {
    std::map<uint32_t, const Match*> am, gm2;
    for (const Match& x : a0.matches) am[x.record] = &x;
    for (const Match& x : g.matches) gm2[x.record] = &x;
    struct Cnt { int freed = 0, created = 0, same = 0, changed = 0, a_rec = 0; };
    std::map<int, Cnt> by;
    for (auto& [r, x] : am) { auto& c = by[x->reg]; ++c.a_rec; if (!gm2.count(r)) ++c.freed; else if (gm2[r]->reg == x->reg && gm2[r]->date == x->date && gm2[r]->home == x->home && gm2[r]->away == x->away) ++c.same; else ++c.changed; }
    for (auto& [r, x] : gm2) if (!am.count(r)) ++by[x->reg].created;
    std::map<int, Cnt> byg;
    for (auto& [r, x] : gm2) ++byg[x->reg].a_rec;
    for (auto& [reg, c] : by) if (c.freed || c.changed) { const auto it = a0.reg_words.find(reg); std::printf("  swclass reg %d %s: type %d kind %d w76 %d teams_in_g_list %zu mode %u period %u\n", reg, c.freed ? "FREED" : "REFILED", it == a0.reg_words.end() ? -1 : it->second.type, it == a0.reg_words.end() ? -1 : it->second.kind, it == a0.reg_words.end() ? -1 : it->second.w76, g.reg_teams.count(reg) ? g.reg_teams.at(reg).size() : size_t(0), it == a0.reg_words.end() ? 0u : it->second.w300 >> 29, it == a0.reg_words.end() ? 0u : it->second.w308 >> 23 & 0x3F); }
    for (auto& [reg, c] : by) std::printf("  swdiff reg %d (base %d): A %d freed %d same %d changed-in-slot %d created-new-slot %d | G %d\n", reg, reg & 0x3FF, c.a_rec, c.freed, c.same, c.changed, c.created, byg[reg].a_rec);
    for (auto& [reg, c] : byg) if (!by.count(reg)) std::printf("  swdiff reg %d (base %d): not in A, G %d records\n", reg, reg & 0x3FF, c.a_rec);
    long lchg = 0, lsame = 0, lnew = 0;
    for (auto& [id, l] : g.reg_teams) { auto it = a0.reg_teams.find(id); if (it == a0.reg_teams.end()) { ++lnew; std::printf("  swlist reg %d new (%zu)\n", id, l.size()); } else if (it->second != l) { ++lchg; std::printf("  swlist reg %d changed (%zu -> %zu)%s\n", id, it->second.size(), l.size(), std::set<uint32_t>(it->second.begin(), it->second.end()) == std::set<uint32_t>(l.begin(), l.end()) ? " same set, other order" : ""); } else ++lsame; }
    for (auto& [id, l] : a0.reg_teams) if (!g.reg_teams.count(id)) std::printf("  swlist reg %d dropped (%zu)\n", id, l.size());
    std::printf("  swlist: changed %ld same %ld new %ld\n", lchg, lsame, lnew);
    for (auto& [id, l] : g.reg_teams) {
      const auto ia = a0.reg_teams.find(id);
      if (ia == a0.reg_teams.end() || id >= 1024) continue;
      std::vector<uint32_t> tab, rev;
      for (const auto& r : reg_table(a0, id)) tab.push_back(r.team);
      rev.assign(tab.rbegin(), tab.rend());
      const bool sameset = std::set<uint32_t>(ia->second.begin(), ia->second.end()) == std::set<uint32_t>(l.begin(), l.end());
      // overlap with the table order: longest common prefix with table / reversed table / prefix of the table's stayers
      size_t pre = 0, prer = 0;
      while (pre < tab.size() && pre < l.size() && tab[pre] == l[pre]) ++pre;
      while (prer < rev.size() && prer < l.size() && rev[prer] == l[prer]) ++prer;
      std::printf("  swrule reg %d n %zu table %zu: same set %d, G==A list %d, G==table %d, G==reversed table %d (prefix %zu / %zu)\n", id, l.size(), tab.size(), int(sameset), int(ia->second == l), int(tab == l), int(rev == l), pre, prer);
    }
    {
      // Regulations touched by the switch (records freed or refiled in their slots, or the list changed) against the season events' include keys.
      std::set<int> touched, rec_touched;
      for (auto& [reg, c] : by) if (c.freed || c.changed) { touched.insert(reg); rec_touched.insert(reg); }
      for (auto& [id, l] : g.reg_teams) { auto it = a0.reg_teams.find(id); if (it == a0.reg_teams.end() || it->second != l) touched.insert(id); }
      for (auto& [id, l] : a0.reg_teams) if (!g.reg_teams.count(id)) touched.insert(id);
      const std::string ev = pe_read(g_exe, 0x14298CA30, 15 * 20), inc = pe_read(g_exe, 0x14298CB60, 246 * 20);
      if (ev.size() == 300 && inc.size() == 246 * 20) {
        for (size_t i = 0; i < 15; ++i) {
          const uint32_t key = pe_u32(ev, i * 20);
          int n = 0, in_touched = 0, in_rec = 0;
          std::string miss;
          for (size_t j = 0; j < 246; ++j) if (pe_u32(inc, j * 20 + 16) == key) { const int reg = int(uint16_t(pe_u32(inc, j * 20))); ++n; in_touched += touched.count(reg); in_rec += rec_touched.count(reg); if (!touched.count(reg)) miss += " " + std::to_string(reg); else if (key == 14 || key == 5 || key == 3) miss += " [touched " + std::to_string(reg) + "]"; }
          std::printf("  swevent key %u league %d year %d league2 %d year2 %d: %d regs, %d touched (%d with records changed); untouched:%s\n", key, int(pe_u32(ev, i * 20 + 4)), int(pe_u32(ev, i * 20 + 8)), int(pe_u32(ev, i * 20 + 12)), int(pe_u32(ev, i * 20 + 16)), n, in_touched, in_rec, miss.c_str());
        }
        std::string extra;
        std::set<int> inc_regs;
        for (size_t j = 0; j < 246; ++j) inc_regs.insert(int(uint16_t(pe_u32(inc, j * 20))));
        for (int r : touched) if (r < 1024 && !inc_regs.count(r)) extra += " " + std::to_string(r);
        std::printf("  swevent touched but in no include entry:%s\n", extra.c_str());
      }
    }
    for (int id : {17, 18, 19, 20, 21, 79, 29, 5}) {
      const auto ia = a0.reg_teams.find(id), ig = g.reg_teams.find(id);
      if (ia == a0.reg_teams.end() || ig == g.reg_teams.end()) continue;
      std::printf("  swlist %d  A list:", id);
      for (uint32_t h : ia->second) std::printf(" %u", h >> 14);
      std::printf("\n  swlist %d  A table:", id);
      for (const auto& r : reg_table(a0, id)) std::printf(" %u", r.team >> 14);
      std::printf("\n  swlist %d  G list:", id);
      for (uint32_t h : ig->second) std::printf(" %u", h >> 14);
      std::printf("\n");
    }
  }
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
    // Bits 4 and 5 are set on a mover (summer deals); who moves is random, so movers of either world are not compared here: see mover_bits45.
    const bool moved = (mt[i] != at0[i] && at0[i] != 0xFFFFFFFFu) || (gt[i] != at0[i] && at0[i] != 0xFFFFFFFFu);
    if (!moved) diff(flags, i, a.w13c & 0x30, b.w13c & 0x30);
    diff(wage, i, a.wage, b.wage);
  }
  // The user squad of the first dump that is still in B's squad: no transfers to explain a difference.
  {
    F su{"stamina_user"}, fu{"f13c_user"}, cu{"cond_user"}, mu{"morale_user"}, me{"meter_user"};
    std::set<uint32_t> in_b(g.user_team()->roster.begin(), g.user_team()->roster.end());
    for (uint32_t i : a0.user_team()->roster) {
      if (!in_b.count(i)) continue;
      diff(su, i, m.players[i].stamina, g.players[i].stamina);
      diff(fu, i, m.players[i].f13c, g.players[i].f13c);
      diff(cu, i, m.players[i].cond, g.players[i].cond);
      diff(mu, i, m.players[i].morale, g.players[i].morale);
      const int *mm = m.squad_meter.find(i), *gm = g.squad_meter.find(i);
      diff(me, i, mm ? *mm : -1, gm ? *gm : -1);
    }
    for (F* f : {&su, &fu, &cu, &mu, &me}) note(f->name, f->mis, f->ex, p);
    // Morale after the user's match: the per-player rolls are draws, so compare what the rule decides: players off by more than 1
    // (a missing squad bonus after a final win shows here), and the count of changed players over the pairs (rates).
    long gt1 = 0, chm = 0, chg = 0;
    for (uint32_t i : a0.user_team()->roster) {
      if (!in_b.count(i)) continue;
      gt1 += std::labs(long(m.players[i].morale) - g.players[i].morale) > 1;
      chm += m.players[i].morale != a0.players[i].morale;
      chg += g.players[i].morale != a0.players[i].morale;
    }
    note("morale_user_gt1", gt1, "model against game by more than 1", p);
    g_morale_changed[0] += chm;
    g_morale_changed[1] += chg;
  }
  for (F* f : {&stamina, &cond, &morale, &out, &age, &contract, &club, &f13c, &flags, &wage}) note(f->name, f->mis, f->ex, p);
  if (!sw && !p.narrow && !(p.probe == 45 && p.a == 20)) {  // summer deals set +0x13C bits 4 and 5 on the mover (the 1 January moves do not)
    long movers = 0, marked = 0;
    for (size_t i = 0; i < m.players.size(); ++i)
      if (g.dev[i].present && at0[i] != 0xFFFFFFFFu && mt[i] != 0xFFFFFFFFu && mt[i] != at0[i]) { ++movers; marked += (m.players[i].w13c & 0x30) == 0x30; }
    note("mover_bits45", movers - marked, "model movers without bits 4 and 5", p);
  }
  if (sw) compare_switch(m, g, a0, *sw, p);
  if (sw && g_tab) check_build(m, g, a0, g_build, (*g_tab).competitions, p);
  if (p.probe == 47 && p.a == 11) check_p47_lists(g, a0, p);
  if (p.probe == 45 && p.a == 20) compare_winter(m, g, a0, p);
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
  if (std::getenv("PES_REG35") && p.probe == 47 && p.a == 20) {
    std::printf("  reg 35 list (game):");
    if (g.reg_teams.count(35)) for (uint32_t h : g.reg_teams.at(35)) std::printf(" %u", h >> 14);
    std::printf("\n  reg 35 list (model):");
    if (m.reg_teams.count(35)) for (uint32_t h : m.reg_teams.at(35)) std::printf(" %u", h >> 14);
    std::printf("\n  A list:");
    if (a0.reg_teams.count(35)) for (uint32_t h : a0.reg_teams.at(35)) std::printf(" %u", h >> 14);
    std::printf("\n");
    for (int k = 1; k <= 8; ++k) {
      std::printf("  group %d table (A):", k);
      for (const auto& r : reg_table(a0, (k << 10) | 34)) std::printf(" %u(%d)", r.team >> 14, r.points);
      std::printf("\n");
    }
    if (g.reg_teams.count(35)) {
      std::printf("  reg 35 slots as (group, place) from the dump after the groups:");
      for (uint32_t h : g.reg_teams.at(35))
        for (int k = 1; k <= 8; ++k) {
          const auto tb = reg_table(g, (k << 10) | 34);
          for (size_t pl = 0; pl < tb.size(); ++pl) if (tb[pl].team == h) std::printf(" (%d,%zu)", k, pl + 1);
        }
      std::printf("\n");
    }
    for (const Match& x : g.matches) if (x.reg == 35 || x.reg == 1059 || (x.reg & 0x3FF) == 35) std::printf("   rec %u reg %d round %d date %08x %u-%u\n", x.record, x.reg, x.round, x.date, x.home >> 14, x.away >> 14);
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
    // The World Cup groups (children of reg 34, filed on 5 August) follow a random draw: only their structure is compared below.
    // Reg 106's refiled fixtures (27 December) are compared in full: pick_reg106 gives the game's four clubs.
    const bool wc_new = (ia == a0m.end() && x->reg >= 1024 && (x->reg & 0x3FF) == 34);
    // Reg 35 (the World Cup knockout): its first-round sides follow the group results the model plays at random.
    const bool ko35 = ia == a0m.end() && x->reg == 35;
    const bool filled = wc_new || ko35 || (ia != a0m.end() && ia->second->home == pes::competition::kInvalidTeamHandle);
    if (x->date != y.date || x->reg != y.reg || x->round != y.round || (!filled && (x->home != y.home || x->away != y.away)))
      if (!wrong++) wex = "record " + std::to_string(r) + " reg " + std::to_string(x->reg);
    if (x->recorded != (y.recorded || y.played)) if (!status++) sex = "record " + std::to_string(r) + " date " + std::to_string(x->date >> 24) + "/" + std::to_string(x->date >> 16 & 0xFF) + " reg " + std::to_string(x->reg);
  }
  for (auto& [r, y] : mm) {
    if (gm.count(r)) continue;
    // edit45_se8 is a snapshot in the middle of FillEntrantLists (8th SetEntrants call; se9 and se15 are later ones): the 2022
    // records of regs 8, 9 and 15 that the step files afterwards do not exist in it yet.
    if (p.probe == 45 && p.a == 20 && (y->date & 0xFFFF) >= 2022 && ((y->reg & 0x3FF) == 8 || (y->reg & 0x3FF) == 9 || (y->reg & 0x3FF) == 15)) continue;
    // The year build (run_year_build) files the other calendar-year regulations in the same step, after the 8th SetEntrants call of the snapshot: ml_year_build
    // checks those records against the dump of 21 February 2022.
    if (p.probe == 45 && p.a == 20 && g_tab && std::find(g_tab->competitions.year_turn_regs.begin(), g_tab->competitions.year_turn_regs.end(), y->reg) != g_tab->competitions.year_turn_regs.end() && (y->date & 0xFFFF) >= 2022) continue;
    if (!extra++) eex = "record " + std::to_string(r) + " reg " + std::to_string(y->reg);
  }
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
    if ((id >= 1024 && (id & 0x3FF) == 34) && a.size() == 4 && b.size() == 4) continue;  // drawn groups: see wc_pattern
    if (id == 35 && a.size() == 16 && b.size() == 16) continue;  // the qualifiers follow the random group results; the slot rule is checked below
    if (a != b && !lmis++) lex = "reg " + std::to_string(id);
  }
  note("reg_lists", lmis, lex, p);
  if (p.probe == 45 && p.a == 20) {
    // The 1 January refill of the calendar-year leagues 29 and 163 (stored lists of the game, in order).
    long bad = 0;
    for (int id : {29, 163}) {
      const auto gl = g.reg_teams.find(id), ml = m.reg_teams.find(id);
      bad += gl == g.reg_teams.end() || ml == m.reg_teams.end() || gl->second != ml->second;
    }
    note("reg_lists_29_163", bad, "order differs", p);
  }
  // World Cup knockout filed in this step (probe 47, 9 -> 10 July 2022): the game's list is the group places in the fixed slot order.
  if (g.reg_teams.count(35) && !a0.reg_teams.count(35)) {
    static constexpr int kSlot[16][2] = {{1, 1}, {2, 2}, {3, 1}, {4, 2}, {5, 1}, {6, 2}, {7, 1}, {8, 2}, {2, 1}, {1, 2}, {4, 1}, {3, 2}, {6, 1}, {5, 2}, {8, 1}, {7, 2}};
    long bad = g.reg_teams.at(35).size() != 16;
    for (size_t i = 0; !bad && i < 16; ++i) {
      const auto tb = reg_table(g, (kSlot[i][0] << 10) | 34);
      bad += tb.size() < 4 || tb[size_t(kSlot[i][1] - 1)].team != g.reg_teams.at(35)[i];
    }
    note("wc_ko_slots", bad, "reg 35 list is not the group places in slot order", p);
  }
  // World Cup groups filed in this step: the model's 4-club groups, and the game's records follow the league pattern of the
  // game's own group lists (sides and rounds), whatever the draw.
  {
    long bad = 0, n = 0;
    std::string wex;
    static constexpr int kPattern[3][2][2] = {{{0, 1}, {2, 3}}, {{0, 2}, {3, 1}}, {{3, 0}, {1, 2}}};  // measured on probe 43 dump 4
    for (auto& [id, l] : g.reg_teams) {
      if (id < 1024 || (id & 0x3FF) != 34 || l.size() != 4 || a0.reg_teams.count(id)) continue;
      std::vector<std::pair<uint32_t, uint32_t>> want, have;
      for (const auto& rd : kPattern) for (const auto& pr : rd) want.push_back({l[size_t(pr[0])], l[size_t(pr[1])]});
      for (const Match& x : g.matches) if (x.reg == id) have.push_back({x.home, x.away});
      ++n;
      if (want != have && !bad++) {
        wex = "group " + std::to_string(id);
        if (std::getenv("PES_WC")) {
          for (auto& q : want) std::printf(" want %u-%u", q.first >> 14 & 0xFF, q.second >> 14 & 0xFF);
          for (auto& q : have) std::printf(" have %u-%u", q.first >> 14 & 0xFF, q.second >> 14 & 0xFF);
          std::printf("\n");
        }
      }
      const auto mi = m.reg_teams.find(id);
      bad += mi == m.reg_teams.end() || mi->second.size() != 4;
    }
    // Reg 106 refiled in this step: the league pattern of the game's own new list.
    if (const auto l = g.reg_teams.find(106); l != g.reg_teams.end() && l->second.size() == 4 && a0.reg_teams.count(106) && a0.reg_teams.at(106) != l->second) {
      std::vector<std::pair<uint32_t, uint32_t>> want, have;
      for (const auto& lm : pes::competition::league_matches(pes::competition::league_round_table(4, g.reg_words.at(106).w308 >> 29, false), l->second)) want.push_back({lm.slot14, lm.slot18});
      for (const Match& x : g.matches) if (x.reg == 106) have.push_back({x.home, x.away});
      ++n;
      if (want != have && !bad++) wex = "reg 106";
    }
    if (n) note("wc_pattern", bad, wex, p);
    // Competition_WorldCup_Draw: slot j of every group comes from pot j, so the set of slot-j clubs over the 8 groups is the
    // game's (only the order inside a pot is random).
    long pots = 0, ng = 0;
    for (int j = 0; j < 4; ++j) {
      std::set<uint32_t> gs, ms;
      for (int k = 1; k <= 8; ++k) {
        const int id = (k << 10) | 34;
        const auto gi = g.reg_teams.find(id), mi = m.reg_teams.find(id);
        if (gi == g.reg_teams.end() || a0.reg_teams.count(id) || gi->second.size() != 4) continue;
        gs.insert(gi->second[size_t(j)]);
        if (mi != m.reg_teams.end() && mi->second.size() == 4) ms.insert(mi->second[size_t(j)]);
      }
      ng += !gs.empty();
      pots += gs != ms;
    }
    if (ng) note("wc_pots", pots, "pot sets differ", p);
    // With the generator state the game had at the draw (world_cup_state), the whole 32-club order is the game's.
    if (ng && g_wc_exact) {
      const auto gi = g.reg_teams.find(34), mi = m.reg_teams.find(34);
      note("wc_order", gi == g.reg_teams.end() || mi == m.reg_teams.end() || gi->second != mi->second, "reg 34 order differs", p);
    }
  }
  // Finance block and fan counter.
  if (g.finance.loaded) {
    F fin{"finance"};
    auto fd = [&](const char* n, long a, long b) { if (a != b && std::getenv("PES_FINDIFF")) std::printf("   finance %d->%d %s model %ld game %ld\n", p.a, p.b, n, a, b); if (a != b && !fin.mis++) fin.ex = std::string(n) + " model " + std::to_string(a) + " game " + std::to_string(b); };
    fd("transfer", m.finance.transfer, g.finance.transfer);
    fd("wage", m.finance.wage, g.finance.wage);
    fd("snapshot", m.finance.transfer_snapshot, g.finance.transfer_snapshot);
    fd("headroom", m.finance.headroom, g.finance.headroom);
    for (size_t i = 0; i < 6; ++i) fd(("item" + std::to_string(i)).c_str(), m.finance.items[i], g.finance.items[i]);
    fd("expense", m.finance.expense, g.finance.expense);
    note("finance", fin.mis, fin.ex, p);
    note("fan_counter", m.finance.fans != g.finance.fans, "model " + std::to_string(m.finance.fans) + " game " + std::to_string(g.finance.fans), p);
    if (sw) {
      // The 1 July step (FINDINGS 2026-11-13): money after the switch. The user's own money moves after the settlement (probe 47: the budget is 327,957
      // below its snapshot in the dump), so the transfer budget is compared to the game's snapshot, which is the settled value.
      F sf{"switch_finance"};
      auto sd = [&](const char* n, long a, long b) { if (a != b && std::getenv("PES_FINDIFF")) std::printf("   switch_finance %d->%d %s model %ld game %ld\n", p.a, p.b, n, a, b); if (a != b && !sf.mis++) sf.ex = std::string(n) + " model " + std::to_string(a) + " game " + std::to_string(b); };
      sd("transfer(vs game snapshot)", m.finance.transfer, g.finance.transfer_snapshot);
      sd("snapshot", m.finance.transfer_snapshot, g.finance.transfer_snapshot);
      sd("wage", m.finance.wage, g.finance.wage);
      sd("headroom", m.finance.headroom, g.finance.headroom);
      sd("season_a +0x16ECC20", m.finance.season_a, g.finance.season_a);
      sd("season_b +0x16ECC24", m.finance.season_b, g.finance.season_b);
      sd("season_date +0x16F0724", m.finance.season_date, g.finance.season_date);
      sd("fans", m.finance.fans, g.finance.fans);
      sd("item1", m.finance.items[1], g.finance.items[1]);
      long free_entries = 0;
      for (const auto& e : m.finance.entries) free_entries += e.reg == -1;
      sd("entries freed", free_entries, 300);
      note("switch_finance", sf.mis, sf.ex, p);
    }
  }
}

// The 1 July switch: per system, model against the game's dump after the switch. Retirement, loan returns, morale and the
// bit changes are rules (expected equal); development, regen content, renewals and the other deals draw (expected to
// differ per record, compared by distribution).
static void compare_switch(const World& m, const World& g, const World& a0, const SwitchReport& sw, const Pair& p) {
  constexpr int ids[25] = {0xE, 0xF, 0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18, 0x19, 0x1A, 0x1B, 0x1C, 0x1D, 0x1E, 0x1F, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27};
  auto in_club = [](const World& w) {
    std::vector<char> o(w.players.size(), 0);
    for (const Team& t : w.teams) if (t.kind != 0 && !t.non_club) for (uint32_t i : t.roster) o[i] = 1;
    return o;
  };
  const auto a_club = in_club(a0), g_club = in_club(g);
  // Retirement set: the game's = records that now hold an age-16 player where there was an older one, plus flagged club
  // players that left every club without a new record (20 on probe 42).
  // The model's union: replaced records plus the ~3 % flagged club players it leaves as free state-4 records (a draw; the set of
  // players that retire or leave is the rule).
  std::set<uint32_t> gr, mr(sw.retired_ids.begin(), sw.retired_ids.end()), ml(sw.left_ids.begin(), sw.left_ids.end());
  mr.insert(ml.begin(), ml.end());
  for (size_t i = 0; i < a0.players.size(); ++i)
    // The youth players the user's list releases (state 3, under 20, not state 3 afterwards) are replaced too (youth_intake.h).
    if (g.dev[i].present && ((a0.players[i].age >= 20 && g.players[i].age == 16) || (a0.players[i].age < 20 && (a0.players[i].w13c & 0xF) == 3 && (g.players[i].w13c & 0xF) != 3 && g.players[i].age == 16) ||
                             (a0.players[i].w13c >> 26 & 1 && a_club[i] && !g_club[i] && a0.players[i].contract_month == 8))) gr.insert(uint32_t(i));
  long miss = 0, extra = 0;
  for (uint32_t i : gr) miss += !mr.count(i);
  for (uint32_t i : mr) extra += !gr.count(i);
  if (std::getenv("PES_RET"))
    for (uint32_t i = 0; i < a0.players.size(); ++i)
      if (gr.count(i) != mr.count(i))
        std::printf("   ret %s player %u a0: age %d flag %d club %d month %d year %d loan %x state %d | g: age %d flag %d club %d month %d | m: age %d\n", gr.count(i) ? "MISSING" : "EXTRA", i, a0.players[i].age,
                    int(a0.players[i].w13c >> 26 & 1), int(a_club[i]), a0.players[i].contract_month, a0.players[i].contract_year, a0.players[i].loan_end, int(a0.players[i].w13c & 0xF), g.players[i].age,
                    int(g.players[i].w13c >> 26 & 1), int(g_club[i]), g.players[i].contract_month, m.players[i].age);
  if (std::getenv("PES_RET2")) {
    std::map<int, std::pair<int, int>> st4;  // age -> (state-4 non-club players, of them replaced in the game)
    std::map<std::string, std::pair<int, int>> fl;
    for (uint32_t i = 0; i < a0.players.size(); ++i) {
      if (!g.dev[i].present) continue;
      const bool rep = g.players[i].age == 16 && a0.players[i].age >= 20;
      if ((a0.players[i].w13c & 0xF) == 4 && !a_club[i]) { auto& e = st4[std::min(a0.players[i].age, 45)]; ++e.first; e.second += rep; }
      if (a0.players[i].w13c >> 26 & 1 && !a_club[i]) {
        char b[64];
        std::snprintf(b, sizeof b, "FREE state %d loan %d age>=34 %d", int(a0.players[i].w13c & 0xF), int(a0.players[i].loan_end != 0), int(a0.players[i].age >= 34));
        auto& e = fl[b]; ++e.first; e.second += rep;
      }
      if ((a0.players[i].w13c >> 26 & 1) && a_club[i] && !rep && a0.players[i].contract_month == 8) { auto& e = fl["m8 unreplaced -> g state " + std::to_string(g.players[i].w13c & 0xF) + " club " + std::to_string(g_club[i])]; ++e.first; }
      if (a0.players[i].w13c >> 26 & 1 && a_club[i]) {
        char b[64];
        std::snprintf(b, sizeof b, "month %d user %d", a0.players[i].contract_month, int(a0.teams[size_t(std::find_if(a0.teams.begin(), a0.teams.end(), [&](const Team& t) { return std::count(t.roster.begin(), t.roster.end(), i) > 0 && t.kind != 0 && !t.non_club; }) - a0.teams.begin())].user));
        auto& e = fl[b]; ++e.first; e.second += rep;
      }
    }
    for (uint32_t i = 0; i < a0.players.size(); ++i)
      if (g.dev[i].present && (a0.players[i].w13c >> 26 & 1) && a_club[i] && a0.players[i].contract_month == 8 && !(g.players[i].age == 16 && a0.players[i].age >= 20)) {
        int tk = -1;
        for (size_t k = 0; k < a0.teams.size(); ++k) if (a0.teams[k].kind != 0 && !a0.teams[k].non_club && std::count(a0.teams[k].roster.begin(), a0.teams[k].roster.end(), i)) tk = int(k);
        std::printf("   unreplaced flagged m8: player %u team %d user %d age %d year %d g_club %d g_year %d g_flag %d w13c %08x dev.state %d\n", i, tk, tk >= 0 && a0.teams[size_t(tk)].user, a0.players[i].age, a0.players[i].contract_year, int(g_club[i]), g.players[i].contract_year, int(g.players[i].w13c >> 26 & 1), a0.players[i].w13c, a0.dev[i].state);
      }
    {
      std::map<uint32_t, std::pair<int, int>> bits;  // w13c & ~0x3FFFC0 (low state bits and the factor excluded) of flagged month-1 club players
      for (uint32_t i = 0; i < a0.players.size(); ++i)
        if (g.dev[i].present && (a0.players[i].w13c >> 26 & 1) && a_club[i]) {
          auto& e = bits[(a0.players[i].w13c & ~0x3FFFC0u) | (a0.players[i].contract_month == 1 ? 0x80000000u : 0)]; ++e.first; e.second += g.players[i].age == 16;
        }
      for (auto& [b, e] : bits) std::printf("   m1 flagged w13c rest %08x: %d replaced %d\n", b, e.first, e.second);
    }
    {
      long n = 0, changed = 0, wage_cleared = 0, morale_changed = 0, wage_nz = 0;
      for (uint32_t i = 0; i < a0.players.size(); ++i)
        if (g.dev[i].present && (a0.players[i].w13c >> 26 & 1) && a_club[i] && a0.players[i].contract_month == 8 && !g_club[i] && g.players[i].age != 16) {
          ++n;
          bool ch = false;
          for (int id : {0xE, 0xF, 0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18}) ch = ch || g.dev[i].f[size_t(id)] != a0.dev[i].f[size_t(id)];
          changed += ch; wage_nz += a0.players[i].wage != 0; wage_cleared += g.players[i].wage == 0; morale_changed += g.players[i].morale != a0.players[i].morale;
        }
      std::printf("   state-4 leavers: %ld, abilities changed %ld, wage was nonzero %ld now 0 %ld, morale changed %ld\n", n, changed, wage_nz, wage_cleared, morale_changed);
    }
    for (auto& [a, e] : st4) std::printf("   st4 age %d: %d replaced %d\n", a, e.first, e.second);
    for (auto& [a, e] : fl) std::printf("   flagged club %s: %d replaced %d\n", a.c_str(), e.first, e.second);
  }
  note("sw_retire_set", miss + extra, "game " + std::to_string(gr.size()) + " model " + std::to_string(mr.size()) + " missing " + std::to_string(miss) + " extra " + std::to_string(extra), p);
  // Regens: age-16 records equal; those of the retiree's own club (model draws the club: counted, not asserted).
  long age16 = 0, same_club = 0, gsame = 0, gplaced = 0, mplaced = 0;
  std::vector<int> mteam(m.players.size(), -1), gteam(g.players.size(), -1), ateam(a0.players.size(), -1);
  for (size_t k = 0; k < m.teams.size(); ++k) {
    if (m.teams[k].kind == 0 || m.teams[k].non_club) continue;
    for (uint32_t i : m.teams[k].roster) mteam[i] = int(k);
    for (uint32_t i : g.teams[k].roster) gteam[i] = int(k);
    for (uint32_t i : a0.teams[k].roster) ateam[i] = int(k);
  }
  for (uint32_t i : gr) { gplaced += gteam[i] >= 0; gsame += gteam[i] >= 0 && gteam[i] == ateam[i]; }
  for (uint32_t i : mr) { mplaced += mteam[i] >= 0; same_club += mteam[i] >= 0 && mteam[i] == ateam[i]; }
  long leavers = 0;  // flagged club players the game left as free state-4 records and the model's own leavers (random picks of the same 3 %)
  for (uint32_t i : gr) {
    if (g.players[i].age != 16 || ml.count(i)) { ++leavers; continue; }
    age16 += m.players[i].age == 16;
  }
  note("sw_regen_age16", long(gr.size()) - leavers - age16, "records " + std::to_string(gr.size()) + " leavers " + std::to_string(leavers) + " age 16 in both " + std::to_string(age16), p);
  note("sw_regen_placed_share", std::labs(mplaced - gplaced) * 100 > 5 * long(gr.size()), "placed model " + std::to_string(mplaced) + " game " + std::to_string(gplaced) + "; own club model " + std::to_string(same_club) + " game " + std::to_string(gsame), p);
  // Loan returns: players whose loan ended: same club afterwards, loan fields cleared.
  long due = 0, back = 0, loan_fields = 0;
  for (size_t i = 0; i < a0.players.size(); ++i) {
    const Player& a = a0.players[i];
    if (!a.loan_end || !a_club[i] || (a.loan_end & 0xFFFF) != (m.date & 0xFFFF) || (a.loan_end >> 16 & 0xFF) != 6) continue;
    ++due;
    back += mteam[i] == gteam[i];
    loan_fields += m.players[i].loan_end == g.players[i].loan_end && m.players[i].loan_owner == g.players[i].loan_owner;
  }
  note("sw_loan_return_club", due - back, "loans due " + std::to_string(due) + " same club " + std::to_string(back), p);
  note("sw_loan_fields", due - loan_fields, "of " + std::to_string(due), p);
  // Records in use, listing bits, dev phase, retirement flag, ability getters.
  long pres = 0, lst = 0, phase = 0, state = 0, flag = 0, allab = 0, nab = 0;
  std::string pex, lex;
  std::map<int, std::pair<double, long>> ms, gs;  // age -> (sum of the 25-ability delta, players)
  struct Rate { long n = 0; std::array<long, 25> m{}, g{}; } rate[2];  // outfield players of age 20-22 and 29-31: abilities that changed
  for (size_t i = 0; i < m.players.size() && i < g.players.size(); ++i) {
    pres += m.dev[i].present != g.dev[i].present;
    if (!g.dev[i].present) continue;
    if (m.players[i].f14a != g.players[i].f14a && !lst++) lex = "player " + std::to_string(i) + " model " + std::to_string(m.players[i].f14a) + " game " + std::to_string(g.players[i].f14a);
    phase += m.dev[i].phase != g.dev[i].phase;
    state += m.dev[i].state != g.dev[i].state;
    flag += (m.players[i].w13c >> 26 & 1) != (g.players[i].w13c >> 26 & 1);
    if (gr.count(uint32_t(i))) continue;
    ++nab;
    bool eq = true;
    long dm = 0, dg = 0;
    for (int id : ids) { eq = eq && m.dev[i].f[size_t(id)] == g.dev[i].f[size_t(id)]; dm += m.dev[i].f[size_t(id)] - a0.dev[i].f[size_t(id)]; dg += g.dev[i].f[size_t(id)] - a0.dev[i].f[size_t(id)]; }
    allab += eq;
    if (std::getenv("PES_DEVFIT")) {
      static constexpr int ob[] = {0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 14, 15, 15, 15}, gb[] = {0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4};
      const int k = std::clamp(a0.players[i].age, 16, 36) - 16, gk = a0.dev[i].f[0] == 0;
      const int band = gk ? gb[std::min(k, 19)] : k >= 20 ? 16 : ob[k];
      DevCount& c = g_devfit[p.probe];
      for (int j = 0; j < 25; ++j) {
        const int a = a0.dev[i].f[size_t(ids[j])], b = g.dev[i].f[size_t(ids[j])];
        if (!gk && (j == 2 || (j >= 14 && j <= 17))) continue;
        ++c.n[gk][band][j];
        c.up[gk][band][j] += b > a;
        c.dn[gk][band][j] += b < a;
      }
    }
    if (a0.dev[i].f[0] != 0) {
      const int rb = a0.players[i].age >= 20 && a0.players[i].age <= 22 ? 0 : a0.players[i].age >= 29 && a0.players[i].age <= 31 ? 1 : -1;
      if (rb >= 0) {
        ++rate[rb].n;
        for (int j = 0; j < 25; ++j) {
          rate[rb].m[size_t(j)] += m.dev[i].f[size_t(ids[j])] != a0.dev[i].f[size_t(ids[j])];
          rate[rb].g[size_t(j)] += g.dev[i].f[size_t(ids[j])] != a0.dev[i].f[size_t(ids[j])];
        }
      }
    }
    const int age = std::min(a0.players[i].age, 40);
    ms[age].first += double(dm); ++ms[age].second;
    gs[age].first += double(dg); ++gs[age].second;
  }
  // Renewals: players of a CPU club in both worlds whose contract end moved later.
  long mren = 0, gren = 0, both = 0;
  for (size_t i = 0; i < a0.players.size(); ++i) {
    if (!a_club[i] || gr.count(uint32_t(i)) || a0.teams[size_t(ateam[i])].user) continue;
    mren += m.players[i].contract_year > a0.players[i].contract_year && mteam[i] == ateam[i];
    gren += g.players[i].contract_year > a0.players[i].contract_year && gteam[i] == ateam[i];
    if (std::getenv("PES_DEVFIT") && gteam[i] == ateam[i]) {
      const Player &a = a0.players[i], &y = g.players[i];
      const int yl = a.contract_year - int(g.date & 0xFFFF), mi = a.contract_month == 8 ? 0 : a.contract_month == 1 ? 1 : -1;
      if (a.contract_year && yl >= 0 && yl <= 2 && mi >= 0) {
        const int band = a.age < 23 ? 0 : a.age < 27 ? 1 : a.age < 31 ? 2 : 3, young = a.age < 27 ? 0 : 1, lst = (a.f14a >> 1) & 1;
        RenCount& c = g_renfit[p.probe];
        ++c.n[mi][yl][lst][band];
        if (y.contract_year > a.contract_year) { ++c.r[mi][yl][lst][band]; const int add = y.contract_year - a.contract_year; if (add >= 1 && add <= 5) ++c.ext[mi][yl][young][add - 1]; }
      }
    }
    both += m.players[i].contract_year > a0.players[i].contract_year && g.players[i].contract_year > a0.players[i].contract_year && mteam[i] == ateam[i] && gteam[i] == ateam[i];
  }
  // 15 %, as the winter count: the model's club plan tiers over-renew by 8 to 12 % (FINDINGS 2026-11-14). With the loan returns before the
  // renewals (C1, 2026-11-19) the returnees count in their owners' plans: probe 42 went from 3,334 to 3,387 against the game's 3,071.
  note("sw_renewals_count", std::labs(mren - gren) * 100 > gren * 15, "model " + std::to_string(mren) + " game " + std::to_string(gren) + " both " + std::to_string(both), p);
  note("sw_present", pres, "records in use differ", p);
  note("sw_listing_bits", lst, lex, p);
  note("sw_state_13c_low4", state, "+0x13C & 0xF", p);
  note("sw_dev_phase", phase, "dev phase +0x150", p);
  note("sw_bit26_flag", flag, "retirement/winter flag", p);
  note("sw_ability_all25_equal", nab - allab, "kept players " + std::to_string(nab) + " with all 25 equal " + std::to_string(allab), p);
  // Development by age: mean ability-sum change, model against game (draws differ, the distribution should not).
  double worst = 0;
  std::string wex;
  for (auto& [age, v] : gs) {
    if (v.second < 100) continue;
    const double d = std::fabs(ms[age].first / double(ms[age].second) - v.first / double(v.second));
    if (d > worst) { worst = d; wex = "age " + std::to_string(age) + " model " + std::to_string(ms[age].first / double(ms[age].second)) + " game " + std::to_string(v.first / double(v.second)); }
  }
  if (std::getenv("PES_DEVAGE"))
    for (auto& [age, v] : gs) if (v.second >= 30 && age <= 24) std::printf("   devage p%d age %d n %ld: model %.2f game %.2f\n", p.probe, age, v.second, ms[age].first / double(ms[age].second), v.first / double(v.second));
  double rate_err = 0;
  for (const Rate& r : rate) {
    double e = 0;
    int k = 0;
    for (int j = 0; j < 25; ++j) if (j != 2 && (j < 14 || j > 17) && r.n) { e += std::fabs(double(r.m[size_t(j)] - r.g[size_t(j)]) / double(r.n)); ++k; }
    rate_err = std::max(rate_err, k ? 100 * e / k : 0.0);
  }
  note("sw_dev_ability_rate_err_gt3pts", rate_err > 3.0, "mean abs error of the per-ability change share " + std::to_string(rate_err) + " points", p);
  note("sw_dev_mean_err_gt1.5", worst > 1.5, "worst " + std::to_string(worst) + " " + wex, p);
  std::printf("  switch %d->%d: retired model %zu game %zu, loans back %ld/%ld, regens placed model %ld game %ld, renewed %zu, developed %zu, deals %zu; worst mean err %.2f\n",
              p.a, p.b, mr.size(), gr.size(), back, due, mplaced, gplaced, sw.renewed, sw.developed, sw.deals, worst);
}

// The 1 July build against the game's dump after the switch: lists and records of the regulations the switch events touch (the
// include-table entries and their children), by family. A list is `exact` (same order), `set` (same clubs, other order: a draw or a
// tie-break) or `wrong`. A record is compared by index, regulation, round, leg and date; the sides separately (sides follow the list order).
static void check_build(const World& m, const World& g, const World& a0, const SeasonBuildReport& br, const CompetitionTables& tab, const Pair& p) {
  auto family = [&](int id) -> std::string {
    const auto it = a0.reg_words.find(id);
    if (it == a0.reg_words.end()) return "other";
    const auto& r = it->second;
    const int per = int(r.w308 >> 23 & 0x3F);
    if (id >= 1024 || r.w76 != -1) return "child";
    if (r.type == 1 && per == 1) return "league";
    if (r.type == 1 && per == 12) return "split league";
    if (r.type == 6) return "twin";
    if (r.type == 3 && per == 2) return "cup";
    if (r.type == 3 && per == 3) return "supercup";
    if (r.type == 2) return "continental";
    return "other";
  };
  std::set<int> touched(tab.switch_regs.begin(), tab.switch_regs.end());
  for (const auto& [id, r] : a0.reg_words) if (r.w76 != -1 && touched.count(r.w76)) touched.insert(id);
  struct Cnt { int regs = 0, exact = 0, same_set = 0, wrong = 0, absent_ok = 0, absent_bad = 0; long rec_g = 0, rec_idx = 0, rec_fields = 0, rec_sides = 0, extra = 0; };
  std::map<std::string, Cnt> by;
  std::map<uint32_t, const Match*> mm, gm;
  for (const Match& x : m.matches) mm[x.record] = &x;
  for (const Match& x : g.matches) gm[x.record] = &x;
  for (int id : touched) {
    if (!a0.reg_words.count(id)) continue;
    Cnt& c = by[family(id)];
    ++c.regs;
    const auto gl = g.reg_teams.find(id), ml = m.reg_teams.find(id);
    if (gl == g.reg_teams.end() || gl->second.empty()) { (ml == m.reg_teams.end() || ml->second.empty() ? c.absent_ok : c.absent_bad)++; }
    else if (ml == m.reg_teams.end()) ++c.wrong;
    else if (ml->second == gl->second) ++c.exact;
    else if (std::set<uint32_t>(ml->second.begin(), ml->second.end()) == std::set<uint32_t>(gl->second.begin(), gl->second.end())) { ++c.same_set; if (std::getenv("PES_BUILD") && family(id) != "cup") { std::printf("   set-only list reg %d (%s): game", id, family(id).c_str()); for (uint32_t h : gl->second) std::printf(" %u", h >> 14); std::printf("\n    model"); for (uint32_t h : ml->second) std::printf(" %u", h >> 14); std::printf("\n"); } }
    else { ++c.wrong; if (std::getenv("PES_BUILD")) { std::printf("   wrong list reg %d (%s): game", id, family(id).c_str()); for (uint32_t h : gl->second) std::printf(" %u", h >> 14); std::printf("\n    model"); if (ml != m.reg_teams.end()) for (uint32_t h : ml->second) std::printf(" %u", h >> 14); std::printf("\n"); } }
    for (const auto& [rec, x] : gm) {
      if (x->reg != id) continue;
      ++c.rec_g;
      const auto it = mm.find(rec);
      if (it == mm.end() || it->second->reg != id) continue;
      ++c.rec_idx;
      const Match& y = *it->second;
      c.rec_fields += !(y.round == x->round && y.date == x->date && y.rules.leg == x->rules.leg);
      c.rec_sides += !(y.home == x->home && y.away == x->away);
    }
    for (const auto& [rec, y] : mm) if (y->reg == id && !gm.count(rec)) ++c.extra;
  }
  long total_wrong = 0, idx_missing = 0, field_bad = 0, extra = 0;
  for (auto& [f, c] : by) {
    std::printf("  build %d->%d %-13s regs %2d lists exact %2d set %2d wrong %2d, no list ok %2d bad %2d | game records %5ld, in model slot %5ld, round/date/leg wrong %5ld, sides wrong %5ld, model extra %ld\n", p.a, p.b, f.c_str(), c.regs,
                c.exact, c.same_set, c.wrong, c.absent_ok, c.absent_bad, c.rec_g, c.rec_idx, c.rec_fields, c.rec_sides, c.extra);
    total_wrong += c.wrong + c.absent_bad;
    idx_missing += c.rec_g - c.rec_idx;
    field_bad += c.rec_fields;
    extra += c.extra;
  }
  std::printf("  build report: touched %zu, lists %zu, freed regs %zu, filed regs %zu, records filed %zu, freed %zu, undated %zu\n", br.touched, br.lists_set, br.regs_freed, br.regs_filed, br.records_filed, br.records_freed, br.undated);
  long inexact = 0, sides = 0;
  for (auto& [f, c] : by) { inexact += c.same_set + c.wrong + c.absent_bad; sides += c.rec_sides; }
  note("build_lists_inexact", inexact, "regulations whose model list is not the game's in order", p);
  note("build_sides_wrong", sides, "records of touched regulations whose sides differ from the game's", p);
  note("build_lists_wrong", total_wrong, "regulations whose model list holds other clubs than the game's", p);
  note("build_records_missing", idx_missing, "game records of touched regulations absent from the model", p);
  note("build_records_extra", extra, "model records of touched regulations absent from the game", p);
  note("build_records_round_date_leg", field_bad, "model record differs from the game's in round, date or leg", p);
}

// Replays one pair; false when the model overshoots or stalls.
static bool replay(const MlTables& tab, const std::string& dir, const Pair& p) {
  // b == 21 on probe 45 is edit45_se8 (1 January 2022, the step after dump 20).
  auto name = [&](int k) {
    return dir + "/probe" + std::to_string(p.probe) + "/edit" + std::to_string(p.probe) + (k == 21 && p.probe == 45 ? "_se8" : "_" + std::to_string(k)) + ".bin";
  };
  const auto A = slurp(name(p.a)), B = slurp(name(p.b));
  if (A.empty() || B.empty()) return false;
  auto w = pes::platform::load_ml_world(A);
  const World A0 = w;
  const auto F = pes::platform::load_ml_world(B);
  if (std::getenv("PES_PREFLAG") && p.probe == 47 && p.a == 11) {
    const auto P = pes::platform::load_ml_world(slurp(name(10)));
    long n = 0, rep = 0, still = 0, flagged_now = 0;
    for (size_t i = 0; i < P.players.size(); ++i)
      if (F.dev[i].present && P.players[i].contract_month == 1 && (P.players[i].w13c >> 26 & 1)) {
        ++n; rep += F.players[i].age == 16 && P.players[i].age >= 20; still += (A0.players[i].w13c >> 26 & 1) != 0; flagged_now += (F.players[i].w13c >> 26 & 1) != 0;
      }
    std::printf("  preflag: month-1 flagged in dump 10: %ld, replaced at the switch %ld, still flagged in dump 11 %ld, in dump 12 %ld\n", n, rep, still, flagged_now);
  }
  std::map<uint32_t, const Match*> fm;
  for (const auto& m : F.matches) fm[m.record] = &m;
  for (auto& m : w.matches)
    if ((!g_played || p.narrow) && !m.recorded && (m.home == w.user_team()->handle || m.away == w.user_team()->handle))
      if (auto it = fm.find(m.record); it != fm.end() && it->second->recorded) { ++g_marked; m.recorded = true; m.fin_done = false; m.goals = it->second->goals; m.lineup[0] = it->second->lineup[0]; m.lineup[1] = it->second->lineup[1]; }
  w.finance.attendance = 35361;
  pes::competition::Xorshift128 rng;
  rng.s = {123456789u, 362436069u, 521288629u, 88675123u};
  bool forced = false;
  g_wc_exact = false;
  // The World Cup draw (probe 43 and 44, 4 -> 5 August, dump 3 -> 4): the generator state is the one logged at day 215 advanced by the
  // offset at which the four pot shuffles give the game's order (searched over the 485,000 draws of the day; one hit each).
  std::optional<std::array<uint32_t, 4>> wc_state;
  if ((p.probe == 43 || p.probe == 44) && p.a == 3 && !std::getenv("PES_NOWC")) {
    std::ifstream lg(dir + "/probe" + std::to_string(p.probe) + "/run" + std::to_string(p.probe) + ".log");
    std::string ln;
    bool at = false;
    while (std::getline(lg, ln)) {
      if (ln.rfind("DAY day=215 ", 0) == 0) at = true;
      else if (at && ln.rfind("S ", 0) == 0) {
        std::array<uint32_t, 4> s{};
        unsigned a, b, c, d;
        if (std::sscanf(ln.c_str(), "S %x %x %x %x", &a, &b, &c, &d) == 4) {
          s = {a, b, c, d};
          pes::competition::Xorshift128 g;
          g.s = s;
          for (int i = p.probe == 43 ? 485348 : 484954; i > 0; --i) g.next();
          wc_state = g.s;
          g_wc_exact = true;
        }
        break;
      }
    }
  }
  for (int k = 0; k < (p.narrow ? 120 : 40) && day_number(w.date) < day_number(F.date); ++k) {
    MlOptions opt;
    opt.user_match_morale = !std::getenv("PES_NOMORALE");
    opt.world_cup_state = wc_state;
    // Not in the narrow pair: over its hundred days the game's manager signed players the model does not have, and they stand in his reports.
    if (const Match* today = g_played && !p.narrow ? match_of_today(w) : nullptr) {
      const auto it = fm.find(today->record);
      if (it == fm.end() || !it->second->recorded || it->second->date != today->date) ++g_no_result;  // erased by the season switch: skipped as in the other run
      else
        opt.play_match = [&fm](const pes::match::Setup& s) {
          const Match& recorded = *fm.at(s.match.record);
          pes::match::Report r = match_report(recorded);
          r.goals = recorded.goals;  // a capture's record is loaded without Match::home_goals
          ++g_reports;
          return r;
        };
    }
    const int64_t nx = next_stop_day(w, tab.competitions, day_number(w.date));
    if (nx == 0 || nx > day_number(F.date)) { opt.stop_date = F.date; forced = true; }
    DayReport rep;
    run_day(w, tab, rng, &rep, opt);
    if (std::getenv("PES_ONLY")) std::printf("  step %08x -> %08x matches %zu user skipped %zu\n", rep.date_before, rep.date_after, rep.matches_played, rep.user_matches_skipped.size());
  }
  if (w.date != F.date) { std::printf("  pair %d %d->%d: model stopped at %08x, game %08x\n", p.probe, p.a, p.b, w.date, F.date); return false; }
  note("stop_rule", forced, "model stop later than the dump", p);
  if (p.narrow) {
    // Probe 42 dump 3 -> 4 (18 March -> 27 June 2021) spans season event 8 (25 April): reg 108 gets [Club World Cup winner, team 5129]
    // and one record, round 53 on 27 June (sides, date and round compared). The game's slot is 10239 because regs 135 and 136 (30 records, filed
    // 12 April, not modelled) took 10209 to 10238 first; the model takes the lowest free slot, 10209.
    const auto gl = F.reg_teams.find(108);
    const auto ml = w.reg_teams.find(108);
    CHECK(gl != F.reg_teams.end() && ml != w.reg_teams.end() && gl->second == ml->second);
    long n = 0, same = 0;
    for (const Match& x : F.matches) if (x.reg == 108) {
      ++n;
      for (const Match& y : w.matches) same += y.reg == 108 && y.date == x.date && y.round == x.round && y.home == x.home && y.away == x.away;
    }
    std::printf("  reg 108 (probe 42, %d->%d): game records %ld, equal in the model %ld\n", p.a, p.b, n, same);
    if (std::getenv("PES_ONLY"))
      for (const Match& y : w.matches) if (y.reg == 108) std::printf("   model record %u date %08x round %d %u-%u\n", y.record, y.date, y.round, y.home >> 14, y.away >> 14);
    CHECK(n == 1 && same == 1);
    return true;
  }
  SwitchReport sw;
  const bool is_switch = p.probe == 42 || (p.probe == 47 && p.a == 11) || p.probe == 48;  // the step into 1 July holds the season switch
  if (is_switch) {
    // The popularity factor (+0x13C bits 6..17) of the user's players rises by 295 (2022; 265 in 2021) plus extras of 50 to 850 at the switch: the
    // rule is not found, so the game's values are copied (as the user's match results are, and the wages the user's contract moves changed), and the money that depends on them is checked.
    // The user's squad also loses 3 to 7 players to moves the model does not make (they carry new contracts): the game's squad is copied too.
    if (w.finance.loaded)
      for (Team& tm : w.teams) if (tm.user) { tm.roster = F.teams[size_t(&tm - w.teams.data())].roster; break; }
    if (w.finance.loaded)
      for (uint32_t idx : w.user_team()->roster) { w.players[idx].wage = F.players[idx].wage; w.players[idx].f13c = F.players[idx].f13c; w.players[idx].w13c = (w.players[idx].w13c & ~(0xFFFu << 6)) | F.players[idx].f13c << 6; }
    // The two Below(21) of the finance reset: probe 48 logs them; probe 42 and 47 do not, so the draws are the ones the game's values imply
    // (season_a: 2,050,909 -> 1,989,382 and 2,235,490; season_b from the game's fan counter).
    std::optional<std::array<int, 2>> fd;
    if (p.probe == 48) fd = logged_finance_draws(dir + "/probe48/run48.log");
    else if (p.probe == 42) fd = std::array<int, 2>{7, 17};
    else fd = std::array<int, 2>{19, 4};
    sw = run_season_switch_pre(w, tab, rng);  // the game's order (C2): loan returns, renewals, deals; the build; then the rest of the switch
    // The build's draws start at draw 148,665 of probe 48's step (after the CPU agents' block and the two Below(21)); they end before the
    // season development at 161,406 (the first 0x1412DD6E6 draw). The other pairs have no draw log, so their draws are not the game's.
    const auto keys = build_time_keys(A0, F, tab.development);
    std::optional<std::array<uint32_t, 4>> end_state;
    World wg = w;  // probe 48: the same build with the lists the rules do not reproduce yet given (below)
    pes::competition::Xorshift128 rg = rng;
    if (p.probe == 48) {
      const std::string lg = dir + "/probe48/run48.log";
      if (const auto st = logged_state_at(lg, 148665)) rng.s = rg.s = *st;
      end_state = logged_state_at(lg, 161406);
    }
    if (std::getenv("PES_SLOTS")) {  // diagnostic: how each CL / EL slot row resolved
      pes::competition::Xorshift128 r = rng;
      std::vector<SlotTrace> tr;
      (void)season_lists(w, tab, r, &keys, {}, &tr);
      for (const SlotTrace& s : tr)
        if (s.target == 2 || s.target == 3 || s.target == 5) std::printf("   [slots] target %d src %d pos %d club %u: %s\n", s.target, s.src, s.pos, s.club >> 14, s.why);
    }
    std::vector<uint32_t> trace;
    if (std::getenv("PES_DRAWDIFF")) rng.trace = &trace;
    g_build = run_season_build(w, tab, rng, &keys);
    rng.trace = nullptr;
    if (p.probe == 48 && end_state) {
      // Draw order and filing, checked with the game's own lists for regs 91 (super cup), 5 (EL) and 2 (CL qualifiers, given as the game shuffled
      // them: the shuffle of the logged state is inverted, 16 draws from 148,665 + 19 + 306): the generator ends in the logged state at draw
      // 161,406 and every record of the touched regulations has the game's sides.
      const auto s2 = logged_state_at(dir + "/probe48/run48.log", 148665 + 19 + 306);
      std::vector<uint32_t> in2;
      if (s2 && F.reg_teams.count(2)) {
        pes::competition::Xorshift128 r;
        r.s = *s2;
        const auto& out = F.reg_teams.at(2);
        std::vector<uint32_t> ks;
        for (size_t n = out.size(); n > 0; --n) ks.push_back(r.below(uint32_t(n)) % uint32_t(n));
        for (size_t i = out.size(); i-- > 0;) {
          if (in2.size() > ks[i]) { in2.push_back(in2[ks[i]]); in2[ks[i]] = out[i]; } else in2.push_back(out[i]);
        }
      }
      std::map<int, std::vector<uint32_t>> given{{2, in2}, {5, F.reg_teams.at(5)}, {91, F.reg_teams.at(91)}};
      const auto bg = run_season_build(wg, tab, rg, &keys, given);
      note("build_given_end_state", rg.s != *end_state, "generator state after the build with the game's regs 2, 5, 91 differs from the log at draw 161,406", p);
      long bad = 0, n = 0;
      std::map<uint32_t, const Match*> gm;
      for (const Match& x : F.matches) gm[x.record] = &x;
      for (const Match& x : wg.matches) {
        const auto it = gm.find(x.record);
        if (it == gm.end() || it->second->reg != x.reg) continue;
        ++n;
        bad += !(x.home == it->second->home && x.away == it->second->away && x.round == it->second->round && x.date == it->second->date);
      }
      std::printf("  build with the game's regs 2, 5, 91: %zu records filed, %ld of the world's %ld records share an index and regulation with the game's, sides/round/date differ on %ld\n", bg.records_filed, n, long(wg.matches.size()), bad);
      note("build_given_records_differ", bad, "records of the given-list build that differ from the game's in sides, round or date", p);
    }
    if (std::getenv("PES_DRAWDIFF") && p.probe == 48) {
      // Bounds of the game's draws 148,665 to 161,405 against the model's: the first divergence.
      std::ifstream f(dir + "/probe48/run48.log");
      bool in = false;
      size_t n = 0;
      std::vector<std::pair<uint32_t, uint64_t>> gd;
      for (std::string l; std::getline(f, l);) {
        if (l.rfind("DAY ", 0) == 0) { in = l.find("day=180 ") != std::string::npos; continue; }
        if (!in) continue;
        if (l.rfind("B ", 0) == 0 && l.size() > 10) { const size_t sp = l.find(' ', 2); if (n >= 148665 && n < 161406) gd.push_back({uint32_t(std::stoull(l.substr(2, sp - 2))), std::stoull(l.substr(sp + 1), nullptr, 16)}); ++n; }
        else if (l.rfind("N ", 0) == 0) { if (n >= 148665 && n < 161406) gd.push_back({0, std::stoull(l.substr(2), nullptr, 16)}); ++n; }
      }
      std::printf("   draws: model %zu game %zu\n", trace.size(), gd.size());
      size_t i = 0;
      while (i < trace.size() && i < gd.size() && trace[i] == gd[i].first) ++i;
      std::printf("   first bound divergence at %zu (game bound %u site %llx, model bound %u)\n", i, i < gd.size() ? gd[i].first : 0, i < gd.size() ? (unsigned long long)gd[i].second : 0ULL, i < trace.size() ? trace[i] : 0);
    }
    run_season_switch_post(w, tab, rng, sw, fd ? &*fd : nullptr);
  }
  g_tab = &tab;
  compare(w, F, p, A0, is_switch ? &sw : nullptr);
  return true;
}

// The game's stop days (DAY lines of run45.log) against next_stop_day() on dump 1's world, from dump 1's date to 31 December.
// Returns the number of steps and fills `bad` with the model's mismatches (event types of the first day the models stops on).
static int stop_rule(World w, const MlTables& tab, const std::string& log, std::vector<std::string>& bad) {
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
    w.date = days[i];
    const int64_t nx = next_stop_day(w, tab.competitions, day_number(days[i]));
    ++n;
    if (nx == day_number(days[i + 1])) continue;
    std::string s = "from " + std::to_string(days[i] >> 24) + "/" + std::to_string(days[i] >> 16 & 0xFF) + ": game " + std::to_string(days[i + 1] >> 24) + "/" + std::to_string(days[i + 1] >> 16 & 0xFF);
    if (nx) {
      const uint32_t m = date_from_day_number(nx);
      s += ", model " + std::to_string(m >> 24) + "/" + std::to_string(m >> 16 & 0xFF) + " events";
      for (uint16_t ty : calendar_day_events(w, m)) s += " " + std::to_string(ty);
    }
    bad.push_back(s);
  }
  return n;
}

int main(int argc, char** argv) {
  g_played = argc > 1 && std::string(argv[1]) == "played";
  synthetic();
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !priv) {
    std::printf("PES_DATA / PES_PRIVATE not set: dump checks skipped\n");
    return fails ? 1 : 77;
  }
  g_exe = std::string(data) + "/../PES2021.exe";
  auto tab = pes::platform::read_ml_tables(g_exe);
  tab.competitions.derbies = pes::platform::read_derbies(data);
  if (!tab.complete()) { std::printf("tables incomplete\n"); return 1; }
  int done = 0;
  {
    std::vector<std::string> bad;
    const auto w1 = pes::platform::load_ml_world(slurp(std::string(priv) + "/probe45/edit45_1.bin"));
    const int n = stop_rule(w1, tab, std::string(priv) + "/probe45/run45.log", bad);
    std::printf("stop days (probe 45 DAY lines, 2021): %d steps, model stop differs on %zu\n", n, bad.size());
    CHECK(n == 20 && bad.size() <= 2);  // the rest: days with matches the game filed after dump 1 (12 -> 16 Dec, 16 -> 19 Dec)
    for (const auto& b : bad) std::printf("  %s\n", b.c_str());
  }
  const std::string dir = priv;
  g_dir = dir;
  std::vector<Pair> pairs;
  for (int k = 1; k < 21; ++k) pairs.push_back({45, k, k + 1});
  for (int k = 1; k < 14; ++k) pairs.push_back({44, k, k + 1});
  for (int k = 1; k < 40; ++k) pairs.push_back({43, k, k + 1});
  for (int k = 1; k < 25; ++k) pairs.push_back({47, k, k + 1});  // 20 June -> 14 July 2022; 11 -> 12 is the season switch (30 June -> 1 July)
  pairs.push_back({48, 5, 6});  // 30 June -> 1 July 2022 again, with the game's draws logged (the finance reset's two Below(21))
  pairs.push_back({42, 6, 8});  // 29 June -> 1 July 2021: the season switch (and the 30 June step)
  pairs.push_back({42, 7, 8});
  pairs.push_back({42, 3, 4, true});
  const char* only = std::getenv("PES_ONLY");  // "44:1": replay one pair ("42:7,47:11": several)
  for (const Pair& p : pairs)
    if (!only || (std::string(",") + only + ",").find("," + std::to_string(p.probe) + ":" + std::to_string(p.a) + ",") != std::string::npos) done += replay(tab, dir, p);
  std::printf("%d of %zu pairs replayed\n", done, pairs.size());
  if (!g_played) std::printf("%d matches of the manager marked as recorded\n", g_marked);
  if (g_played) {
    std::printf("%d matches of the manager went in as reports, %d have no result in the game's records\n", g_reports, g_no_result);
    CHECK(only || g_reports == 29);  // every result with a captured day before and after it: probes 43 (10), 44 (4), 45 (13), 47 (2)
  }
  // Regression floor (the model's current state; the remaining drifts are random draws or unmodelled transfers, see the
  // table PES_DRIFT=1 prints). `all` = every replayed pair equal, else at least `min` pairs.
  if (!std::getenv("PES_ONLY")) {
    auto eq = [&](const std::string& f, int probe, int min) {
      const Stat& st = g_stat[f + " p" + std::to_string(probe)];
      const bool ok = st.pairs > 0 && st.equal >= (min < 0 ? st.pairs : min);
      if (!ok) std::printf("FAIL %s p%d: %d of %d pairs equal\n", f.c_str(), probe, st.equal, st.pairs);
      CHECK(ok);
    };
    CHECK(done >= 97);                                           // all 99 pairs replay except two probe 43 pairs that overshoot
    for (int pr : {43, 44, 45}) eq("age", pr, -1);               // 1 January ageing (probe 45 20 -> se8) and no ageing at the other steps
    for (int pr : {44, 45}) { eq("f13c_user", pr, -1); eq("fan_counter", pr, -1); }
    eq("f13c_user", 43, 35);                                     // player 294 +10 on 19 -> 20 unexplained
    for (int pr : {43, 44}) eq("stamina_user", pr, -1);
    eq("stamina_user", 45, 17);                                  // player 294's falling stamina (national duty?) unexplained
    eq("days_out", 43, -1); eq("days_out", 44, -1);
    eq("match_status", 43, -1); eq("match_status", 44, -1); eq("match_status", 45, -1);
    // Record sets: the 1 January purge (3,194 records of the calendar-year regulations), the 5 August World Cup groups (48 records)
    // and reg 106's 27 December refiling in the old slots all leave the model's record set equal to the game's.
    for (int pr : {43, 44, 45}) { eq("match_extra", pr, -1); eq("match_missing", pr, -1); }
    eq("wc_pattern", 43, -1); eq("wc_pattern", 44, -1); eq("wc_pattern", 45, -1);
    eq("wc_pots", 43, -1); eq("wc_pots", 44, -1);
    eq("reg_lists_29_163", 45, -1);
    eq("wc_order", 43, -1); eq("wc_order", 44, -1);
    // The 1 January contract pass: the leaver set is a rule; renewals, new flags and moves are counted against the game (10 %).
    for (const char* f : {"winter_leave_set", "winter_renewals_count", "winter_newflags_count", "winter_moves_count"}) eq(f, 45, -1);
    // User-squad morale: match rolls, final-win bonus and the month-turn pass leave at most a handful of players off by more than 1.
    eq("morale_user_gt1", 43, 36); eq("morale_user_gt1", 44, -1); eq("morale_user_gt1", 45, 19);
    std::printf("user-squad players whose morale moved over the pairs: model %ld, game %ld\n", g_morale_changed[0], g_morale_changed[1]);
    CHECK(std::labs(g_morale_changed[0] - g_morale_changed[1]) * 3 <= g_morale_changed[1]);
    // The 1 July switch (probe 42, 29 June -> 1 July and 30 June -> 1 July). Rules: the retirement set (flags and the state-3 youth rule), loan returns (6 of 402 were sold on after the return), records in
    // use, morale and the bits. Distributions: renewals, regen placement, development by age and by ability.
    auto le = [&](const std::string& f, long max, int probe = 42, int npairs = 2) {
      const Stat& st = g_stat[f + " p" + std::to_string(probe)];
      const bool ok = st.pairs == npairs && st.total <= max;
      if (!ok) std::printf("FAIL %s p%d: %ld mismatches over %d pairs, limit %ld\n", f.c_str(), probe, st.total, st.pairs, max);
      CHECK(ok);
    };
    for (const char* f : {"sw_present", "sw_regen_placed_share", "sw_renewals_count", "sw_dev_mean_err_gt1.5", "sw_dev_ability_rate_err_gt3pts", "days_out"})
      eq(f, 42, -1);
    le("sw_retire_set", 20); le("sw_loan_return_club", 16); le("sw_loan_fields", 16); le("sw_regen_age16", 60);
    le("morale", 250); le("w13c_bits45", 120); le("sw_listing_bits", 300);
    // Probe 47 (30 June -> 1 July 2022, 24 consecutive pairs from 20 June to 14 July): an out-of-sample season switch for the rules above
    // (the retirement set was 775 of 775 on probe 42; here 6 pre-roll winter flags and 6 unexplained non-retirements are left: 12 of 826).
    for (const char* f : {"sw_present", "sw_regen_placed_share", "sw_renewals_count", "sw_dev_mean_err_gt1.5", "sw_dev_ability_rate_err_gt3pts"}) eq(f, 47, -1);
    le("sw_retire_set", 12, 47, 1); le("sw_loan_return_club", 4, 47, 1); le("sw_loan_fields", 4, 47, 1); le("sw_regen_age16", 12, 47, 1); le("sw_listing_bits", 300, 47, 1);
    for (const char* f : {"se_lists_equal_dump", "list_rule_table_order", "list_rule_17_79", "list_rule_stayers_reversed_18", "list_rule_stayers_reversed_19", "wc_ko_slots", "mover_bits45"}) eq(f, 47, -1);
    for (const char* f : {"stamina", "stamina_user", "days_out", "stop_rule", "morale_user_gt1", "match_missing"}) eq(f, 47, -1);
    eq("age", 47, 23); eq("match_status", 47, 23); eq("match_fields", 47, 21); eq("reg_lists", 47, 21);  // the other pairs: the switch's season-3 records and lists (not modelled), reg 105
    eq("f13c_user", 47, 18); eq("fan_counter", 47, 19); eq("finance", 47, 19);
    // The 1 July money (switch_finance: wage budget, transfer budget against the settled snapshot, headroom, +0x16ECC20 / +0x16ECC24, fan counter, item 1,
    // competition records) equals the game's on probe 47 and 48 (logged draws) and on probe 42 dump 7 -> 8 (6 -> 8 also holds a 30 June gate of 318 not booked).
    eq("switch_finance", 47, -1); eq("switch_finance", 48, -1); eq("switch_finance", 42, 1);
    eq("fan_counter", 48, -1); eq("fan_counter", 42, -1);
    // The 1 July build (run_season_build) on both switches: the record set of the whole world (indices, regulation, round, date, leg of the 6,333 filed
    // records; the 28 freed regulations) equals the game's. Lists: the leagues, split leagues, twins, super cups and the CL groups equal the game's except
    // the user's league (a shuffle) and ties the table does not break as the game does; the CL qualifiers (a draw) and the EL differ; so do the sides of every
    // record that follows them (match_fields).
    for (int pr : {42, 47}) { eq("build_records_missing", pr, -1); eq("build_records_extra", pr, -1); eq("build_records_round_date_leg", pr, -1); eq("match_extra", pr, -1); eq("match_missing", pr, -1); }
    le("build_lists_wrong", 16, 42, 2); le("build_lists_wrong", 8, 47, 1);
    // Probe 48 (the same switch with every draw logged): the draws of the build (user league, cups, qualifiers, kick-offs, venues) run in the
    // game's order. With the game's lists for regs 2, 5 and 91 given (the run that predates their rules) the generator ends in the logged state at
    // draw 161,406 and all records of the world equal the game's. Without given lists the build takes regs 3, 2 and 5 from the lists dump 5
    // stored on the reg 83 final day (B5 C8) and draws reg 2 again: regs 2, 3 and 5 are the game's in order. Reg 91 follows the game's
    // super cup table since B5 C29 (the cup runner-up when the champion won the cup), so no record differs in sides; the 8 inexact lists
    // are the tie children of reg 2 (the game keeps a list on each child, the model only the records). The cup sort's team keys use the
    // game's squads of that step.
    eq("build_given_end_state", 48, -1); eq("build_given_records_differ", 48, -1);
    le("build_lists_inexact", 8, 48, 1); le("build_sides_wrong", 0, 48, 1);
  }
  if (std::getenv("PES_DRIFT"))
    for (auto& [k, s] : g_stat) std::printf("%-22s pairs %2d equal %2d mismatches %ld  %s\n", k.c_str(), s.pairs, s.equal, s.total, s.first.c_str());
  return fails ? 1 : 0;
}
