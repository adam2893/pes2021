// Five-season gap audit of the Master League model (guide track C). AUDIT ONLY: nothing here changes simulation
// behaviour. One early season-1 EditData dump is loaded; from it the day driver (run_day), the 1 July season switch,
// the season build and the preseason deal model run for several seasons with nothing from later dumps, logs or RNG
// states. The only inputs are the start dump, the exe's tables and a fixed generator seed.
//
// The seasons run through the production driver (ml/season_run.h run_until: stop at 1 July, run_season_switch and run_season_build, then
// run_preseason_day for the window days 1 July to 31 August); this file only observes its stages. Match results are the model's stand-in
// generator (approximate).
//
// It prints invariant counts, realism numbers and the first day each invariant broke. It fails (exit 3) when the run stops (an exception or a
// date that does not advance) and (exit 4) when a structural invariant breaks (kHardInvariants: 0 in the game's dumps); every other finding is
// reported only. It is a separate ctest target (audit_five_seasons), not an exact replay. Skips (77) without PES_DATA / PES_PRIVATE.
//   PES_AUDIT_STATE   write per-stage world and generator hashes to this file (regression protection; see state_out)
//   PES_AUDIT_FORCE_ABORT=1 throw before the first day step (checks that an aborted run fails)
//   PES_AUDIT_START   start dump relative to PES_PRIVATE (default probe38/edit38_1.bin)
//   PES_AUDIT_SEASONS season switches to run (default 5)
//   PES_AUDIT_USER    cpu (default: the user club is flagged as a CPU club) or idle (kept as the user club, nobody drives it)
//   PES_AUDIT_SCENES  the unattended manager's answers in the story scenes, see scene_policy; prints every scene and what the career has after it
//   PES_AUDIT_POSTS   what the unattended manager does about his posts (ml/manager_automation.h): unset: every offer passes and a dismissal is only
//                     reported; dismissal: it is carried out and he takes the first club on the last day; every: he takes every offer of another club
//                     and national teams too. A change of post is printed, a run in which no club offers him a post stops (exit 3).
//   PES_AUDIT_SAVES=<folder> and PES_AUDIT_SAVES_CHECK=<folder>: every stop saved to files, and carried on from them in another process (audit_saves.h)
//   PES_AUDIT_COMMANDS=<file>: the career as the commands typed into the program, with its fingerprint at every stop (typed_commands.h)
//   PES_AUDIT_METRICS write the metrics as `key<TAB>value` lines (sorted) to this file: per season invariant counts, competition family
//                     status, realism numbers (diff two files with src/tools/audit_diff.py)
//   PES_AUDIT_STRICT_FAMILIES=1 make the competition family check a hard failure (exit 2); by default it only reports into the metrics
//   PES_AUDIT_SLOTS=1 print the CL / EL slot rows that stay empty at each build (source regulation, position, reason)
//   PES_AUDIT_DBG=1 print the first details of some invariant breaks (invalid loan owner)
//   PES_AUDIT_REGINFO print the regulation table facts of the start dump and stop
//   PES_AUDIT_REFS    colon-separated dumps (relative to PES_PRIVATE): print their snapshot only, no run ("list" mode)
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <fstream>
#include <iterator>
#include <map>
#include <set>
#include <stdexcept>
#include <sstream>
#include <string>
#include <type_traits>
#include <vector>

#include "competition/standings.h"
#include "ml/calendar.h"
#include "ml/exhibition_sides.h"
#include "ml/manager_automation.h"
#include "ml/ml_day.h"
#include "ml/objectives_cycle.h"
#include "ml/regulation_queries.h"
#include "ml/scene_automation.h"
#include "ml/squad.h"
#include "ml/world_state.h"
#include "audit_core.h"
#include "audit_saves.h"
#include "audit_script.h"
#include "typed_commands.h"
#include "ml/season_build.h"
#include "ml/season_run.h"
#include "ml/rating_metrics.h"
#include "ml/transfer_metrics.h"
#include "pc/career_files.h"
#include "pc/construct_world.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"
#include "pc/probe_layers.h"
#include "team/rating.h"
#include "ml/world_save.h"
#include "vfs/vfs.h"

using namespace pes::ml;
static const uint32_t kInv = pes::competition::kInvalidTeamHandle;

static std::vector<uint8_t> slurp(const std::string& p) {
  std::ifstream f(p, std::ios::binary);
  return std::vector<uint8_t>((std::istreambuf_iterator<char>(f)), {});
}
static bool is_club(const Team& t) { return is_club_team(t); }  // the exhibition sides (kind 0x7B) hold 23 club players on loan to them: not a second roster
// Free-pool ledger (diagnostic): after every state change of the driver, each record that changed between "free pool" (in use, no club, not the youth
// state) and "at a club" is counted by direction, calendar month of the step and whether the record was reset (age fell: a regen) on the way.
// Keys: pool_in.<kind>.m<month> (club -> pool), pool_out.<kind>.m<month> (pool -> club), kind = move | reset; reset_stay.pool / reset_stay.club (reset, side unchanged),
// to_youth (pool -> youth state), from_youth. Totals are emitted per season at the season end (S<y>.end.led.*).
// Detail (PES_AUDIT_POOL_DETAIL=1 only, so the gate metrics do not change; A7 item 3): every pool entry and exit by cause, age band and
// month, keys x.<in|out>.<cause>.<band>.m<month>; in causes move (from a club), reset (from a club, regenerated), youth, new (record
// came into use); out causes move, reset, youth, gone (record went out of use); the band is the age after an entry and before an exit.
// x.cross.<from>_<to>.m<month>: a record that stays in the pool and changes band without a reset (ageing); x.reset_stay.<from>_<to>.
struct Ledger {
  std::vector<uint8_t> pool, club, youth, used;
  std::vector<int16_t> age;
  std::map<std::string, size_t> n, x;
  bool ready = false;
  bool detail = [] { const char* e = std::getenv("PES_AUDIT_POOL_DETAIL"); return e && *e == '1'; }();
  static const char* band(int a) { return a < 21 ? "u21" : a < 25 ? "21_24" : a < 30 ? "25_29" : "30p"; }
  void step(const World& w) {
    const size_t N = w.players.size();
    std::vector<uint8_t> npool(N, 0), nclub(N, 0), nyouth(N, 0);
    std::vector<int16_t> nage(N, 0);
    for (const Team& tm : w.teams)
      if (is_club(tm)) for (uint32_t idx : tm.roster) if (idx < N) nclub[idx] = 1;
    std::vector<uint8_t> nused(N, 0);
    for (size_t i = 0; i < N; ++i) {
      nage[i] = int16_t(w.players[i].age);
      nused[i] = i < w.dev.size() && w.dev[i].present;
      if (nused[i] && !nclub[i]) { if ((w.players[i].w13c & 0xF) == 3) nyouth[i] = 1; else npool[i] = 1; }
    }
    if (ready && pool.size() == N) {
      const std::string m = "m" + std::to_string(w.date >> 16 & 0xFF);
      for (size_t i = 0; i < N && detail; ++i) {
        const bool reset = nage[i] < age[i];
        const char* cause = nullptr;
        if (npool[i] && !pool[i]) cause = club[i] ? (reset ? "reset" : "move") : youth[i] ? "youth" : !used[i] ? "new" : "other";
        if (cause) { ++x[std::string("in.") + cause + "." + band(nage[i]) + "." + m]; continue; }
        if (pool[i] && !npool[i]) cause = nclub[i] ? (reset ? "reset" : "move") : nyouth[i] ? "youth" : !nused[i] ? "gone" : "other";
        if (cause) { ++x[std::string("out.") + cause + "." + band(age[i]) + "." + m]; continue; }
        if (pool[i] && npool[i] && std::string(band(age[i])) != band(nage[i]))
          ++x[std::string(reset ? "reset_stay." : "cross.") + band(age[i]) + "_" + band(nage[i]) + "." + m];
      }
      for (size_t i = 0; i < N; ++i) {
        const bool reset = nage[i] < age[i];
        if (npool[i] && club[i]) ++n[std::string("pool_in.") + (reset ? "reset." : "move.") + m];
        else if (nclub[i] && pool[i]) ++n[std::string("pool_out.") + (reset ? "reset." : "move.") + m];
        else if (npool[i] && pool[i] && reset) ++n["reset_stay.pool"];
        else if (nclub[i] && club[i] && reset) ++n["reset_stay.club"];
        else if (nyouth[i] && pool[i]) ++n["to_youth"];
        else if (npool[i] && youth[i]) ++n["from_youth"];
        else if (nyouth[i] && club[i]) ++n["club_to_youth"];
      }
    }
    pool = std::move(npool); club = std::move(nclub); youth = std::move(nyouth); age = std::move(nage); used = std::move(nused);
    ready = true;
  }
};
// Everything one run_audit call owns that outlives a function: reset on entry (`S = {}`), so the audit can run more than once per process
// (save/load continuation, repeated careers). A member added here is reset with the rest.
static void fold_plans(const std::vector<AgentPlanEntry>& v, std::map<std::string, size_t>& fn, std::map<std::string, std::set<uint32_t>>& fnu) {
  for (const AgentPlanEntry& e : v) {
    if (e.seller != kInv) continue;
    const int m = int(e.date >> 16 & 0xFF), d = int(e.date >> 24);
    const std::string win = m == 1 ? "jan" : m == 7 && d == 1 ? "jul1" : "summer";
    const std::string band = e.age < 18 ? "u18" : e.age < 21 ? "18_20" : "21p";
    const char* what = e.outcome == 0 ? "planned" : e.outcome == 1 ? "refused" : "executed";
    const std::string st = e.state == 0xFF ? "any" : "s" + std::to_string(e.state);
    if (e.outcome != 2) { ++fn[win + "." + band + "." + st + ".planned_all"]; fnu[win + "." + band + ".planned"].insert(e.player); }
    ++fn[win + "." + band + "." + st + "." + what];
    if (e.outcome == 2) fnu[win + "." + band + ".executed"].insert(e.player);
    if (e.outcome != 2) ++fn["kind." + std::to_string(e.plan_kind) + ".p" + std::to_string(e.process) + "." + band];
  }
}
struct AuditRunState {
  std::string overdue_note;
  uint32_t user_handle = 0xFFFFFFFFu;  // the dump's user club (the audit may have flagged it as a CPU club)
  std::map<std::string, std::string> metrics;  // machine-readable metrics, see mput
  Ledger ledger;
  // A7 item 3 recruitment funnel (PES_AUDIT_POOL_DETAIL=1 only): the agents' PlanTransfer calls and executed deals whose player had no club
  // when planned (seller none), keys fn.<window>.<age band>.<state>.<planned|refused|executed> as events, fnu.* as unique players per season;
  // fn.kind.<plan_kind>.p<process>.<age band>: planned events by plan kind and search process. Window: jan (1 January and 2-31 January),
  // jul1 (the switch day), summer (2 July - 31 August).
  std::map<std::string, size_t> fn;
  std::map<std::string, std::set<uint32_t>> fnu;
  std::map<std::string, std::string> hard_breaks;  // invariant -> first date it was broken (run mode only)
  bool run_mode = false;  // set once the run starts: list mode (the game's own dumps) does not record hard breaks
  std::map<int, std::vector<uint32_t>> prev_lists;  // entrant lists at the previous season end
  std::ofstream state_file;  // PES_AUDIT_STATE, opened on first use
  std::ofstream objlog;      // PES_AUDIT_OBJLOG, opened on first use
  size_t removal_total = 0, removal_differ = 0;  // PES_AUDIT_REMOVALS
  size_t station_max_contracts = 0;  // FC1: the largest station population at any checkpoint
  uint32_t station_max_serial = 0;
};
static AuditRunState S;
// ---- machine-readable metrics ------------------------------------------------------------------------------------
// Keys: S<season start year>.<stage>.<what>; stage end (1 July, before the switch), build, oct (1 Oct), feb (5 Feb), switch, fam, ctr, run.
static void mput(const std::string& k, const std::string& v) { S.metrics[k] = v; }
static void mput(const std::string& k, const char* v) { S.metrics[k] = v; }
template <class T, std::enable_if_t<std::is_arithmetic_v<T>, int> = 0>
static void mput(const std::string& k, T v) {
  char b[48];
  if constexpr (std::is_integral_v<T>) std::snprintf(b, sizeof b, "%lld", static_cast<long long>(v));
  else std::snprintf(b, sizeof b, "%.4f", static_cast<double>(v));
  S.metrics[k] = b;
}
static void write_metrics() {
  const char* path = std::getenv("PES_AUDIT_METRICS");
  if (!path || !*path) return;
  std::ofstream f(path, std::ios::trunc);
  for (const auto& [k, v] : S.metrics) f << k << '\t' << v << '\n';
}
constexpr uint32_t kSecondSeed = 0x2F3D2;  // the audits' seed of the game's second generator

// PES_AUDIT_SCENES=<answer>[,<scene>:<answer>...]: the answers of the unattended manager in the story scenes; unset: the first one everywhere.
static SceneAnswer scene_policy() {
  const char* spec = std::getenv("PES_AUDIT_SCENES");
  if (!spec) return first_answer();
  int otherwise = 0;
  std::map<int, int> by_scene;
  std::istringstream in(spec);
  for (std::string item; std::getline(in, item, ',');) {
    const size_t colon = item.find(':');
    if (colon == std::string::npos) otherwise = std::stoi(item);
    else by_scene[std::stoi(item.substr(0, colon))] = std::stoi(item.substr(colon + 1));
  }
  mput("run.scene_answers", std::string(spec));
  return scripted_answers(by_scene, otherwise);
}

static ManagerPolicy posts_policy() {
  const char* spec = std::getenv("PES_AUDIT_POSTS");
  if (!spec) return {};
  mput("run.posts", std::string(spec));
  if (std::string(spec) == "dismissal") return job_changes();
  if (std::string(spec) == "every") return every_offer();
  throw std::invalid_argument(std::string("PES_AUDIT_POSTS: ") + spec);
}

static std::string ds(uint32_t d) {
  char b[32];
  std::snprintf(b, sizeof b, "%04u-%02u-%02u", d & 0xFFFF, d >> 16 & 0xFF, d >> 24);
  return b;
}

// ---- distributions ---------------------------------------------------------------------------------------------
struct Dist {
  size_t n = 0;
  double mean = 0;
  int mn = 0, p10 = 0, med = 0, p90 = 0, mx = 0;
};
static Dist dist(std::vector<int> v) {
  Dist d;
  d.n = v.size();
  if (v.empty()) return d;
  std::sort(v.begin(), v.end());
  double s = 0;
  for (int x : v) s += x;
  d.mean = s / double(v.size());
  auto at = [&](double q) { return v[size_t(q * double(v.size() - 1))]; };
  d.mn = v.front(); d.p10 = at(0.1); d.med = at(0.5); d.p90 = at(0.9); d.mx = v.back();
  return d;
}
static std::string dstr(const Dist& d) {
  char b[160];
  std::snprintf(b, sizeof b, "n=%zu mean=%.2f min=%d p10=%d med=%d p90=%d max=%d", d.n, d.mean, d.mn, d.p10, d.med, d.p90, d.mx);
  return b;
}

// ---- snapshot --------------------------------------------------------------------------------------------------
struct Snap {
  uint32_t date = 0;
  uint32_t smallest = 0xFFFFFFFFu;
  size_t slots = 0;
  size_t clubs = 0, in_use = 0, rostered = 0, free_pool = 0, under18 = 0, under11 = 0;
  Dist squad, age, rating, team_rating, wage_bill, wage, budget;
  double rich_rating = 0, poor_rating = 0;  // mean team rating of the richest and the poorest fifth of the clubs by transfer budget (transfer/club_money.h)
  std::vector<int32_t> club_of;   // per player index: club team index or -1
  std::vector<uint8_t> on_loan;   // loan_end set
  std::vector<int> age_of;
  std::map<std::string, size_t> contract;  // club players of the active clubs by contract end: m<month>.y<year - date's year> (y9 = beyond), none
};

static int rating_of(const World& w, const DevelopmentTables& t, uint32_t idx) {
  std::array<int32_t, pes::team::kGetters> g;
  std::copy_n(w.dev[idx].f.begin(), g.size(), g.begin());
  return pes::team::player_rating(g, t.rating);
}

// The competing clubs: club teams that appear in a match record of the start world.
static std::set<uint32_t> competing_clubs(const World& w) {
  std::set<uint32_t> s;
  for (const Match& m : w.matches)
    for (uint32_t h : {m.home, m.away})
      if (const Team* tm = w.team_of(h)) if (is_club(*tm)) s.insert(h);
  return s;
}

static Snap take(const World& w, const DevelopmentTables& t, const std::set<uint32_t>& active) {
  Snap s;
  s.date = w.date;
  s.slots = w.players.size();
  s.club_of.assign(w.players.size(), -1);
  s.on_loan.assign(w.players.size(), 0);
  s.age_of.assign(w.players.size(), 0);
  std::vector<int> squad, ages, ratings, trs, bills, wages, budgets;
  std::vector<std::pair<int64_t, int>> money;  // (budget, team rating) of the clubs that have a budget
  for (size_t k = 0; k < w.teams.size(); ++k) {
    const Team& tm = w.teams[k];
    if (!is_club(tm)) continue;
    for (uint32_t idx : tm.roster)
      if (idx < w.players.size() && s.club_of[idx] < 0) s.club_of[idx] = int32_t(k);
    if (!active.count(tm.handle)) continue;
    ++s.clubs;
    if (squad.empty() || int(tm.roster.size()) < *std::min_element(squad.begin(), squad.end())) s.smallest = tm.handle;
    squad.push_back(int(tm.roster.size()));
    s.under18 += tm.roster.size() < 18;
    s.under11 += tm.roster.size() < 11;
    std::vector<uint8_t> r;
    int64_t bill = 0;
    for (uint32_t idx : tm.roster) {
      if (idx >= w.players.size() || idx >= w.dev.size()) continue;
      const int v = rating_of(w, t, idx);
      r.push_back(uint8_t(v));
      ratings.push_back(v);
      ages.push_back(w.players[idx].age);
      wages.push_back(w.players[idx].wage);
      bill += w.players[idx].wage;
      {
        const Player& cp = w.players[idx];
        ++s.contract[cp.contract_year == 0 ? std::string("none") : "m" + std::to_string(cp.contract_month) + ".y" + std::to_string(std::clamp(cp.contract_year - int(w.date & 0xFFFF), -1, 9))];
      }
    }
    if (!r.empty()) trs.push_back(pes::team::team_rating(r));
    if (!r.empty() && tm.cpu_budget >= 0) { budgets.push_back(int(std::min<int64_t>(tm.cpu_budget, INT32_MAX))); money.push_back({tm.cpu_budget, trs.back()}); }
    bills.push_back(int(std::min<int64_t>(bill, INT32_MAX)));
  }
  for (size_t i = 0; i < w.players.size(); ++i) {
    s.on_loan[i] = w.players[i].loan_end != 0;
    s.age_of[i] = w.players[i].age;
    if (i < w.dev.size() && w.dev[i].present) {
      ++s.in_use;
      if (s.club_of[i] >= 0) ++s.rostered;
      else if ((w.players[i].w13c & 0xF) != 3) ++s.free_pool;  // state 3 = the youth pool, not a free agent
    }
  }
  s.squad = dist(squad); s.age = dist(ages); s.rating = dist(ratings); s.team_rating = dist(trs);
  s.wage_bill = dist(bills); s.wage = dist(wages); s.budget = dist(budgets);
  if (money.size() >= 10) {
    std::sort(money.begin(), money.end());
    const size_t k = money.size() / 5;
    for (size_t i = 0; i < k; ++i) { s.poor_rating += money[i].second; s.rich_rating += money[money.size() - 1 - i].second; }
    s.poor_rating /= double(k); s.rich_rating /= double(k);
  }
  return s;
}

static void print_snap(const char* label, const Snap& s) {
  std::printf("[%s %s] clubs %zu, records in use %zu, rostered %zu, free pool (not youth) %zu, squads under 18: %zu, under 11: %zu\n", label, ds(s.date).c_str(),
              s.clubs, s.in_use, s.rostered, s.free_pool, s.under18, s.under11);
  std::printf("   smallest squad belongs to %s\n", s.smallest == S.user_handle ? "the dump's user club" : "another club");
  std::printf("   squad size %s\n   age %s\n   player rating %s\n   team rating %s\n   club wage bill %s\n   wage %s\n", dstr(s.squad).c_str(),
              dstr(s.age).c_str(), dstr(s.rating).c_str(), dstr(s.team_rating).c_str(), dstr(s.wage_bill).c_str(), dstr(s.wage).c_str());
}

static void emit_snap(const std::string& p, const Snap& s) {
  mput(p + ".clubs", s.clubs); mput(p + ".records_in_use", s.in_use); mput(p + ".rostered", s.rostered); mput(p + ".free_pool", s.free_pool);
  mput(p + ".cap.slots", s.slots); mput(p + ".cap.free_slots", s.slots - s.in_use);
  mput(p + ".squads_under_18", s.under18); mput(p + ".squads_under_11", s.under11);
  mput(p + ".squad_med", s.squad.med); mput(p + ".squad_min", s.squad.mn); mput(p + ".squad_max", s.squad.mx);
  mput(p + ".rating_mean", s.rating.mean); mput(p + ".rating_p10", s.rating.p10); mput(p + ".rating_p90", s.rating.p90);
  mput(p + ".team_rating_mean", s.team_rating.mean); mput(p + ".age_mean", s.age.mean);
  for (const auto& kv : s.contract) mput(p + ".contract." + kv.first, kv.second);
  mput(p + ".wage_bill_med", s.wage_bill.med); mput(p + ".wage_mean", s.wage.mean);
  if (s.budget.n) {  // transfer budgets of the CPU clubs (ours; the game's CPU clubs have none)
    mput(p + ".money.n", s.budget.n); mput(p + ".money.mean", s.budget.mean); mput(p + ".money.p10", s.budget.p10); mput(p + ".money.med", s.budget.med);
    mput(p + ".money.p90", s.budget.p90); mput(p + ".money.max", s.budget.mx); mput(p + ".money.rich_rating", s.rich_rating); mput(p + ".money.poor_rating", s.poor_rating);
  }
}

// Movement between two snapshots of the same world lineage (record index = player). A record reset to age 16 is a regen, not a move.
struct Moves { size_t club_change = 0, loan_out = 0, free_in = 0, released = 0, regen_reset = 0, new_records = 0; };
static Moves moves(const Snap& a, const Snap& b) {
  Moves m;
  for (size_t i = 0; i < b.club_of.size(); ++i) {
    if (i >= a.club_of.size()) { ++m.new_records; continue; }
    if (b.age_of[i] < a.age_of[i]) { ++m.regen_reset; continue; }
    const int32_t x = a.club_of[i], y = b.club_of[i];
    if (x >= 0 && y >= 0 && x != y) { ++m.club_change; m.loan_out += b.on_loan[i] && !a.on_loan[i]; }
    else if (x < 0 && y >= 0) ++m.free_in;
    else if (x >= 0 && y < 0) ++m.released;
  }
  return m;
}

static void print_moves(const char* label, const Moves& m) {
  std::printf("[%s] club changes %zu (of which new loans %zu), free signings %zu, released to free %zu, regen resets %zu, new records %zu\n", label,
              m.club_change, m.loan_out, m.free_in, m.released, m.regen_reset, m.new_records);
}

// The same measurements as src/tools/transfer_metrics makes on the game's dumps (docs/transfer-model-metrics.md): moves by kind, ages, buyer tiers, rating gaps.
static void emit_rows(const std::string& p, const pes::ml::transfer_metrics::Rows& rows) {
  for (const auto& [k, v] : rows) {
    if (v == double(static_cast<long long>(v))) mput(p + "." + k, static_cast<long long>(v));
    else mput(p + "." + k, v);
  }
}

static void emit_moves(const std::string& p, const Moves& m) {
  mput(p + ".club_changes", m.club_change); mput(p + ".new_loans", m.loan_out); mput(p + ".free_signings", m.free_in);
  mput(p + ".released", m.released); mput(p + ".regen_resets", m.regen_reset); mput(p + ".new_records", m.new_records);
}

// ---- invariants ------------------------------------------------------------------------------------------------
using Inv = std::map<std::string, size_t>;
// Structural invariants the run must keep (exit 4 otherwise): 0 in all six game dumps checked (probes 38, 42, 45, 47, 49, 51) and in the five-season
// baseline (engineering audit 2026-11-18), and none depends on a calibrated model. The others are reported only.
static const char* const kHardInvariants[] = {"player_twice_in_one_roster", "roster_ref_invalid_or_unused_record", "player_owned_by_more_than_one_club",
                                              "club_starter_slot_invalid_or_duplicate", "club_roster_above_40", "match_record_index_twice",
                                              "played_record_without_two_valid_teams", "played_record_negative_goals", "record_home_equals_away",
                                              // the club slot (+0x12C): recovered rule, 0 in six dumps (FINDINGS 2026-11-18, team membership fields)
                                              "dup_player_12c_differs_from_roster_club", "dup_player_12c_set_without_club"};
// pre_switch: the state at 1 July before the switch, where loans ending 30 June are due to return in the switch itself.
static Inv check_counts(const World& w, const MlTables& t, const std::set<uint32_t>& active, bool pre_switch);
static Inv check(const World& w, const MlTables& t, const std::set<uint32_t>& active, bool pre_switch = false) {
  Inv c = check_counts(w, t, active, pre_switch);
  if (S.run_mode)
    for (const char* k : kHardInvariants)
      if (c.count(k) && c.at(k) && !S.hard_breaks.count(k)) S.hard_breaks[k] = ds(w.date) + " (" + std::to_string(c.at(k)) + ")";
  return c;
}
static Inv check_counts(const World& w, const MlTables& t, const std::set<uint32_t>& active, bool pre_switch) {
  (void)t;
  Inv c;
  std::vector<int> owners(w.players.size(), 0);
  const int cy = int(w.date & 0xFFFF), cm = int(w.date >> 16 & 0xFF);
  for (const Team& tm : w.teams) {
    if (!is_club(tm)) continue;
    std::set<uint32_t> seen;
    const bool act = active.count(tm.handle) != 0;
    if (act && tm.roster.size() < 11) ++c["club_roster_below_11"];
    if (act && tm.roster.size() < 18) ++c["club_roster_below_18"];
    if (act && tm.roster.size() > 40) ++c["club_roster_above_40"];
    size_t bad_slot = 0;
    std::set<int> slot_seen;
    for (size_t k = 0; k < 11; ++k) {
      if (tm.slots[k] >= tm.roster.size()) ++bad_slot;
      else if (!slot_seen.insert(tm.slots[k]).second) ++bad_slot;
    }
    if (act && tm.roster.size() >= 11 && bad_slot) ++c["club_starter_slot_invalid_or_duplicate"];
    for (uint32_t idx : tm.roster) {
      if (!seen.insert(idx).second) ++c["player_twice_in_one_roster"];
      if (idx >= w.players.size() || idx >= w.dev.size() || !w.dev[idx].present) { ++c["roster_ref_invalid_or_unused_record"]; continue; }
      ++owners[idx];
      const Player& p = w.players[idx];
      if (!p.loan_end) {
        if (p.contract_year == 0) ++c["rostered_without_contract"];
        else {
          if (p.contract_month != 1 && p.contract_month != 8) ++c["contract_month_not_1_or_8"];
          const bool expired = p.contract_year < cy || (p.contract_year == cy && ((p.contract_month == 8 && cm >= 9) || (p.contract_month == 1 && cm >= 2)));
          if (expired) ++c["contract_expired_still_held"];
          if (p.contract_year > cy + 8) ++c["contract_more_than_8_years"];
        }
        if (p.club164 != tm.handle) ++c["owner_field_not_current_club"];
      } else {
        const Team* ow = w.team_of(p.loan_owner);
        if (!ow || !is_club(*ow)) { ++c["loan_owner_invalid"]; if (std::getenv("PES_AUDIT_DBG")) std::printf("DBG invalid owner: loan_owner 0x%X (team %s kind %d non_club %d) holder 0x%X end %s age %d\n", p.loan_owner, ow ? "found" : "null", ow ? ow->kind : -1, ow ? int(ow->non_club) : -1, tm.handle, ds(p.loan_end).c_str(), p.age); }
        else if (ow->handle == tm.handle) ++c["loan_owner_is_holder"];
        const uint32_t key = (p.loan_end & 0xFFFF) << 16 | (p.loan_end >> 16 & 0xFF) << 8 | p.loan_end >> 24;
        const uint32_t now = (w.date & 0xFFFF) << 16 | (w.date >> 16 & 0xFF) << 8 | w.date >> 24;
        if (key < now && !pre_switch) ++c["loan_overdue_not_returned"];
      }
      if (p.wage <= 0) ++c["rostered_wage_zero_or_negative"];
      if (p.age < 14 || p.age > 50) ++c["rostered_age_outside_14_50"];
    }
  }
  for (size_t i = 0; i < owners.size(); ++i) if (owners[i] > 1) ++c["player_owned_by_more_than_one_club"];
  // Duplicated representations (engineering audit 2026-11-18, sections 5.1 to 5.3). Report only: the game's semantics of +0x12C and of the raw squad refs
  // are not verified, so these counts say where copies differ, not that either copy is wrong.
  for (const Team& tm : w.teams) {
    // The raw squad refs are no longer a separate copy (squad_ref forms them from the roster; FINDINGS 2026-11-18), so
    // dup_club_squad_refs_differ_from_roster is gone.
    if (is_club(tm))  // loanees too: the game's slot 0 is the holding club (MLTransfer_Player_AddToTeam; six dumps, 0 exceptions)
      for (uint32_t idx : tm.roster)
        if (idx < w.players.size() && w.players[idx].team0 != tm.handle) ++c["dup_player_12c_differs_from_roster_club"];
    if (tm.kind == 0x7B && !tm.roster.empty()) {
      std::set<int> s;
      for (size_t k = 0; k < 11; ++k) if (tm.slots[k] < tm.roster.size()) s.insert(tm.slots[k]);
      if (s.size() < 11) ++c["dup_exhibition_side_slot_map_invalid"];
    }
  }
  // A player's values the World holds twice (S1e: the age copy stood still from a career's start on, and nobody saw it).
  for (size_t i = 0; i < w.players.size() && i < w.dev.size(); ++i) {
    const Player& p = w.players[i];
    const auto& d = w.dev[i];
    if (!d.present) continue;
    if (d.f[0x2D] != p.age) ++c["dup_player_age_differs"];
    if (d.state != int(p.w13c & 0xF)) ++c["dup_player_state_differs"];
    if (p.f13c != (p.w13c >> 6 & 0xFFF)) ++c["dup_player_f13c_differs"];
    if (p.morale != int(p.w13c >> 18 & 0x7F)) ++c["dup_player_morale_differs"];
    if (p.age_adj != int(int32_t(p.growth << 4) >> 28)) ++c["dup_player_age_adjustment_differs"];
  }
  {
    std::vector<uint8_t> at_club(w.players.size(), 0);
    for (const Team& tm : w.teams) if (is_club(tm)) for (uint32_t idx : tm.roster) if (idx < at_club.size()) at_club[idx] = 1;
    for (size_t i = 0; i < w.players.size() && i < w.dev.size(); ++i)  // a clubless record holds the invalid handle in slot 0 (six dumps, 0 exceptions)
      if (w.dev[i].present && !at_club[i] && w.players[i].team0 != 0xFFFFFFFFu) {
        ++c["dup_player_12c_set_without_club"];
        if (std::getenv("PES_AUDIT_DUP12C")) {  // diagnostic: the offending record
          const Player& p = w.players[i];
          std::printf("   [dup12c] %08x idx %zu team0 %u age %d contract %d/%d loan_end %08x loan_owner %u w13c %08x\n", w.date, i, p.team0 >> 14, p.age,
                      p.contract_year, p.contract_month, p.loan_end, p.loan_owner >> 14, p.w13c);
          if (const Team* t0 = w.team_of(p.team0)) std::printf("   [dup12c] club %u roster %zu\n", t0->handle >> 14, t0->roster.size());
        }
      }
  }
  for (size_t i = 0; i < w.players.size() && i < w.dev.size(); ++i) {
    if (!w.dev[i].present) continue;
    const Player& p = w.players[i];
    if (uint32_t(p.morale) != (p.w13c >> 18 & 0x7F)) ++c["dup_morale_differs_from_13c_bits18"];
    if (p.f13c != (p.w13c >> 6 & 0xFFF)) ++c["dup_f13c_differs_from_13c_bits6"];
    if (uint32_t(w.dev[i].state) != (p.w13c & 0xF)) ++c["dup_dev_state_differs_from_13c_bits0"];
  }
  // Match records.
  std::map<uint32_t, int> rec_seen;
  const int64_t today = day_number(w.date);
  for (const Match& m : w.matches) {
    if (!rec_seen.emplace(m.record, 1).second) ++c["match_record_index_twice"];
    const bool done = m.played || m.recorded;
    const bool teams = w.team_of(m.home) && w.team_of(m.away);
    if (done && !teams) ++c["played_record_without_two_valid_teams"];
    if (done && (m.goals.home < 0 || m.goals.away < 0)) ++c["played_record_negative_goals"];
    if (done && m.home == m.away) ++c["record_home_equals_away"];
    if (teams) {
      const Team *h = w.team_of(m.home), *a = w.team_of(m.away);
      // The two exhibition sides hold a squad for the weeks around their match only (ml/exhibition_sides.h), so an empty one says nothing once it is played.
      const auto short_side = [&](const Team& x) { return x.roster.size() < 11 && !(done && (x.handle >> 14 == kOldBoys || x.handle >> 14 == kWorldSelection)); };
      if (short_side(*h) || short_side(*a)) {
        ++c[done ? "played_record_with_a_side_below_11_players" : "unplayed_record_with_a_side_below_11_players"];
        c["reg_" + std::to_string(m.reg) + (done ? "_played_side_below_11" : "_unplayed_side_below_11")]++;
      }
    }
    if (!done && teams && has_date(m.date) && day_number(m.date) < today) {
      ++c["overdue_unplayed_record"];
      if (!S.overdue_note.empty()) continue;
      char b[160];
      std::snprintf(b, sizeof b, "first overdue record: reg %d round 0x%X dated %s, sides' rosters %zu / %zu", m.reg, m.round, ds(m.date).c_str(), w.team_of(m.home)->roster.size(), w.team_of(m.away)->roster.size());
      S.overdue_note = b;
    }
    if (!done && teams && !has_date(m.date)) ++c["unplayed_record_without_date"];
  }
  // User club and its finance.
  const Team* u = w.user_team();
  if (u) {
    if (u->roster.size() < 18) ++c["user_club_roster_below_18"];
    if (u->roster.size() < 11) ++c["user_club_roster_below_11"];
    const auto& f = w.finance;
    if (f.loaded) {
      if (f.transfer < 0) ++c["user_transfer_budget_negative"];
      if (f.wage < 0) ++c["user_wage_budget_negative"];
      if (f.transfer == INT32_MAX || f.transfer == INT32_MIN || f.wage == INT32_MAX || f.wage == INT32_MIN) ++c["user_budget_at_int32_limit"];
    }
  }
  return c;
}

// Competition completion at a season end: records dated in [from, to) without a result.
struct Comp {
  size_t records = 0, played = 0, unplayed = 0, unfilled = 0, undated = 0, stale = 0;
  std::set<int> regs, regs_incomplete;
};
static Comp completion(const World& w, int64_t from, int64_t to) {
  Comp c;
  for (const Match& m : w.matches) {
    const bool done = m.played || m.recorded;
    if (!has_date(m.date)) { if (!done) { ++c.undated; c.regs_incomplete.insert(m.reg); } continue; }
    const int64_t d = day_number(m.date);
    if (d >= to) continue;
    if (d < from) { if (!done) { ++c.stale; c.regs_incomplete.insert(m.reg); } continue; }
    ++c.records;
    c.regs.insert(m.reg);
    if (done) { ++c.played; continue; }
    ++(w.team_of(m.home) && w.team_of(m.away) ? c.unplayed : c.unfilled);
    c.regs_incomplete.insert(m.reg);
  }
  return c;
}
static std::string regs_str(const std::set<int>& s) {
  std::string r;
  for (int x : s) r += (r.empty() ? "" : ",") + std::to_string(x);
  return r.empty() ? "-" : r;
}

// Goal rate and home win share over league-like regulations (>= 30 records, all single-tag 2) inside a window.
struct MStat { size_t n = 0, model = 0, home_win = 0, draw = 0; long goals = 0; };
static MStat match_stats(const World& w, int64_t from, int64_t to) {
  std::map<int, std::vector<const Match*>> by;
  std::map<int, size_t> total;
  for (const Match& m : w.matches) {
    if (m.rules.leg != 2 || !has_date(m.date)) continue;
    ++total[m.reg];
    const int64_t d = day_number(m.date);
    if (d < from || d >= to) continue;
    if ((m.played || m.recorded) && w.team_of(m.home) && w.team_of(m.away)) by[m.reg].push_back(&m);
  }
  MStat s;
  for (const auto& [reg, v] : by) {
    if (total[reg] < 30 || v.size() < 30) continue;
    for (const Match* m : v) {
      ++s.n;
      s.model += m->played;
      s.goals += m->goals.home + m->goals.away;
      s.home_win += m->goals.home > m->goals.away;
      s.draw += m->goals.home == m->goals.away;
    }
  }
  return s;
}
static void emit_mstat(const std::string& p, const MStat& s) {
  mput(p + ".matches", s.n);
  mput(p + ".goals_per_match", s.n ? double(s.goals) / double(s.n) : 0.0);
  mput(p + ".home_win_share", s.n ? double(s.home_win) / double(s.n) : 0.0);
  mput(p + ".draw_share", s.n ? double(s.draw) / double(s.n) : 0.0);
}
static void print_mstat(const char* label, const MStat& s) {
  std::printf("[%s] league-like matches %zu (model-played %zu): goals per match %.2f, home win share %.3f, draw share %.3f\n", label, s.n, s.model,
              s.n ? double(s.goals) / double(s.n) : 0.0, s.n ? double(s.home_win) / double(s.n) : 0.0, s.n ? double(s.draw) / double(s.n) : 0.0);
}


// Records and list sizes per competition family (base regulation id; children (k << 10) | base are counted with their base).
static void print_families(const char* label, const World& w) {
  static const int fam[] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 15, 16, 34, 35, 105, 106, 107};
  std::string s;
  for (int f : fam) {
    size_t rec = 0, done = 0, kids = 0;
    std::set<int> ch;
    for (const Match& m : w.matches) {
      const int base = m.reg >= 1024 ? m.reg & 0x3FF : m.reg;
      if (base != f) continue;
      ++rec;
      done += m.played || m.recorded;
      if (m.reg >= 1024) ch.insert(m.reg);
    }
    kids = ch.size();
    const auto it = w.reg_teams.find(f);
    char b[96];
    std::snprintf(b, sizeof b, " %d:%zu/%zu(%zu ch,list %zu)", f, done, rec, kids, it == w.reg_teams.end() ? size_t(0) : it->second.size());
    s += b;
  }
  std::printf("[%s] competition families played/records:%s\n", label, s.c_str());
}


// ---- competition families ---------------------------------------------------------------------------------------
// Per season (records dated inside the season window): records created, all played, winner decided. Families are by base regulation id
// (children (k << 10) | base count with their base). The named continental ids are from the regulation table facts of the start dump
// (see PES_AUDIT_REGINFO and the report); the domestic split uses the regulation row's type (1 league, 3 knockout), its parent and
// CompetitionTables::year_turn_regs (calendar-year regulations). A family is EXPECTED in a season when it had records in the first season
// window (the dump's own season), except the World Cup families, which follow the calendar. (inferred: the audit's own rule)
struct FamStat { size_t records = 0, played = 0, finals_missing = 0; std::set<int> regs; };
static std::string family_of(const World& w, const CompetitionTables& t, int base) {
  switch (base) {
    case 1: return "cwc";
    case 2: return "cl_qual";
    case 3: return "cl_groups";
    case 4: return "cl_ko";
    case 5: return "el_groups";
    case 6: return "el_ko";
    case 7: return "super_cup_eu";
    case 8: case 9: case 10: return "libertadores";
    case 15: case 16: return "afc";
    case 34: case 35: return "world_cup";
    case 36: case 37: case 38: case 39: case 40: case 41: return "world_cup_qual";
    case 103: case 108: return "user_exhibition";
    case 105: case 106: case 107: return "icc";
    default: break;
  }
  const auto it = w.reg_words.find(base);
  if (it == w.reg_words.end()) return "other";
  const auto& r = it->second;
  const bool cal = std::find(t.year_turn_regs.begin(), t.year_turn_regs.end(), base) != t.year_turn_regs.end();
  if (r.type == 1) return r.w76 != -1 ? (cal ? "cal_playoff" : "playoff") : cal ? "cal_league" : "league";
  if (r.type == 3) return (r.w308 >> 23 & 0x3F) == 3 ? "super_cup_natl" : cal ? "cal_cup" : "cup";
  return "other";
}
// Families whose competition runs across 1 July (calendar-year leagues and cups, Libertadores, AFC): checked once a year just before the
// year turn instead of at the season end (the model frees the old year's records at 1 January).
static bool straddles(const std::string& f) { return f == "cal_league" || f == "cal_cup" || f == "cal_playoff" || f == "libertadores" || f == "afc"; }
// treat_today: records dated that day with both clubs present count as played (the step that is about to run plays them).
static std::map<std::string, FamStat> family_stats(const World& w, const CompetitionTables& t, int64_t from, int64_t to, uint32_t treat_today = 0) {
  std::map<std::string, FamStat> out;
  std::map<int, bool> final_done;  // base reg of type 3 -> a played final (round 0x35) exists
  for (const Match& m : w.matches) {
    if (!has_date(m.date)) continue;
    const int64_t d = day_number(m.date);
    if (d < from || d >= to) continue;
    const int base = m.reg >= 1024 ? m.reg & 0x3FF : m.reg;
    FamStat& f = out[family_of(w, t, base)];
    const bool done = m.played || m.recorded || (treat_today && m.date == treat_today && w.team_of(m.home) && w.team_of(m.away));
    ++f.records;
    f.played += done;
    f.regs.insert(base);
    const auto it = w.reg_words.find(base);
    if (it != w.reg_words.end() && it->second.type == 3) final_done[base] = final_done[base] || (m.round == 0x35 && done);
  }
  for (const auto& [base, ok] : final_done) if (!ok) ++out[family_of(w, t, base)].finals_missing;
  return out;
}
// Emits <pfx>.fam.<name>.{expected,records,played,finals_missing,status} and <pfx>.fam.failures; returns the failure count.
static size_t emit_families(const std::string& pfx, int season_end_year, bool calendar, const World& w, const CompetitionTables& t, int64_t from, int64_t to,
                            std::set<std::string>& expected_ever, uint32_t treat_today = 0) {
  static const char* const all[] = {"cwc", "cl_qual", "cl_groups", "cl_ko", "el_groups", "el_ko", "super_cup_eu", "libertadores", "afc", "world_cup", "world_cup_qual",
                                    "user_exhibition", "icc", "league", "cal_league", "cup", "cal_cup", "super_cup_natl", "playoff", "cal_playoff", "other"};
  const auto st = family_stats(w, t, from, to, treat_today);
  // The first window with records of this kind: a career that begins in July has no calendar-year competition in its first calendar year.
  if (expected_ever.empty()) for (const auto& [k, v] : st) if (v.records && straddles(k) == calendar) expected_ever.insert(k);
  size_t fail = 0;
  for (const char* name : all) {
    const auto it = st.find(name);
    const FamStat f = it == st.end() ? FamStat{} : it->second;
    const std::string n = name;
    if (straddles(n) != calendar) continue;
    bool expected = expected_ever.count(n) != 0;
    if (n == "world_cup" && !calendar) expected = season_end_year % 4 == 3 && season_end_year >= 2023;  // the tournament is in Nov-Dec 2022 / 2026 / 2030 ...
    // The qualifiers (include key 11, built on 5 August 2020 / 2024 / 2028 ...) play from September of the build year to July of the next: the seasons ending 2021, 2025, 2029 ...
    if (n == "world_cup_qual" && !calendar) expected = season_end_year % 4 == 1 && season_end_year >= 2021;
    // The user club's friendly of 29 June (reg 103); reg 108 only if the club won the Club World Cup. A club outside the August-to-May zone plays in December.
    if (n == "user_exhibition") {
      const auto u = std::find_if(w.teams.begin(), w.teams.end(), [](const Team& x) { return x.user; });
      expected = u != w.teams.end() && icc_eligible(w, t, u->handle);
    }
    const char* status = !expected ? "n/a" : !f.records ? "not_created" : f.played < f.records ? "unplayed" : f.finals_missing ? "no_winner" : "ok";
    if (expected && std::string(status) != "ok") ++fail;
    const std::string k = pfx + ".fam." + n;
    mput(k + ".expected", int(expected)); mput(k + ".records", f.records); mput(k + ".played", f.played); mput(k + ".finals_missing", f.finals_missing);
    mput(k + ".status", status);
    if (expected && std::string(status) != "ok") std::printf("[families %s] %s: %s (records %zu, played %zu, finals missing %zu)\n", pfx.c_str(), name, status, f.records, f.played, f.finals_missing);
  }
  mput(pfx + ".fam.failures", fail);
  return fail;
}

// PES_AUDIT_STATE=<file>: per stage, the hash of every world component and the generator state (src/game/ml/world_state.h), one
// `stage<TAB>component<TAB>hash` line each. Two runs with equal files had identical worlds and generators at every stage.
static void players_out(const std::string& stage, const World& w);
// FC1 station health (docs/integrated-audit-criteria-2026-12-12.md section 3, item 2): the contract station and the tracker's held contracts
// at a checkpoint. Only for a World whose entries are known (a constructed career); a dump-loaded World emits nothing, so its metrics stay
// as they were. Report only: the integrity counts are findings to attribute, never a run failure.
static void emit_station(const std::string& stage, const World& w) {
  const UserDeals& d = w.deals;
  if (!d.entries_known) return;
  const std::string k = stage + ".station.";
  const ContractStation& st = d.station;
  std::map<std::string, size_t> n;
  for (const Contract& c : st.contracts) {
    ++n[c.kind == kContractPlayer ? "kind.player" : "kind.team"];
    ++n["status." + std::to_string(c.status)];
  }
  size_t deferred = 0;
  for (const auto& df : st.deferred) deferred += df.ids.size();
  mput(k + "contracts", st.contracts.size());
  for (const auto& [key, v] : n) mput(k + key, v);
  mput(k + "free_ids", st.free_ids.size());
  mput(k + "deferred_ids", deferred);
  mput(k + "max_id", st.max_id == kNoContract ? -1 : int(st.max_id));
  mput(k + "next_serial", st.next_serial);
  S.station_max_contracts = std::max(S.station_max_contracts, st.contracts.size());
  S.station_max_serial = std::max(S.station_max_serial, st.next_serial);
  mput("run.station.max_contracts", S.station_max_contracts);
  mput("run.station.max_next_serial", S.station_max_serial);
  // The held references: live / dead, and the kind each list must hold.
  std::set<uint16_t> referenced;
  size_t wrong_kind = 0;
  std::map<uint32_t, size_t> live_entries;  // player -> live entries
  auto walk = [&](const std::vector<ContractRef>& v, const char* name, bool entry) {
    size_t live_n = 0, dead_n = 0;
    for (const ContractRef& r : v) {
      const Contract* c = live(st, r);
      if (!c) { ++dead_n; continue; }
      ++live_n;
      referenced.insert(c->id);
      if (entry) {
        if (c->kind != kContractPlayer) ++wrong_kind;
        else ++live_entries[contract_player(*c)];
      } else if (c->kind != kContractTeam || c->loan_date == kDateInvalid) ++wrong_kind;
    }
    mput(stage + "." + name + ".live", live_n);
    mput(stage + "." + name + ".dead", dead_n);
  };
  walk(d.entries, "entries", true);
  walk(d.loaned_in, "loaned_in", false);
  walk(d.loaned_out, "loaned_out", false);
  mput(stage + ".refs.wrong_kind", wrong_kind);
  // Entries against the user squad: an orphan names a player neither in the squad nor on loan from the user club; a missing entry is a
  // squad player (not loaned in) without one.
  const Team* ut = w.user_team();
  const uint32_t uh = ut ? ut->handle : kInv;
  auto on_loan_from_user = [&](uint32_t p) { return p < w.players.size() && on_loan(w.players[p]) && w.players[p].loan_owner == uh && w.players[p].team0 != uh; };
  auto loaned_in = [&](uint32_t p) { return p < w.players.size() && on_loan(w.players[p]) && w.players[p].loan_owner != uh; };
  std::set<uint32_t> squad;
  if (ut) for (uint32_t p : ut->roster) squad.insert(p);
  size_t orphan = 0, duplicate = 0, missing = 0;
  for (const auto& [p, cnt] : live_entries) {
    if (cnt > 1) ++duplicate;
    if (squad.count(p) || on_loan_from_user(p)) continue;
    ++orphan;
    const Player* pl = p < w.players.size() ? &w.players[p] : nullptr;
    if (pl) std::printf("[%s] orphan entry: player %u, club %x, on loan %d (owner %x, end %x)\n", stage.c_str(), p, pl->team0, int(on_loan(*pl)), pl->loan_owner, pl->loan_end);
  }
  for (uint32_t p : squad) if (!loaned_in(p) && !live_entries.count(p)) ++missing;
  mput(stage + ".entries.orphan", orphan);
  mput(stage + ".entries.duplicate", duplicate);
  mput(stage + ".entries.missing", missing);
  // A registered contract nothing names: no live reference, no tracker round, no mode-0 / mode-1 queue entry, no agent-list round, no buy-out
  // option's held contract.
  for (const auto& list : d.lists) for (const TrackerSlot& sl : list) for (const Negotiation& ng : sl.negotiations) for (const Round& r : ng.rounds) referenced.insert(r.contract);
  for (const auto& l : d.agent_lists) for (const Negotiation& ng : l) for (const Round& r : ng.rounds) referenced.insert(r.contract);
  for (const auto& p : d.agent_posted) for (const Round& r : p.negotiation.rounds) referenced.insert(r.contract);  // A7 I3: list 4
  for (const auto& q : d.queued) referenced.insert(q.begin(), q.end());
  for (const auto& q : d.queued_b) referenced.insert(q.begin(), q.end());
  for (const Contract& c : st.contracts) if (c.buyout && c.buyout->held != kNoContract) referenced.insert(c.buyout->held);
  size_t unref = 0;
  for (const Contract& c : st.contracts) unref += !referenced.count(c.id);
  mput(k + "unreferenced", unref);
  std::printf("[%s] station %zu contracts (next serial %u), entries live %zu, orphan %zu, duplicate %zu, missing %zu, wrong kind %zu, unreferenced %zu\n",
              stage.c_str(), st.contracts.size(), st.next_serial, live_entries.size(), orphan, duplicate, missing, wrong_kind, unref);
}

static void state_out(const std::string& stage, const World& w, const pes::competition::Xorshift128& rng) {
  emit_station(stage, w);
  players_out(stage, w);
  const char* path = std::getenv("PES_AUDIT_STATE");
  if (!path) return;
  if (!S.state_file.is_open()) S.state_file.open(path);
  for (const auto& [k, v] : world_state::snapshot(w, rng)) S.state_file << stage << '\t' << k << '\t' << v << '\n';
  S.state_file.flush();
}
// PES_AUDIT_PLAYERS=<dir>: per stage, one line per record in use (<dir>/<stage>.tsv): record, club handle (or -1), starter (in the
// club's first 11 slots), state (+0x13C & 0xF), contract year and month, age, retirement flag, loan owner, wage, then the whole +0x13C
// word (hex), f13c and f149 (session 95: release attribution). For comparing two runs'
// player identities offline (free pool, renewals); no effect on the run.
// PES_AUDIT_DEV=<dir>: per stage, one line per record in use (<dir>/<stage>.tsv): record, training-table kind (-1 when not in the
// table), FNV-1a of the development sample's fields, of its category pairs, and the growth word. For tracing two runs' development and
// rating differences back to the records they start from (session 93, B10b); no effect on the run.
static void dev_out(const std::string& stage, const World& w) {
  const char* dir = std::getenv("PES_AUDIT_DEV");
  if (!dir) return;
  std::vector<int> kind(w.players.size(), -1);
  for (const auto& t : w.training)
    if ((t.ref >> 32) != 0 && (t.ref & 0xFFFF) < kind.size()) kind[t.ref & 0xFFFF] = t.kind;
  auto fnv = [](const void* p, size_t n) {
    uint64_t h = 1469598103934665603ull;
    for (size_t i = 0; i < n; ++i) { h ^= static_cast<const uint8_t*>(p)[i]; h *= 1099511628211ull; }
    return h;
  };
  std::ofstream f(std::string(dir) + "/" + stage + ".tsv");
  for (uint32_t idx = 0; idx < w.players.size() && idx < w.dev.size(); ++idx) {
    if (!w.dev[idx].present) continue;
    const auto& d = w.dev[idx];
    f << idx << '\t' << kind[idx] << '\t' << std::hex << fnv(d.f.data(), sizeof(d.f[0]) * d.f.size()) << '\t'
      << fnv(d.pairs.data(), sizeof(d.pairs)) << '\t' << w.players[idx].growth << std::dec << '\n';
  }
}
static void players_out(const std::string& stage, const World& w) {
  dev_out(stage, w);
  const char* dir = std::getenv("PES_AUDIT_PLAYERS");
  if (!dir) return;
  std::vector<int64_t> club(w.players.size(), -1);
  std::vector<uint8_t> starter(w.players.size(), 0);
  for (const Team& tm : w.teams) {
    if (!is_club(tm)) continue;
    for (uint32_t idx : tm.roster) if (idx < club.size() && club[idx] < 0) club[idx] = tm.handle;
    for (size_t k = 0; k < 11; ++k) if (tm.slots[k] < tm.roster.size() && tm.roster[tm.slots[k]] < starter.size()) starter[tm.roster[tm.slots[k]]] = 1;
  }
  std::ofstream f(std::string(dir) + "/" + stage + ".tsv");
  for (uint32_t idx = 0; idx < w.players.size(); ++idx) {
    if (!w.dev[idx].present) continue;
    const Player& p = w.players[idx];
    f << idx << '\t' << club[idx] << '\t' << int(starter[idx]) << '\t' << (p.w13c & 0xF) << '\t' << int(p.contract_year) << '\t' << int(p.contract_month) << '\t'
      << int(p.age) << '\t' << (p.w13c >> 26 & 1) << '\t' << p.loan_owner << '\t' << p.wage << '\t' << std::hex << p.w13c << std::dec << '\t'
      << p.f13c << '\t' << int(p.f149) << '\t' << int(p.cond) << '\t' << int(p.stamina) << '\t' << int(p.days_out) << '\t' << int(!on_loan(p)) << '\t'
      << int(p.f14a) << '\t' << std::hex << p.f148 << std::dec << '\n';
  }
}
static void emit_inv(const std::string& p, const Inv& c) {
  for (const auto& [k, v] : c) mput(p + ".inv." + k, v);
}

static void print_inv(const char* label, const Inv& c) {
  std::string s;
  for (const auto& [k, v] : c) s += "\n     " + k + " = " + std::to_string(v);
  std::printf("[%s] invariant counts%s\n", label, s.empty() ? ": none" : s.c_str());
  if (c.count("overdue_unplayed_record") && !S.overdue_note.empty()) { std::printf("   %s\n", S.overdue_note.c_str()); S.overdue_note.clear(); }
}

static std::vector<std::string> split(const std::string& s, char sep) {
  std::vector<std::string> v;
  std::stringstream ss(s);
  std::string x;
  while (std::getline(ss, x, sep)) if (!x.empty()) v.push_back(x);
  return v;
}

// PES_AUDIT_REMOVALS: every in-season removal is checked against the old shortcut (roster_remove on the team alone: renumber, close the
// bench, first bench entry into the hole). Prints the first PES_AUDIT_REMOVALS removals whose map differs and a final count.
namespace removal_diag {
size_t limit = 0;
void observe(const pes::ml::World& w, const pes::ml::Team& before, const pes::ml::Team& after, uint32_t player) {
  ++S.removal_total;
  pes::ml::Team old = before;
  pes::ml::roster_remove(old, player);
  if (old.slots == after.slots) return;
  if (++S.removal_differ > limit) return;
  auto map = [&](const pes::ml::Team& t) {
    std::string s;
    for (size_t k = 0; k < 40; ++k) {
      if (k == 11) s += "|";
      s += t.slots[k] == 0xFF ? " -" : " " + std::to_string(t.slots[k]);
    }
    return s;
  };
  auto pid = [&](uint8_t k, const pes::ml::Team& t) { return k < t.roster.size() ? w.players[t.roster[k]].id30 : 0u; };
  std::printf("REMOVAL-DIFF %zu (removal %zu) date %s club 0x%X%s roster %zu->%zu player record %u id %u reg %d days_out %d\n", S.removal_differ, S.removal_total,
              ds(w.date).c_str(), after.handle, after.user ? " (user)" : "", before.roster.size(), after.roster.size(), player,
              player < w.players.size() ? w.players[player].id30 : 0u, player < w.dev.size() ? int(w.dev[player].f[0]) : -1,
              player < w.players.size() ? int(w.players[player].days_out) : -1);
  std::printf("  before %s\n  old    %s\n  new    %s\n", map(before).c_str(), map(old).c_str(), map(after).c_str());
  std::printf("  XI ids old:");
  for (size_t k = 0; k < 11; ++k) std::printf(" %u", pid(old.slots[k], old));
  std::printf("\n  XI ids new:");
  for (size_t k = 0; k < 11; ++k) std::printf(" %u", pid(after.slots[k], after));
  std::printf("\n  bench availability (new order):");
  for (size_t k = 11; k < 40 && after.slots[k] != 0xFF; ++k)
    if (after.slots[k] < after.roster.size()) std::printf(" %u%s", w.players[after.roster[after.slots[k]]].id30, w.players[after.roster[after.slots[k]]].days_out ? "(out)" : "");
  std::printf("\n");
}
}  // namespace removal_diag

int audit_main() {
  std::setvbuf(stdout, nullptr, _IOLBF, 0);
  if (const char* r = std::getenv("PES_AUDIT_REMOVALS")) {
    removal_diag::limit = size_t(std::atoi(r));
    pes::ml::g_remove_observer = removal_diag::observe;
  }
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !*data || !priv || !*priv) { std::printf("PES_DATA or PES_PRIVATE unset: skipped\n"); return 77; }
  auto tab = pes::platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  tab.competitions.derbies = pes::platform::read_derbies(data);
  tab.competitions.grounds = pes::platform::read_grounds(data);
  if (!tab.complete()) { std::printf("exe tables incomplete: audit cannot run\n"); return 1; }

  if (const char* refs = std::getenv("PES_AUDIT_REFS")) {  // list mode: snapshots of the game's own dumps
    Snap prev_snap;
    bool have_prev = false;
    for (const auto& r : split(refs, ':')) {
      const auto raw = slurp(std::string(priv) + "/" + r);
      if (raw.empty()) { std::printf("%s: missing\n", r.c_str()); continue; }
      if (std::getenv("PES_AUDIT_DATES")) { std::printf("%s %s\n", r.c_str(), ds(pes::platform::load_ml_date(raw)).c_str()); continue; }
      const World g = pes::platform::load_ml_world(raw);
      const auto act = competing_clubs(g);
      S.user_handle = g.user_team() ? g.user_team()->handle : kInv;
      std::printf("== %s date %s day %d year %d, match records %zu\n", r.c_str(), ds(g.date).c_str(), g.day, g.year, g.matches.size());
      const Snap gs = take(g, tab.development, act);
      if (std::getenv("PES_AUDIT_SIZES"))  // per-club squad sizes of the dump: `SIZES <dump> <handle> <size> <tier>` (aggregate, no names)
        for (const Team& tm : g.teams) if (is_club(tm) && act.count(tm.handle)) std::printf("SIZES %s %u %zu %d\n", r.c_str(), tm.handle, tm.roster.size(), tm.tier);
      print_snap("game", gs);
      emit_snap("ref." + r, gs);  // PES_AUDIT_METRICS in list mode: the game's own dumps in the same keys (dump path as the stage)
      mput("ref." + r + ".date", ds(g.date));
      if (have_prev) print_moves("game, change from the previous dump in the list", moves(prev_snap, gs));
      prev_snap = gs;
      have_prev = true;
      print_inv("game", check(g, tab, act));
      const int64_t j1 = day_number(make_date(int(g.date >> 16 & 0xFF) >= 7 ? int(g.date & 0xFFFF) : int(g.date & 0xFFFF) - 1, 7, 1));
      print_mstat("game season so far", match_stats(g, j1, day_number(g.date) + 1));
      const Comp cp = completion(g, j1, j1 + 365);
      std::printf("[game] records of the season window %zu, played %zu, unplayed %zu, unfilled %zu; regs with records %zu\n", cp.records, cp.played,
                  cp.unplayed, cp.unfilled, cp.regs.size());
      std::printf("[game] regs: %s\n", regs_str(cp.regs).c_str());
    }
    write_metrics();
    return 0;
  }

  const std::string start_rel = std::getenv("PES_AUDIT_START") ? std::getenv("PES_AUDIT_START") : "probe38/edit38_1.bin";
  const int seasons = std::getenv("PES_AUDIT_SEASONS") ? std::atoi(std::getenv("PES_AUDIT_SEASONS")) : 5;
  // PES_AUDIT_USER: unset = the CPU policy; idle = the user club kept, nobody drives it; integrated = idle plus the systems the gates
  // leave out (docs/integrated-audit-criteria-2026-12-12.md; step IA1: the player-event roll). Its references are its own.
  const std::string user_policy = std::getenv("PES_AUDIT_USER") ? std::getenv("PES_AUDIT_USER") : "";
  const bool integrated = user_policy == "integrated";
  // PES_AUDIT_CONFIG=<path>: the effective configuration as this binary reads it, one "NAME=value" (or "NAME unset") line per
  // switch, written to a sidecar file so the compared logs stay unchanged. Presence-tested switches (PES_IA2_RETRY among them) count
  // as set even when empty, which is what the line shows.
  if (const char* cfg = std::getenv("PES_AUDIT_CONFIG")) {
    std::ofstream out(cfg);
    for (const char* name : {"PES_AUDIT_FRESH", "PES_AUDIT_RESUME", "PES_AUDIT_USER", "PES_AUDIT_SCRIPT", "PES_IA2_RETRY", "PES_AUDIT_SEASONS",
                             "PES_AUDIT_START", "PES_AUDIT_SCOUT", "PES_AUDIT_AGENTS", "PES_AUDIT_OFFERS", "PES_AUDIT_DEFAULTS", "PES_AUDIT_NO_RENEWALS",
                             "PES_AUDIT_NO_OBJECTIVES", "PES_AUDIT_SCENES", "PES_AUDIT_SEED", "PES_AUDIT_STEPTRACE", "PES_AUDIT_STEPSTATE"}) {
      if (const char* v = std::getenv(name)) out << name << '=' << v << (*v ? "" : "(empty: set)") << '\n';
      else out << name << " unset\n";
    }
    out << "ia2_retry " << (std::getenv("PES_IA2_RETRY") ? "on" : "off") << '\n';
  }
  // PES_AUDIT_USER=scripted (IA2): the fresh-career policy plus a scripted user; PES_AUDIT_SCRIPT=<scenario> (default mixed: IA2b).
  std::string script_name;
  if (user_policy == "scripted") {
    script_name = std::getenv("PES_AUDIT_SCRIPT") ? std::getenv("PES_AUDIT_SCRIPT") : "mixed";
    if (!std::getenv("PES_AUDIT_FRESH") || !ia2::parse_scenario(script_name)) {
      std::printf("PES_AUDIT_USER=scripted needs PES_AUDIT_FRESH and PES_AUDIT_SCRIPT = none, renewals, purchases, incoming_counter, loans, incoming_refuse, boundary or mixed; got '%s'\n", script_name.c_str());
      return 1;
    }
  }
  const bool idle = user_policy == "idle" || integrated;
  if (const char* fr = std::getenv("PES_AUDIT_FRESH"); fr && *fr) {
    // Fresh-career audit FC1 (docs/integrated-audit-criteria-2026-12-12.md section 3): the start World from native career creation (the
    // standard constructor over an empty World, nothing dump-sourced), the integrated policy, the constructor's own generator. Defaults =
    // probe 58's creation settings (club 101, its clock seed word, coach 136021, budget level 2: the user's menu choices, not outcomes).
    uint32_t club = 101, seed = 0x049DA7B3u, coach = 136021;
    int level = 2;
    if (std::string(fr) != "1") {
      const auto f = split(fr, ':');
      if (f.size() != 4) { std::printf("PES_AUDIT_FRESH: expected 1 or <club>:<seed>:<coach>:<budget level>\n"); return 1; }
      club = uint32_t(std::stoul(f[0], nullptr, 0)); seed = uint32_t(std::stoul(f[1], nullptr, 0));
      coach = uint32_t(std::stoul(f[2], nullptr, 0)); level = std::stoi(f[3], nullptr, 0);
    }
    pes::vfs::Vfs v;
    v.mount_game(data);
    const auto c = pes::platform::construct_world(v, std::string(data) + "/../PES2021.exe", club, seed, World{}, {coach, level, true});
    for (const std::string& n : c.notes) std::printf("constructor note: %s\n", n.c_str());
    if (!c.ok() || !c.s0) {
      for (const std::string& i : c.issues) std::printf("constructor issue: %s\n", i.c_str());
      std::printf("fresh career: the constructor failed its checks (ok %d, s0 %d): the audit cannot run\n", int(c.ok()), int(c.s0));
      return 1;
    }
    char label[96];
    std::snprintf(label, sizeof label, "fresh:%u:0x%08X:%u:%d", club, seed, coach, level);
    pes::platform::read_scout_countries(v, tab.transfers.scout);
    AuditRun run{label, seasons, true, true};
    run.rng_state = c.rng.s;
    run.script = script_name;
    run.fresh = AuditRun::Fresh{club, seed, coach, level};
    run.resume = std::getenv("PES_AUDIT_RESUME") != nullptr;
    run.resume_every = run.resume && std::string(std::getenv("PES_AUDIT_RESUME")) == "all";
    return run_audit(c.world, tab, run);
  }
  const auto raw = slurp(std::string(priv) + "/" + start_rel);
  if (raw.empty()) { std::printf("start dump %s missing: skipped\n", start_rel.c_str()); return 77; }
  World start = pes::platform::load_ml_world(raw);
  // Scouting (B3; user decision 2026-12-06: on by default in the development audits, baseline C24; C23 is the scouting-off reference).
  // PES_AUDIT_SCOUT=<scout block dump> seeds World::scout and turns MlOptions::scout_day on; =off runs without it. Unset: the idle policy
  // from probe38/edit38_1 uses the audit fixture probe92/out/recs92_nat.bin (the same save and day; CallerB after its upkeep, the list
  // empty, ratings zero). A fixture, not a solved career-load initialisation. The CPU policy runs without scouting: it clears the user
  // flag, so the user club's scouts have no club to search for (scout_step needs it).
  std::string scout_rel = std::getenv("PES_AUDIT_SCOUT") ? std::getenv("PES_AUDIT_SCOUT") : "";
  if (scout_rel.empty() && idle && start_rel == "probe38/edit38_1.bin") scout_rel = "probe92/out/recs92_nat.bin";
  if (!scout_rel.empty() && scout_rel != "off") {
    const auto blk = slurp(std::string(priv) + "/" + scout_rel);
    if (blk.empty()) { std::printf("scout fixture %s missing: the audit cannot run its baseline configuration\n", scout_rel.c_str()); return 1; }
    start.scout = pes::platform::load_scout_block(blk);
    const auto st = pes::platform::load_scout_edit_tables(raw);
    tab.transfers.scout.country_region = st.country_region;
    tab.transfers.scout.first_country_region = st.first_country_region;
  }
  return run_audit(std::move(start), tab, AuditRun{start_rel, seasons, idle, integrated});
}

int run_audit(World world, const MlTables& tab, const AuditRun& run) {  // `world` is written by the setup below and by run_until only
  S = {};  // a fresh run: no metrics, ledger, breaks or open output files from an earlier call in this process
  const std::string& start_rel = run.label;
  const int seasons = run.seasons;
  const bool idle = run.idle;
  size_t user_teams = 0;
  for (Team& tm : world.teams) if (tm.user) { ++user_teams; S.user_handle = tm.handle; if (!idle) tm.user = false; }
  const World& w = world;  // everything else in this file reads the world through this
  const std::set<uint32_t> active = competing_clubs(w);
  std::printf("AUDIT start %s: date %s, day %d, %zu teams, %zu club teams competing, %zu players, %zu match records, user club policy: %s (%zu user team(s) in the dump), finance loaded %d\n",
              start_rel.c_str(), ds(w.date).c_str(), w.day, w.teams.size(), active.size(), w.players.size(), w.matches.size(), idle ? "idle (still the user club)" : "CPU (flag cleared)",
              user_teams, int(w.finance.loaded));
  std::printf("tables: rating %d, dev %d, season_dev %d, regen %d, renewal %d, finance %d, player-event rows %d (hidden-fallback paths run when a table is missing)\n", int(tab.development.rating.complete()),
              int(tab.development.dev.complete()), int(tab.development.season_dev.complete()), int(tab.development.regen.complete()), int(tab.transfers.renew.loaded), int(tab.finance.complete()), int(tab.transfers.pe.complete()));
  if (std::getenv("PES_AUDIT_REGINFO")) {
    std::map<int, size_t> n;
    for (const Match& m : w.matches) ++n[m.reg >= 1024 ? m.reg & 0x3FF : m.reg];
    for (const auto& [id, rw] : w.reg_words) std::printf("reginfo %d type %d kind %d period %d area %d parent %d records %zu\n", id, rw.type, rw.kind, int(rw.w308 >> 23 & 0x3F), int(rw.w30c >> 7 & 0x3F), rw.w76, n.count(id) ? n[id] : size_t(0));
    return 0;
  }
  mput("run.policy", run.events ? "integrated" : idle ? "idle" : "cpu");
  mput("run.start_dump", start_rel);
  emit_snap("start", take(w, tab.development, active));
  S.run_mode = true;
  emit_inv("start", check(w, tab, active));
  print_snap("start", take(w, tab.development, active));
  print_inv("start", check(w, tab, active));
  print_families("start", w);

  pes::competition::Xorshift128 gen;  // drawn from by run_until only
  gen.s = {123456789u, 362436069u, 521288629u, 88675123u};
  if (run.rng_state) { gen.s = *run.rng_state; mput("run.fresh", "1"); }  // FC1: the constructor's generator
  if (run.resume) mput("run.resume", "1");
  if (const char* sd = std::getenv("PES_AUDIT_SEED")) { gen.s[0] ^= uint32_t(std::strtoul(sd, nullptr, 0)); mput("run.seed", std::string(sd)); }  // unset: the fixed default seed
  const pes::competition::Xorshift128& rng = gen;
  state_out("start", w, rng);
  // PES_AUDIT_DEFAULTS=1 (with the integrated or scripted policy): the options a running career uses (ml::career_options), instead of the
  // configuration the switches below choose. Its references are its own.
  const bool defaults = std::getenv("PES_AUDIT_DEFAULTS") != nullptr;
  MlOptions opt = defaults ? career_options(w) : MlOptions{};
  if (defaults) mput("run.defaults", "1");
  opt.sim_user_matches = true;
  opt.scene_answer = scene_policy();
  opt.manager = posts_policy();
  // PES_AUDIT_COMMANDS=<file> (a fresh career that is not scripted): the run as the commands typed into the program, typed_commands.h.
  std::optional<TypedCommands> typed;
  if (const char* file = std::getenv("PES_AUDIT_COMMANDS")) {
    if (!run.fresh || !run.script.empty() || std::getenv("PES_AUDIT_SEED")) throw std::invalid_argument("PES_AUDIT_COMMANDS needs PES_AUDIT_FRESH, no script and no seed");
    typed.emplace(file, run.fresh->club, run.fresh->seed, kSecondSeed, run.fresh->coach, run.fresh->level);
    opt.scene_answer = [&typed, inner = opt.scene_answer](const World& now, int id, const SceneRecord& r) {
      const int a = inner(now, id, r);
      typed->type(now, "answer " + std::to_string(a + 1));
      return a;
    };
    opt.manager.acts = [&typed, &gen, &opt, inner = opt.manager.acts](World& now) {
      const ManagerOffers before = now.manager_offers;
      if (inner) inner(now);
      typed->posts(before, now);
      // On 1 July the step has begun when this is asked: the calendar is filled again. The program's state is still the one before; the next stop compares.
      if (calendar_has_event(now, 1, now.date)) typed->type(now, "# no check: the day has begun");
      else typed->check(now, gen, *opt.alt_random);
    };
  }
  uint32_t club_now = w.manager_club, nation_now = w.national_job;
  std::map<std::string, size_t> post_events;
  // The game's second generator (owner objective 39): the game seeds it from the clock at boot; the audit fixes the seed so runs repeat.
  pes::competition::XorshiftAlt alt = pes::competition::XorshiftAlt::from_seed(kSecondSeed);
  opt.alt_random = &alt;
  // PES_AUDIT_AGENTS (T7d): the CPU agents' chain instead of the transfer model; 0 = the model, also with PES_AUDIT_DEFAULTS.
  if (const char* ag = std::getenv("PES_AUDIT_AGENTS")) opt.agent_transfers = std::string(ag) != "0";
  if (opt.agent_transfers) mput("run.agents", "1");
  if (!defaults) opt.scout_day = w.scout.has_value();  // PES_AUDIT_SCOUT
  // A7 stage 2b (proposed baseline, approval pending): the user club's renewal requests and their automatic acceptance are on in the
  // audits; PES_AUDIT_NO_RENEWALS=1 runs C26b behaviour (research and attribution). MlOptions' library default flips at promotion.
  opt.user_renewals = std::getenv("PES_AUDIT_NO_RENEWALS") == nullptr;
  if (!opt.user_renewals) mput("run.renewals", "0");
  if (opt.scout_day) mput("run.scout", "1");
  // B7a step 6: the owner-objective cycle is on by default since C8; PES_AUDIT_NO_OBJECTIVES=1 runs the C7 behaviour (research).
  if (std::getenv("PES_AUDIT_NO_OBJECTIVES")) { opt.objective_cycle = false; mput("run.objectives", "0"); }
  if (!defaults) opt.player_event_step = run.events;  // integrated policy only (IA1)
  // A7 I2b: PES_AUDIT_OFFERS=1 (with the integrated or fresh policy) turns the player-event generator and the shared deal queue on.
  if (!defaults) opt.player_event_offers = run.events && (std::getenv("PES_AUDIT_OFFERS") != nullptr || !run.script.empty());
  if (opt.player_event_offers) mput("run.offers", "1");
  size_t offers_posted = 0;  // manager message 46 (a new list-1 slot) over the run
  size_t offers_queued = 0, offers_flushed = 0, max_list1 = 0;  // generator queued, shared flush posted, most list-1 slots at a step end
  std::map<int, size_t> event_posts;   // player-event posts per type over the run (integrated policy)
  size_t resumes = 0;                   // FC1 resume leg: session round trips taken
  // IA2: the status-transition invariant is watched in every policy (reported only when broken); the scripted user's counts only in a script run.
  ia2::StatusWatch status_watch;
  const std::optional<ia2::Scenario> scenario = run.script.empty() ? std::nullopt : ia2::parse_scenario(run.script);
  ia2::ScriptWatch script_watch;
  ia2::ScriptState script_state;
  size_t renew_a = 0, renew_b = 0, renew_accepted = 0;  // FC1: renewal counts over the run (entries known only)
  // PES_AUDIT_LAYERS=<probe log> (research): the agents' search layers at the start dump, logged by a probe (probe 72 for probe38/edit38_1:
  // its career's save, day 75, no layer pass since). Without it the first window day builds them (scout::run_agents_day's shortcut).
  if (const char* lp = std::getenv("PES_AUDIT_LAYERS"); lp && *lp) {
    if (!pes::pc::load_probe_layers(lp, world.agents)) throw std::runtime_error(std::string("PES_AUDIT_LAYERS: no complete LAYERS block in ") + lp);
    mput("run.layers", std::string(lp));
  }
  std::vector<std::string> agent_issues;  // every distinct issue the agents' chain met, printed at the end
  std::vector<std::string> unsupported;   // every unported game branch met (DayReport::unsupported), printed at the end
  size_t scout_steps = 0;                 // MlOptions::scout_day: ScoutComponent_Step calls over the run
  auto note_issues = [&](const std::vector<std::string>& v) {
    for (const std::string& s : v) if (std::find(agent_issues.begin(), agent_issues.end(), s) == agent_issues.end()) agent_issues.push_back(s);
  };

  const int start_year = int(w.date & 0xFFFF);
  int switches_done = 0;
  int last_switch_year = 0;
  size_t steps = 0;
  Snap season_end;  // state at the step that reaches 1 July, before the switch
  Snap prev_oct;    // 1 October snapshot of the previous season
  bool have_end = false;
  std::map<int, bool> cp_done;  // checkpoint key (year * 100 + id)
  struct SeasonCounters { size_t played = 0, playoffs = 0, groups = 0, kos = 0, lists = 0, euro = 0, builds = 0, cwc = 0, fills = 0, released = 0, ko_draws = 0, steps = 0; } sc;
  std::set<int> first_regs;
  Snap dec, feb;
  bool have_dec = false;
  World prev_post;                  // the world right after the previous switch (rating drift: the same players a year on)
  std::vector<uint32_t> prev_regens;  // records that switch reset to age 16
  bool have_prev_post = false;
  World end_world, dec_world, start_world;  // copies at 1 July (before the switch), 20 December and after the switch step (the game's 1 July dump), for the transfer metrics
  size_t family_failures = 0, list_failures = 0;
  std::set<std::string> expected_families, expected_cal_families;
  int cal_checked_year = 0;
  std::map<std::string, std::string> first_break;  // invariant -> first date it was non-zero (beyond the start baseline)
  const Inv base = check(w, tab, active);
  auto note = [&](const Inv& c) {
    for (const auto& [k, v] : c) {
      const auto b = base.find(k);
      if (v > (b == base.end() ? 0 : b->second) && !first_break.count(k)) first_break[k] = ds(w.date) + " (" + std::to_string(v) + ")";
    }
  };
  bool aborted = false;
  std::string abort_reason;

  size_t cap_min_free = SIZE_MAX;  // fewest unused player record slots on any day step since the last season end
  auto season_close = [&](int year) {
    // Called at 1 July `year`, before the switch: the season that ends.
    const int64_t j1 = day_number(make_date(year, 7, 1));
    season_end = take(w, tab.development, active);
    end_world = w;
    have_end = true;
    std::printf("\n=== SEASON END %d (1 July %d, step %zu) ===\n", year - 1, year, steps);
    print_snap("season end", season_end);
    const Inv c = check(w, tab, active, true);
    const std::string sp = "S" + std::to_string(year - 1) + ".end";
    emit_snap(sp, season_end);
    emit_rows(sp + ".rt", pes::ml::rating_metrics::population(w, tab.development, &active));  // rating drift: population, bands, 22 to 28, starters
    mput(sp + ".cap.min_free_slots", cap_min_free); cap_min_free = SIZE_MAX;
    S.ledger.step(w);
    for (const auto& kv : S.ledger.n) mput(sp + ".led." + kv.first, kv.second);
    S.ledger.n.clear();
    for (const auto& kv : S.ledger.x) mput(sp + ".led.x." + kv.first, kv.second);
    S.ledger.x.clear();
    for (const auto& kv : S.fn) mput(sp + ".fn." + kv.first, kv.second);
    for (const auto& kv : S.fnu) mput(sp + ".fnu." + kv.first, kv.second.size());
    S.fn.clear(); S.fnu.clear();
    emit_inv(sp, c);
    state_out(sp, w, rng);
    print_inv("season end", c);
    print_families("season end", w);
    note(c);
    const Comp cp = completion(w, j1 - 366, j1);
    family_failures += emit_families(sp, year, false, w, tab.competitions, j1 - 366, j1, expected_families);
    mput(sp + ".window.records", cp.records); mput(sp + ".window.played", cp.played); mput(sp + ".window.unplayed", cp.unplayed);
    mput(sp + ".window.unfilled", cp.unfilled); mput(sp + ".window.undated", cp.undated); mput(sp + ".window.stale_unplayed", cp.stale);
    mput(sp + ".window.regs", cp.regs.size()); mput(sp + ".window.regs_incomplete", cp.regs_incomplete.size());
    std::printf("[season end] records dated in the season %zu, played %zu, unplayed with both clubs %zu, unfilled (no club) %zu, undated %zu, older unplayed %zu; regulations with records %zu\n",
                cp.records, cp.played, cp.unplayed, cp.unfilled, cp.undated, cp.stale, cp.regs.size());
    std::printf("[season end] regs: %s\n", regs_str(cp.regs).c_str());
    std::printf("[season end] regulations with an unfinished record: %s\n", regs_str(cp.regs_incomplete).c_str());
    if (first_regs.empty()) first_regs = cp.regs;
    std::set<int> missing, extra;
    for (int r : first_regs) if (!cp.regs.count(r)) missing.insert(r);
    for (int r : cp.regs) if (!first_regs.count(r)) extra.insert(r);
    std::printf("[season end] vs the first season end: regulations missing %s; new %s\n", regs_str(missing).c_str(), regs_str(extra).c_str());
    print_mstat("season end (model stand-in results; first season mixes dump results)", match_stats(w, j1 - 366, j1));
    emit_mstat(sp + ".league_like", match_stats(w, j1 - 366, j1));
    mput(sp + ".ctr.steps", sc.steps); mput(sp + ".ctr.matches_played", sc.played); mput(sp + ".ctr.playoffs", sc.playoffs); mput(sp + ".ctr.group_stages", sc.groups);
    mput(sp + ".ctr.knockout_stages", sc.kos); mput(sp + ".ctr.ko_draws", sc.ko_draws); mput(sp + ".ctr.bracket_fills", sc.fills); mput(sp + ".ctr.next_lists", sc.lists); mput(sp + ".ctr.euro_next_lists", sc.euro);
    mput(sp + ".ctr.continental_builds", sc.builds); mput(sp + ".ctr.cwc", sc.cwc); mput(sp + ".ctr.contracts_released", sc.released);
    std::printf("[season end] counters this season: steps %zu, matches played %zu, playoffs %zu, group stages %zu, knockout stages %zu, ko draws %zu, bracket fills %zu, next lists %zu, continental builds %zu, cwc %zu, contracts released %zu\n",
                sc.steps, sc.played, sc.playoffs, sc.groups, sc.kos, sc.ko_draws, sc.fills, sc.lists, sc.builds, sc.cwc, sc.released);
    {
      std::string s;
      for (int reg : {2, 3, 5, 8, 9, 15}) {
        const auto it = w.reg_teams.find(reg);
        const std::vector<uint32_t> cur = it == w.reg_teams.end() ? std::vector<uint32_t>{} : it->second;
        size_t common = 0;
        for (uint32_t h : cur) common += std::count(S.prev_lists[reg].begin(), S.prev_lists[reg].end(), h) > 0;
        s += " " + std::to_string(reg) + ":" + std::to_string(cur.size()) + "(" + std::to_string(common) + " same as last season end)";
        mput(sp + ".list" + std::to_string(reg) + ".size", cur.size());
        mput(sp + ".list" + std::to_string(reg) + ".same_as_last_season_end", common);
        S.prev_lists[reg] = cur;
      }
      std::printf("[season end] entrant list sizes and overlap with the previous season end:%s\n", s.c_str());
    }
    if (w.finance.loaded && w.user_team())
    {
      std::printf("[season end] user finance: transfer budget %d, wage budget %d, pending expense %d\n", w.finance.transfer, w.finance.wage, w.finance.expense);
      mput(sp + ".finance.transfer", w.finance.transfer); mput(sp + ".finance.wage", w.finance.wage);
    }
    write_metrics();
    sc = {};
  };

  // The season sequence is the production driver's (ml/season_run.h run_until); everything below observes it at the driver's stages and
  // does not change the world or draw from the generator. The run ends on 1 October after the `seasons`-th switch.
  int switch_year = 0;
  size_t records_before = 0;
  uint32_t pre_deal_date = w.date;
  size_t preseason_deals = 0;
  const RunObserver observe = [&](const RunEvent& e, const World& w, const pes::competition::Xorshift128& rng) {  // the callback's read-only state
    switch (e.stage) {
      case RunStage::SeasonEnd: {
        const int year = int(w.date & 0xFFFF);
        season_close(year);
        S.ledger.step(w);
        break;
      }
      case RunStage::BeforeBuild: {  // the pre-build part of the switch is done (C2): the build's lists and keys
        const int year = int(w.date & 0xFFFF);
        switch_year = year;
        const auto& keys = *e.keys;
        records_before = w.matches.size();
        {
          // The CL / EL entrant lists of this build and the slot rows that stayed empty (diagnostic: season_lists on a copy of the generator).
          auto probe_rng = rng;
          std::vector<SlotTrace> trace;
          const auto lists = season_lists(w, tab, probe_rng, &keys, {}, &trace);
          for (int target : {3, 2, 5}) {
            const auto it = lists.find(target);
            size_t empty = 0;
            for (const SlotTrace& r : trace) if (r.target == target && std::strncmp(r.why, "empty", 5) == 0) ++empty;
            mput("S" + std::to_string(year) + ".build.slots_empty_t" + std::to_string(target), empty);
            mput("S" + std::to_string(year) + ".build.list" + std::to_string(target) + "_size", it == lists.end() ? size_t(0) : it->second.size());
            if (std::getenv("PES_AUDIT_SLOTS"))
              for (const SlotTrace& r : trace)
                if (r.target == target && std::strncmp(r.why, "empty", 5) == 0) std::printf("[slots %d] target %d: source reg %d position %d: %s\n", year, target, r.src, r.pos, r.why);
          }
          // The game fills reg 2 with 16, reg 3 with 24 (the group stage creator adds the 8 qualifier winners) and reg 5 with 40 (plus the 8 CL playoff losers): ml_season used to
          // check reg 2 == 16 on its free run; the outcome depends on the generator path (a club holding two places), so it is checked here, on the audit's own runs.
          const size_t n2 = lists.count(2) ? lists.at(2).size() : 0, n3 = lists.count(3) ? lists.at(3).size() : 0, n5 = lists.count(5) ? lists.at(5).size() : 0;
          std::printf("[build %d] entrant lists: reg 2 %zu (game 16), reg 3 %zu (game 24), reg 5 %zu (game 40)\n", year, n2, n3, n5);
          if (n2 != 16 || n3 != 24 || n5 != 40) ++list_failures;
        }
        break;
      }
      case RunStage::AfterBuild: break;  // the switch is completed after the build: its metrics are taken at SwitchDone
      case RunStage::SwitchDone: {  // the switch is complete: retirement, development, regens (after the build since C2)
        const int year = switch_year;
        const SwitchReport& sw = *e.sw;
        std::printf("[switch %d] retired %zu, renewed %zu, loans returned %zu, regens placed %zu, left as free %zu, developed %zu, deals %zu, youth picks %zu\n",
                    year, sw.retired, sw.renewed, sw.loans_returned, sw.regens_placed, sw.left_ids.size(), sw.developed, sw.deals, sw.youth_picks);
        note_issues(sw.agent_issues);
        if (S.ledger.detail) fold_plans(sw.agent_plans, S.fn, S.fnu);
        for (const std::string& s : sw.unsupported) unsupported.push_back(s);
        const std::string bp = "S" + std::to_string(year);
        mput(bp + ".switch.retired", sw.retired); mput(bp + ".switch.renewed", sw.renewed); mput(bp + ".switch.loans_returned", sw.loans_returned);
        mput(bp + ".switch.regens_placed", sw.regens_placed); mput(bp + ".switch.left_as_free", sw.left_ids.size()); mput(bp + ".switch.developed", sw.developed);
        mput(bp + ".switch.deals", sw.deals);
        {
          // Rating drift (rating_metrics.h): the switch's retirees, regens and development by age against the 30 June world, the regens and the
          // development curve of the previous year, the population just after the switch.
          emit_rows(bp + ".sw", pes::ml::rating_metrics::switch_flow(end_world, w, tab.development));
          emit_rows(bp + ".jul1.rt", pes::ml::rating_metrics::population(w, tab.development, &active));
          if (have_prev_post) {
            emit_rows(bp + ".regen_year_later", pes::ml::rating_metrics::cohort_change(prev_post, end_world, prev_regens, tab.development, false));
            emit_rows(bp + ".regen_year_post", pes::ml::rating_metrics::cohort_change(prev_post, w, prev_regens, tab.development, false));
            emit_rows(bp + ".curve", pes::ml::rating_metrics::cohort_change(prev_post, w, pes::ml::rating_metrics::club_players(prev_post, &active), tab.development, true));
          }
          prev_regens = pes::ml::rating_metrics::reset_records(end_world, w);
          prev_post = w;
          have_prev_post = true;
        }
        {
          const Snap s1 = take(w, tab.development, active);  // right after the switch: contract years relative to its year, the free pool, rostered players
          for (const auto& kv : s1.contract) mput(bp + ".jul1.contract." + kv.first, kv.second);
          mput(bp + ".jul1.free_pool", s1.free_pool); mput(bp + ".jul1.rostered", s1.rostered);
        }
        const SeasonBuildReport& br = *e.build;
        std::string kept;
        for (int r : br.kept) kept += (kept.empty() ? "" : ",") + std::to_string(r);
        std::printf("[build %d] regulations touched %zu, lists set %zu, freed %zu, filed %zu, records filed %zu (records %zu -> %zu), records freed unused %zu, undated %zu, kept old list (could not build): %s\n",
                    year, br.touched, br.lists_set, br.regs_freed, br.regs_filed, br.records_filed, records_before, w.matches.size(), br.records_freed, br.undated,
                    kept.empty() ? "-" : kept.c_str());
        const Inv c = check(w, tab, active);
        if (std::getenv("PES_AUDIT_SMALL"))  // every active club under 18 after the switch: what it lost and gained against 30 June, and why
          for (size_t k = 0; k < w.teams.size(); ++k) {
            const Team& tm = w.teams[k];
            if (!is_club(tm) || !active.count(tm.handle) || tm.roster.size() >= 18) continue;
            const Team& old = end_world.teams[k];
            std::printf("[small %d] club 0x%X: %zu on 30 June, %zu after the switch\n", year, tm.handle, old.roster.size(), tm.roster.size());
            auto has = [](const std::vector<uint32_t>& v, uint32_t x) { return std::find(v.begin(), v.end(), x) != v.end(); };
            for (uint32_t idx : old.roster) {
              if (has(tm.roster, idx)) continue;
              const char* why = has(sw.retired_ids, idx) ? "retired, regen not kept" : has(sw.left_ids, idx) ? "left as free" : "moved";
              std::string to = "-";
              for (const Team& o : w.teams) if (is_club(o) && has(o.roster, idx)) to = std::to_string(o.handle);
              const auto& p0 = end_world.players[idx];
              std::printf("  lost rec %u age %d contract %d/%d flag %d loan_owner 0x%X: %s (now at %s)\n", idx, int(p0.age), int(p0.contract_year), int(p0.contract_month),
                          int(p0.w13c >> 26 & 1), p0.loan_owner, why, to.c_str());
            }
            for (uint32_t idx : tm.roster)
              if (!has(old.roster, idx)) std::printf("  gained rec %u age %d%s\n", idx, int(w.players[idx].age), has(sw.retired_ids, idx) ? " (regen)" : "");
          }
        mput(bp + ".build.touched", br.touched); mput(bp + ".build.lists_set", br.lists_set); mput(bp + ".build.freed", br.regs_freed); mput(bp + ".build.filed", br.regs_filed);
        mput(bp + ".build.records_filed", br.records_filed); mput(bp + ".build.records_freed_unused", br.records_freed); mput(bp + ".build.undated", br.undated);
        mput(bp + ".build.kept_old_list", br.kept.size());
        emit_inv(bp + ".build", c);
        state_out(bp + ".build", w, rng);
        print_inv("after build", c);
        print_families("after build", w);
        note(c);
        start_world = w;  // the model's counterpart of the game's dump of 1 July (after the switch and its deals): the window metrics below count from it
        break;
      }
      case RunStage::SeasonStart: {
        const std::string bp = "S" + std::to_string(switch_year);
        const size_t deals = e.preseason_deals;
        std::printf("[preseason] 1 July deals %zu\n", deals);
        mput(bp + ".preseason.deals_1_july", deals);        S.ledger.step(w);
        last_switch_year = switch_year;
        ++switches_done;
        pre_deal_date = w.date;
        preseason_deals = 0;
        break;
      }
      case RunStage::BeforeStep: {
        const int year = int(w.date & 0xFFFF);
        const int64_t today = day_number(w.date);
        const int64_t j1 = day_number(make_date(year + (today >= day_number(make_date(year, 7, 1)) ? 1 : 0), 7, 1));
        const int64_t nx = next_stop_day(w, tab.competitions, today);
        if (std::getenv("PES_AUDIT_STEPTRACE")) {  // per-step divergence attribution: generator state and players below 100 stamina
          size_t low = 0, low_cpu = 0;
          for (const Team& tm : w.teams)
            for (uint32_t idx : tm.roster)
              if (w.players[idx].stamina < 100) { ++low; low_cpu += !tm.user && !tm.national; }
          std::printf("STEP %zu %s rng %08x%08x low %zu low_cpu %zu\n", steps, ds(w.date).c_str(), gen.s[0], gen.s[1], low, low_cpu);
        }
        // PES_AUDIT_STEPSTATE=<first>-<last>: for those steps, the component hashes (SSTATE lines) and, with PES_AUDIT_PLAYERS, a
        // player dump step<N>.tsv, to find the first step and component where two runs part (session 95); no effect on the run.
        if (const char* r = std::getenv("PES_AUDIT_STEPSTATE")) {
          static std::vector<uint32_t> bounds;  // the previous traced step's draw bounds, written as t<step>.tsv
          static size_t traced = SIZE_MAX;
          const char* tdir = std::getenv("PES_AUDIT_PLAYERS");
          if (traced != SIZE_MAX && tdir) {
            std::ofstream tf(std::string(tdir) + "/t" + std::to_string(traced) + ".tsv");
            for (uint32_t b : bounds) tf << b << '\n';
          }
          traced = SIZE_MAX;
          gen.trace = nullptr;
          size_t lo = 0, hi = 0;
          if (std::sscanf(r, "%zu-%zu", &lo, &hi) == 2 && steps >= lo && steps <= hi) {
            for (const auto& [k, v] : world_state::snapshot(w, gen)) std::printf("SSTATE %zu %s %s\n", steps, k.c_str(), v.c_str());
            players_out("step" + std::to_string(steps), w);
            bounds.clear();
            traced = steps;
            gen.trace = &bounds;
            if (const char* dir = std::getenv("PES_AUDIT_PLAYERS")) {
              std::ofstream mf(std::string(dir) + "/m" + std::to_string(steps) + ".tsv");
              for (const Match& m : w.matches)
                mf << m.record << '\t' << m.reg << '\t' << ds(m.date) << '\t' << m.home << '\t' << m.away << '\t' << m.played << '\t' << m.goals.home << '\t' << m.goals.away << '\n';
            }
          }
        }
        if (std::getenv("PES_AUDIT_TRACE")) {
          std::printf("step %zu from %s", steps, ds(w.date).c_str());
          if (const Team* u = w.user_team()) {
            size_t valid = 0;
            for (size_t k = 0; k < 11; ++k) valid += u->slots[k] < u->roster.size();
            std::printf("; user roster %zu, valid starter slots %zu", u->roster.size(), valid);
          }
          std::printf("\n");
          if (const char* rec = std::getenv("PES_AUDIT_REC"))
            for (const Match& m : w.matches)
              if (m.record == uint32_t(std::atoi(rec)))
                std::printf("   record %u: date %s played %d recorded %d goals %d-%d reg %d sides %zu / %zu\n", m.record, ds(m.date).c_str(), m.played, m.recorded, m.goals.home, m.goals.away, m.reg,
                            w.team_of(m.home) ? w.team_of(m.home)->roster.size() : 0, w.team_of(m.away) ? w.team_of(m.away)->roster.size() : 0);
          for (const Match& m : w.matches)
            if (!m.played && m.date == w.date) {
              const Team *h = w.team_of(m.home), *a = w.team_of(m.away);
              if (h && a && (h->roster.size() < 11 || a->roster.size() < 11))
                std::printf("   record %u reg %d: sides' rosters %zu / %zu, user flags %d / %d, kinds %d / %d, non_club %d / %d\n", m.record, m.reg, h->roster.size(), a->roster.size(), h->user, a->user, h->kind, a->kind, h->non_club, a->non_club);
            }
        }
        // Calendar-year families: the last step of the year plays today's records and then turns the year, which frees them.
        if (const int64_t step_to = nx > 0 && nx < j1 ? nx : j1; int(date_from_day_number(step_to) & 0xFFFF) > year && cal_checked_year != year) {
          cal_checked_year = year;
          family_failures += emit_families("C" + std::to_string(year), year, true, w, tab.competitions, day_number(make_date(year, 1, 1)), day_number(make_date(year + 1, 1, 1)),
                                           expected_cal_families, w.date);
        }
        if (std::getenv("PES_AUDIT_FORCE_ABORT")) throw std::runtime_error("forced by PES_AUDIT_FORCE_ABORT");  // checks that an aborted run fails
        break;
      }
      case RunStage::AfterDay: {
        const DayReport& r = *e.day;
        ++steps;
        ++sc.steps;
        S.ledger.step(w);
        {
          size_t used = 0;
          for (size_t i = 0; i < w.dev.size(); ++i) used += w.dev[i].present;
          cap_min_free = std::min(cap_min_free, w.players.size() - used);
        }
        sc.played += r.matches_played; sc.playoffs += r.playoffs_created; sc.groups += r.group_stages_created; sc.kos += r.knockouts_created;
        sc.lists += r.next_lists_built; sc.builds += r.continental_builds; sc.cwc += r.cwc_created; sc.fills += r.bracket_fills; sc.released += r.contracts_released;
        sc.ko_draws += r.ko_draws; sc.euro += r.euro_lists_stored;
        for (int id : r.scenes.dismissals) {
          std::printf("DISMISSAL %s scene %d %s\n", ds(e.step_from).c_str(), id, opt.manager.carries_out_dismissal ? "carried out" : "reported only");
          ++post_events["dismissals"];
        }
        if (w.manager_club != club_now) std::printf("CLUB %s %u -> %u\n", ds(e.step_to).c_str(), club_now, w.manager_club), club_now = w.manager_club, ++post_events["clubs"];
        if (w.national_job != nation_now)
          std::printf("NATION %s %u -> %u\n", ds(e.step_to).c_str(), nation_now, w.national_job), nation_now = w.national_job, ++post_events["nations"];
        if (std::getenv("PES_AUDIT_SCENES") && !r.scenes.shown.empty()) {
          for (int id : r.scenes.shown) std::printf("SCENE %s %d answer %u\n", ds(e.step_from).c_str(), id, w.scenes[size_t(id)].answer);
          const OwnerEvaluation ev = owner_evaluation(w, tab.finance);
          std::printf("AFTER %s objective %d state %d followers %u factor %d transfer %d wage %d\n", ds(e.step_to).c_str(), ev.key, ev.state, w.followers.total,
                      int(w.followers.point_factor), w.finance.transfer, w.finance.wage);
        }
        // PES_AUDIT_OBJLOG=<file> (research, B7a step 6): one line per step with objective outcomes (MlOptions::objective_cycle).
        if (static const char* ol = std::getenv("PES_AUDIT_OBJLOG"); ol && *ol) {
          if (!S.objlog.is_open()) S.objlog.open(ol);
          const auto& o = r.objectives;
          if (S.objlog && (!o.activated.empty() || !o.achieved.empty() || !o.failed.empty() || !o.reset.empty())) {
            auto ids = [&](const std::vector<int>& v) { std::string s; for (int i : v) s += std::to_string(i) + ","; return s; };
            char b[48];
            std::snprintf(b, sizeof b, "%08x->%08x", e.step_from, e.step_to);
            S.objlog << b << " act=" << ids(o.activated) << " ach=" << ids(o.achieved) << " fail=" << ids(o.failed) << " reset=" << ids(o.reset) << '\n';
          }
          if (S.objlog) for (const auto& u : o.unsupported) { char b[16]; std::snprintf(b, sizeof b, "%08x", e.step_to); S.objlog << "U " << b << ' ' << u << '\n'; }
          S.objlog.flush();
        }
        break;
      }
      case RunStage::AfterStep: {
        preseason_deals += e.preseason_deals;
        if (e.day) note_issues(e.day->agent_issues);
        if (e.day && S.ledger.detail) fold_plans(e.day->agent_plans, S.fn, S.fnu);
        if (e.day) for (const std::string& s : e.day->unsupported) unsupported.push_back(s);
        if (e.day) scout_steps += e.day->scout_steps;
        if (e.day) for (const auto& pe : e.day->player_events) ++event_posts[pe.type];
        if (e.day && w.deals.entries_known) {  // FC1: the user renewals a constructed career exercises (manager message 101's A / B, acceptances)
          for (const auto& rc : e.day->deals.renewal_counts) { renew_a += size_t(rc[0]); renew_b += size_t(rc[1]); }
          renew_accepted += e.day->deals.renewals_accepted.size();
        }
        if (e.day && opt.player_event_offers) {
          for (const auto& [m, a] : e.day->deals.manager_messages) offers_posted += m == kManagerMsgIncomingOffer;
          offers_queued += e.day->offers_queued;
          offers_flushed += e.day->offers_posted;
          max_list1 = std::max(max_list1, w.deals.lists[1].size());
        }
        status_watch.check(w);
        if (scenario) script_watch.observe(w, e.day);
        S.ledger.step(w);
        const int64_t today = day_number(e.step_from);
        // Checkpoints (first step at or after the date).
        bool fired = false;  // FC1 resume leg: a checkpoint ran on this step
        auto cp = [&](int id, int month, int day, auto&& fn) {
          const int key = int(w.date & 0xFFFF) * 100 + id;
          if (cp_done[key]) return;
          const int64_t d = day_number(make_date(int(w.date & 0xFFFF), month, day));
          if (day_number(w.date) < d || today >= d) return;  // fires on the step that crosses the date
          cp_done[key] = true;
          fired = true;
          fn();
        };
        cp(1, 10, 1, [&] {
          const Snap oct = take(w, tab.development, active);
          std::printf("\n--- 1 October %d (%s) ---\n", int(w.date & 0xFFFF), ds(w.date).c_str());
          print_snap("october", oct);
          const std::string op = "S" + std::to_string(int(w.date & 0xFFFF)) + ".oct";
          emit_snap(op, oct);
          emit_rows(op + ".rt", pes::ml::rating_metrics::population(w, tab.development, &active));
          if (have_end) emit_moves(op + ".moves", moves(season_end, oct));
          if (have_end) emit_rows(op + ".tm", pes::ml::transfer_metrics::moves(end_world, w, tab.development));
          if (have_end) emit_rows(op + ".tw", pes::ml::transfer_metrics::moves(start_world, w, tab.development));  // 1 July (after the switch) to 1 October
          emit_rows(op + ".tp", pes::ml::transfer_metrics::profile(w, tab.development));
          if (S.ledger.detail) emit_rows(op + ".pd", pes::ml::transfer_metrics::pool_detail(w, tab));
          if (S.ledger.detail) emit_rows(op + ".ix", pes::ml::transfer_metrics::index_detail(w, tab.development));
          mput(op + ".preseason_deals_driver", preseason_deals);
          if (have_end) print_moves("summer window (1 July step to October)", moves(season_end, oct));
          std::printf("[october] preseason deals counted from the driver: %zu (1 July to 31 August)\n", preseason_deals);
          const Inv c = check(w, tab, active);
          emit_inv(op, c);
          state_out(op, w, rng);
          if (run.events) {
            size_t matured = 0;
            for (const auto& pe : w.player_events.pending) matured += pe.matured;
            mput(op + ".player_events.records", w.player_events.pending.size());
            mput(op + ".player_events.matured", matured);
            std::printf("[october] player events: %zu pending records, %zu matured\n", w.player_events.pending.size(), matured);
          }
          print_inv("october", c);
          note(c);
          prev_oct = oct;
        });
        cp(2, 12, 20, [&] {
          dec = take(w, tab.development, active);
          dec_world = w;
          have_dec = true;
          // The next Libertadores and AFC lists as the 5 and 12 December builds see them (sizes needed: 28 groups, 8 playoff, 32 AFC): diagnostic for the continental builds.
          const auto lib = next_libertadores(w, tab);
          const auto afc = next_afc(w, tab);
          std::printf("[december %d] next Libertadores groups %zu (28), playoff %zu (8), AFC %zu (32); stored lists reg 8 %d, reg 9 %d, reg 15 %d\n", int(w.date & 0xFFFF), lib.groups.size(), lib.playoff.size(),
                      afc.size(), int(w.next_entrants.count(8)), int(w.next_entrants.count(9)), int(w.next_entrants.count(15)));
          if (lib.playoff.size() != 8 || lib.groups.size() != 28) {  // the slot rows of targets 9 and 8 as next_libertadores resolves them (holder first)
            std::set<uint32_t> taken;
            if (const uint32_t h = cup_winner(w, 10); h != kInv) taken.insert(h);
            std::vector<SlotTrace> tr;
            (void)slot_qualifiers(w, tab, 9, nullptr, taken, &tr);
            (void)slot_qualifiers(w, tab, 8, nullptr, taken, &tr);
            for (const SlotTrace& r : tr) if (r.club == kInv) std::printf("[december %d] Libertadores target %d: source reg %d position %d: %s\n", int(w.date & 0xFFFF), r.target, r.src, r.pos, r.why);
          }
          const std::string dp = "S" + std::to_string(int(w.date & 0xFFFF)) + ".dec";
          mput(dp + ".next_lib_groups", lib.groups.size()); mput(dp + ".next_lib_playoff", lib.playoff.size()); mput(dp + ".next_afc", afc.size());
        });
        cp(3, 2, 5, [&] {
          feb = take(w, tab.development, active);
          std::printf("\n--- 5 February %d (%s) ---\n", int(w.date & 0xFFFF), ds(w.date).c_str());
          print_snap("february", feb);
          const std::string fp = "S" + std::to_string(int(w.date & 0xFFFF) - 1) + ".feb";
          emit_snap(fp, feb);
          if (have_dec) emit_moves(fp + ".winter_moves", moves(dec, feb));
          if (have_dec) emit_rows(fp + ".tm", pes::ml::transfer_metrics::moves(dec_world, w, tab.development));
          emit_rows(fp + ".tp", pes::ml::transfer_metrics::profile(w, tab.development));
          if (S.ledger.detail) emit_rows(fp + ".pd", pes::ml::transfer_metrics::pool_detail(w, tab));
          if (S.ledger.detail) emit_rows(fp + ".ix", pes::ml::transfer_metrics::index_detail(w, tab.development));
          if (have_dec) print_moves("winter window (20 December to 5 February)", moves(dec, feb));
          const Inv c = check(w, tab, active);
          emit_inv(fp, c);
          state_out(fp, w, rng);
          print_inv("february", c);
          note(c);
        });
        if (run.resume && (fired || run.resume_every)) {
          // FC1 save / resume leg: continue from a session save of this step (World, generator, second generator), as a resumed career would.
          const auto before = world_state::snapshot(w, gen);
          WorldSave ws = load_world(save_session(w, gen, &alt));
          if (!ws.rng || !ws.alt || world_state::snapshot(ws.world, *ws.rng) != before) {
            std::printf("\nRESUME ROUND TRIP CHANGED THE STATE at %s\n", ds(w.date).c_str());
            std::exit(5);
          }
          world = std::move(ws.world);
          gen = *ws.rng;
          alt = *ws.alt;
          ++resumes;
        }
        break;
      }
    }
  };
  // The first switch is this year's 1 July when the run starts before it, else next year's.
  const int first_switch_year = start_year + (day_number(w.date) >= day_number(make_date(start_year, 7, 1)) ? 1 : 0);
  const uint32_t until = make_date(first_switch_year + seasons - 1, 10, 1);
  if (const char* folder = std::getenv("PES_AUDIT_SAVES_CHECK")) return check_save_trail(folder, tab, until, opt) == 0 ? 0 : 6;
  std::optional<SaveTrail> trail;
  if (const char* folder = std::getenv("PES_AUDIT_SAVES")) trail.emplace(folder);
  const RunObserver watch = !trail ? RunObserver(observe) : RunObserver([&](const RunEvent& e, const World& now, const pes::competition::Xorshift128& r) {
    if (e.stage == RunStage::BeforeStep) {
      if (!scenario && steps) trail->after_step(w, gen, alt);  // nothing happens between two steps of an unattended career
      trail->before_step(w, gen, alt);
    }
    observe(e, now, r);
  });
  try {
    const auto stopped = [&] { aborted = true; abort_reason = "the dismissed manager has no offer of a club on " + ds(w.date); };
    if (!scenario) {
      if (run_until(world, tab, gen, until, opt, watch).must_choose_club) stopped();
      if (trail) trail->after_step(w, gen, alt);
    } else {
      // IA2: one day step at a time; the scripted user acts between the steps (plan sees no generator; apply draws only the game's).
      while (day_number(w.date) < day_number(until)) {
        if (run_until(world, tab, gen, until, opt, watch, 1).must_choose_club) { stopped(); break; }
        if (trail) trail->after_step(w, gen, alt);
        ia2::apply(world, tab, gen, ia2::plan(w, tab, *scenario, script_state), script_state, script_watch);
        status_watch.check(w);
      }
    }
  } catch (const std::exception& e) {
    aborted = true; abort_reason = std::string("exception ") + e.what() + " at " + ds(w.date);
  }
  (void)pre_deal_date;
  if (aborted) std::printf("\nRUN STOPPED: %s\n", abort_reason.c_str());
  for (const std::string& s : agent_issues) std::printf("agents issue: %s\n", s.c_str());
  for (const std::string& s : unsupported) std::printf("unsupported: %s\n", s.c_str());
  if (std::getenv("PES_AUDIT_POSTS")) for (const auto& [k, n] : post_events) mput("run.posts." + k, std::to_string(n));
  if (opt.scout_day) { std::printf("scout: %zu steps\n", scout_steps); mput("run.scout_steps", std::to_string(scout_steps)); }
  if (run.events) {
    size_t total = 0;
    for (const auto& [ty, n] : event_posts) { std::printf("player events: type %d posted %zu\n", ty, n); mput("run.player_events.type" + std::to_string(ty), n); total += n; }
    if (run.resume) { std::printf("resume round trips: %zu\n", resumes); mput("run.resumes", resumes); }
    if (opt.player_event_offers) {
      std::printf("player event offers: queued %zu, posted by the flush %zu, list-1 slots opened (message 46) %zu, most list-1 slots %zu, queue left %zu\n",
                  offers_queued, offers_flushed, offers_posted, max_list1, w.deals.empty() ? size_t(0) : w.agents.deal_queue.size());
      mput("run.offers.queued", offers_queued); mput("run.offers.flushed", offers_flushed); mput("run.offers.posted", offers_posted);
      mput("run.offers.max_list1", max_list1); mput("run.offers.queue_left", w.agents.deal_queue.size());
    }
    if (w.deals.entries_known) {
      std::printf("user renewals: message 101 A %zu, B %zu, accepted %zu\n", renew_a, renew_b, renew_accepted);
      mput("run.renewals.a", renew_a); mput("run.renewals.b", renew_b); mput("run.renewals.accepted", renew_accepted);
    }
    mput("run.player_events.posts", total);
  }
  if (scenario) {
    const std::string sn = ia2::scenario_name(*scenario);
    for (const auto& [k, v] : script_watch.counts.n) {
      std::printf("IA2 %s %s before=%zu after=%zu\n", sn.c_str(), k.c_str(), v[0], v[1]);
      mput("ia2." + sn + "." + k + ".before", v[0]); mput("ia2." + sn + "." + k + ".after", v[1]);
    }
    for (const auto& [k, v] : script_watch.counts.reasons) std::printf("IA2 %s first reason %s: %s\n", sn.c_str(), k.c_str(), v.c_str());
    for (const auto& [k, v] : script_watch.counts.issues) std::printf("IA2 %s issue x%zu %s\n", sn.c_str(), v, k.c_str());
    const UnsupportedBoundary& b = w.deals.first_unsupported;
    std::printf("IA2 %s boundary %s date=%s contract=%d text=%s\n", sn.c_str(), b.set() ? "set" : "none", b.set() ? ds(b.date).c_str() : "-", b.set() ? int(b.contract) : -1,
                b.set() ? script_watch.counts.boundary_text.c_str() : "-");
    mput("ia2." + sn + ".boundary.set", int(b.set()));
    if (b.set()) { mput("ia2." + sn + ".boundary.date", ds(b.date)); mput("ia2." + sn + ".boundary.contract", int(b.contract)); }
  }
  if (scenario || status_watch.violations) {  // a default run says nothing here unless the invariant broke
    std::printf("IA2 status transition violations: %zu%s%s\n", status_watch.violations, status_watch.first.empty() ? "" : "; first: ", status_watch.first.c_str());
    for (const auto& [k, v] : status_watch.histogram) { std::printf("IA2 status transitions %s: %zu\n", k.c_str(), v); mput("ia2.status." + k, v); }
    mput("ia2.status.violations", status_watch.violations);
  }
  std::printf("\nEND at %s after %zu day steps, %d season switches\n", ds(w.date).c_str(), steps, switches_done);
  std::printf("first date each invariant exceeded the start baseline:\n");
  for (const auto& [k, v] : first_break) std::printf("   %s: %s\n", k.c_str(), v.c_str());
  if (pes::ml::g_remove_observer) std::printf("REMOVALS total %zu, map differs from the old shortcut %zu\n", S.removal_total, S.removal_differ);
  mput("run.switches", switches_done); mput("run.day_steps", steps); mput("run.aborted", int(aborted)); mput("run.abort_reason", abort_reason.empty() ? "-" : abort_reason);
  mput("run.end_date", ds(w.date)); mput("run.family_failures", family_failures); mput("run.entrant_list_failures", list_failures);
  write_metrics();
  std::printf("competition family failures (expected family not created, unplayed or without a decided winner): %zu\n", family_failures);
  std::printf("builds whose CL / EL entrant lists are not 16 / 24 / 40: %zu\n", list_failures);
  std::printf("audit done\n");
  for (const auto& [k, d] : S.hard_breaks) std::printf("STRUCTURAL INVARIANT BROKEN: %s first at %s\n", k.c_str(), d.c_str());
  mput("run.hard_invariant_breaks", S.hard_breaks.size());
  // Exit codes: 6 (scripted run) an illegal contract status transition, 3 the run stopped (exception or stalled date), 4 a structural invariant broke, 2 (with PES_AUDIT_STRICT_FAMILIES=1) a competition family failed.
  if (aborted) return 3;
  if (!S.hard_breaks.empty()) return 4;
  if (scenario && status_watch.violations) return 6;  // IA2-2: a contract's status moved a way the rules do not allow
  if ((family_failures || list_failures) && std::getenv("PES_AUDIT_STRICT_FAMILIES") && std::string(std::getenv("PES_AUDIT_STRICT_FAMILIES")) == "1") return 2;
  return 0;
}
