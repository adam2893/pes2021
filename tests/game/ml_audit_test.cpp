// Five-season gap audit of the Master League model (guide track C). AUDIT ONLY: nothing here changes simulation
// behaviour. One early season-1 EditData dump is loaded; from it the day driver (run_day), the 1 July season switch,
// the season build and the preseason deal model run for several seasons with nothing from later dumps, logs or RNG
// states. The only inputs are the start dump, the exe's tables and a fixed generator seed.
//
// The driver below does what a host would do and no more: stop at 1 July, run run_season_switch and run_season_build,
// then run_preseason_day for 1..31 July. Match results are the model's stand-in generator (approximate).
//
// The test never fails on a finding: it prints invariant counts, realism numbers and the first day each invariant broke.
// It is a separate ctest target (audit_five_seasons), not an exact replay. Skips (77) without PES_DATA / PES_PRIVATE.
//   PES_AUDIT_START   start dump relative to PES_PRIVATE (default probe38/edit38_1.bin)
//   PES_AUDIT_SEASONS season switches to run (default 5)
//   PES_AUDIT_USER    cpu (default: the user club is flagged as a CPU club) or idle (kept as the user club, nobody drives it)
//   PES_AUDIT_REFS    colon-separated dumps (relative to PES_PRIVATE): print their snapshot only, no run ("list" mode)
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <fstream>
#include <iterator>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "competition/standings.h"
#include "ml/ml_day.h"
#include "ml/season_build.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"
#include "team/rating.h"

using namespace pes::ml;
static const uint32_t kInv = pes::competition::kInvalidTeamHandle;

static std::vector<uint8_t> slurp(const std::string& p) {
  std::ifstream f(p, std::ios::binary);
  return std::vector<uint8_t>((std::istreambuf_iterator<char>(f)), {});
}
static std::string g_overdue_note;
static uint32_t g_user_handle = 0xFFFFFFFFu;  // the dump's user club (the audit may have flagged it as a CPU club)
static bool is_club(const Team& t) { return t.kind != 0 && !t.non_club; }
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
  size_t clubs = 0, in_use = 0, rostered = 0, free_pool = 0, under18 = 0, under11 = 0;
  Dist squad, age, rating, team_rating, wage_bill, wage;
  std::vector<int32_t> club_of;   // per player index: club team index or -1
  std::vector<uint8_t> on_loan;   // loan_end set
  std::vector<int> age_of;
};

static int rating_of(const World& w, const MlTables& t, uint32_t idx) {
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

static Snap take(const World& w, const MlTables& t, const std::set<uint32_t>& active) {
  Snap s;
  s.date = w.date;
  s.club_of.assign(w.players.size(), -1);
  s.on_loan.assign(w.players.size(), 0);
  s.age_of.assign(w.players.size(), 0);
  std::vector<int> squad, ages, ratings, trs, bills, wages;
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
    }
    if (!r.empty()) trs.push_back(pes::team::team_rating(r));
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
  s.wage_bill = dist(bills); s.wage = dist(wages);
  return s;
}

static void print_snap(const char* label, const Snap& s) {
  std::printf("[%s %s] clubs %zu, records in use %zu, rostered %zu, free pool (not youth) %zu, squads under 18: %zu, under 11: %zu\n", label, ds(s.date).c_str(),
              s.clubs, s.in_use, s.rostered, s.free_pool, s.under18, s.under11);
  std::printf("   smallest squad belongs to %s\n", s.smallest == g_user_handle ? "the dump's user club" : "another club");
  std::printf("   squad size %s\n   age %s\n   player rating %s\n   team rating %s\n   club wage bill %s\n   wage %s\n", dstr(s.squad).c_str(),
              dstr(s.age).c_str(), dstr(s.rating).c_str(), dstr(s.team_rating).c_str(), dstr(s.wage_bill).c_str(), dstr(s.wage).c_str());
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

// ---- invariants ------------------------------------------------------------------------------------------------
using Inv = std::map<std::string, size_t>;
// pre_switch: the state at 1 July before the switch, where loans ending 30 June are due to return in the switch itself.
static Inv check(const World& w, const MlTables& t, const std::set<uint32_t>& active, bool pre_switch = false) {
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
        if (!ow || !is_club(*ow)) ++c["loan_owner_invalid"];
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
      if (h->roster.size() < 11 || a->roster.size() < 11) {
        ++c[done ? "played_record_with_a_side_below_11_players" : "unplayed_record_with_a_side_below_11_players"];
        c["reg_" + std::to_string(m.reg) + (done ? "_played_side_below_11" : "_unplayed_side_below_11")]++;
      }
    }
    if (!done && teams && has_date(m.date) && day_number(m.date) < today) {
      ++c["overdue_unplayed_record"];
      if (!g_overdue_note.empty()) continue;
      char b[160];
      std::snprintf(b, sizeof b, "first overdue record: reg %d round 0x%X dated %s, sides' rosters %zu / %zu", m.reg, m.round, ds(m.date).c_str(), w.team_of(m.home)->roster.size(), w.team_of(m.away)->roster.size());
      g_overdue_note = b;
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

static void print_inv(const char* label, const Inv& c) {
  std::string s;
  for (const auto& [k, v] : c) s += "\n     " + k + " = " + std::to_string(v);
  std::printf("[%s] invariant counts%s\n", label, s.empty() ? ": none" : s.c_str());
  if (c.count("overdue_unplayed_record") && !g_overdue_note.empty()) { std::printf("   %s\n", g_overdue_note.c_str()); g_overdue_note.clear(); }
}

static std::vector<std::string> split(const std::string& s, char sep) {
  std::vector<std::string> v;
  std::stringstream ss(s);
  std::string x;
  while (std::getline(ss, x, sep)) if (!x.empty()) v.push_back(x);
  return v;
}

int main() {
  std::setvbuf(stdout, nullptr, _IOLBF, 0);
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !*data || !priv || !*priv) { std::printf("PES_DATA or PES_PRIVATE unset: skipped\n"); return 77; }
  auto tab = pes::platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  tab.derbies = pes::platform::read_derbies(data);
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
      g_user_handle = g.user_team() ? g.user_team()->handle : kInv;
      std::printf("== %s date %s day %d year %d, match records %zu\n", r.c_str(), ds(g.date).c_str(), g.day, g.year, g.matches.size());
      const Snap gs = take(g, tab, act);
      print_snap("game", gs);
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
    return 0;
  }

  const std::string start_rel = std::getenv("PES_AUDIT_START") ? std::getenv("PES_AUDIT_START") : "probe38/edit38_1.bin";
  const int seasons = std::getenv("PES_AUDIT_SEASONS") ? std::atoi(std::getenv("PES_AUDIT_SEASONS")) : 5;
  const bool idle = std::getenv("PES_AUDIT_USER") && std::string(std::getenv("PES_AUDIT_USER")) == "idle";
  const auto raw = slurp(std::string(priv) + "/" + start_rel);
  if (raw.empty()) { std::printf("start dump %s missing: skipped\n", start_rel.c_str()); return 77; }
  World w = pes::platform::load_ml_world(raw);
  size_t user_teams = 0;
  for (Team& tm : w.teams) if (tm.user) { ++user_teams; g_user_handle = tm.handle; if (!idle) tm.user = false; }
  const std::set<uint32_t> active = competing_clubs(w);
  std::printf("AUDIT start %s: date %s, day %d, %zu teams, %zu club teams competing, %zu players, %zu match records, user club policy: %s (%zu user team(s) in the dump), finance loaded %d\n",
              start_rel.c_str(), ds(w.date).c_str(), w.day, w.teams.size(), active.size(), w.players.size(), w.matches.size(), idle ? "idle (still the user club)" : "CPU (flag cleared)",
              user_teams, int(w.finance.loaded));
  std::printf("tables: rating %d, dev %d, season_dev %d, regen %d, renewal %d, finance %d, player-event rows %d (hidden-fallback paths run when a table is missing)\n", int(tab.rating.complete()),
              int(tab.dev.complete()), int(tab.season_dev.complete()), int(tab.regen.complete()), int(tab.renew.loaded), int(tab.finance.complete()), int(tab.pe.complete()));
  print_snap("start", take(w, tab, active));
  print_inv("start", check(w, tab, active));
  print_families("start", w);

  pes::competition::Xorshift128 rng;
  rng.s = {123456789u, 362436069u, 521288629u, 88675123u};
  MlOptions opt;
  opt.sim_user_matches = true;

  const int start_year = int(w.date & 0xFFFF);
  int switches_done = 0;
  int last_switch_year = 0;
  size_t steps = 0, stalls = 0;
  Snap season_end;  // state at the step that reaches 1 July, before the switch
  Snap prev_oct;    // 1 October snapshot of the previous season
  bool have_end = false;
  std::map<int, bool> cp_done;  // checkpoint key (year * 100 + id)
  struct SeasonCounters { size_t played = 0, playoffs = 0, groups = 0, kos = 0, lists = 0, builds = 0, cwc = 0, fills = 0, released = 0, ko_draws = 0, steps = 0; } sc;
  std::set<int> first_regs;
  Snap dec, feb;
  bool have_dec = false;
  std::map<std::string, std::string> first_break;  // invariant -> first date it was non-zero (beyond the start baseline)
  const Inv base = check(w, tab, active);
  auto note = [&](const Inv& c) {
    for (const auto& [k, v] : c) {
      const auto b = base.find(k);
      if (v > (b == base.end() ? 0 : b->second) && !first_break.count(k)) first_break[k] = ds(w.date) + " (" + std::to_string(v) + ")";
    }
  };
  const int64_t end_guard = day_number(make_date(start_year + seasons + 2, 1, 1));
  bool aborted = false;
  std::string abort_reason;

  auto season_close = [&](int year) {
    // Called at 1 July `year`, before the switch: the season that ends.
    const int64_t j1 = day_number(make_date(year, 7, 1));
    season_end = take(w, tab, active);
    have_end = true;
    std::printf("\n=== SEASON END %d (1 July %d, step %zu) ===\n", year - 1, year, steps);
    print_snap("season end", season_end);
    const Inv c = check(w, tab, active, true);
    print_inv("season end", c);
    print_families("season end", w);
    note(c);
    const Comp cp = completion(w, j1 - 366, j1);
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
    std::printf("[season end] counters this season: steps %zu, matches played %zu, playoffs %zu, group stages %zu, knockout stages %zu, ko draws %zu, bracket fills %zu, next lists %zu, continental builds %zu, cwc %zu, contracts released %zu\n",
                sc.steps, sc.played, sc.playoffs, sc.groups, sc.kos, sc.ko_draws, sc.fills, sc.lists, sc.builds, sc.cwc, sc.released);
    {
      static std::map<int, std::vector<uint32_t>> prev_lists;
      std::string s;
      for (int reg : {2, 3, 5, 8, 9, 15}) {
        const auto it = w.reg_teams.find(reg);
        const std::vector<uint32_t> cur = it == w.reg_teams.end() ? std::vector<uint32_t>{} : it->second;
        size_t common = 0;
        for (uint32_t h : cur) common += std::count(prev_lists[reg].begin(), prev_lists[reg].end(), h) > 0;
        s += " " + std::to_string(reg) + ":" + std::to_string(cur.size()) + "(" + std::to_string(common) + " same as last season end)";
        prev_lists[reg] = cur;
      }
      std::printf("[season end] entrant list sizes and overlap with the previous season end:%s\n", s.c_str());
    }
    if (w.finance.loaded && w.user_team())
      std::printf("[season end] user finance: transfer budget %d, wage budget %d, pending expense %d\n", w.finance.transfer, w.finance.wage, w.finance.expense);
    sc = {};
  };

  auto switch_and_build = [&](int year) {
    const auto keys = season_team_keys(w, tab);
    const SwitchReport sw = run_season_switch(w, tab, rng);
    std::printf("[switch %d] retired %zu, renewed %zu, loans returned %zu, regens placed %zu, left as free %zu, developed %zu, deals %zu\n", year, sw.retired,
                sw.renewed, sw.loans_returned, sw.regens_placed, sw.left_ids.size(), sw.developed, sw.deals);
    const size_t records_before = w.matches.size();
    const SeasonBuildReport br = run_season_build(w, tab, rng, &keys);
    std::string kept;
    for (int r : br.kept) kept += (kept.empty() ? "" : ",") + std::to_string(r);
    std::printf("[build %d] regulations touched %zu, lists set %zu, freed %zu, filed %zu, records filed %zu (records %zu -> %zu), records freed unused %zu, undated %zu, kept old list (could not build): %s\n",
                year, br.touched, br.lists_set, br.regs_freed, br.regs_filed, br.records_filed, records_before, w.matches.size(), br.records_freed, br.undated,
                kept.empty() ? "-" : kept.c_str());
    const Inv c = check(w, tab, active);
    print_inv("after build", c);
    print_families("after build", w);
    note(c);
    size_t deals = 0;
    deals += run_preseason_day(w, tab, 181, rng);  // 1 July is day index 181
    std::printf("[preseason] 1 July deals %zu\n", deals);
  };

  uint32_t pre_deal_date = w.date;
  size_t preseason_deals = 0;
  while (day_number(w.date) < end_guard) {
    const int year = int(w.date & 0xFFFF);
    // 1 July: the switch (once per year), then nothing else is special.
    if ((w.date >> 16 & 0xFF) == 7 && (w.date >> 24) == 1 && last_switch_year != year) {
      if (switches_done >= seasons) break;
      season_close(year);
      switch_and_build(year);
      last_switch_year = year;
      ++switches_done;
      pre_deal_date = w.date;
      preseason_deals = 0;
    }
    const int64_t today = day_number(w.date);
    int64_t j1 = day_number(make_date(year + (today >= day_number(make_date(year, 7, 1)) ? 1 : 0), 7, 1));
    MlOptions o = opt;
    const int64_t nx = next_stop_day(w, today);
    if (nx <= 0 || nx > j1) o.stop_date = date_from_day_number(j1);
    if (switches_done >= seasons) {  // after the last switch: stop at 1 October
      const int64_t oct1 = day_number(make_date(year, 10, 1));
      if (today >= oct1) break;
      if (nx <= 0 || nx > oct1) o.stop_date = date_from_day_number(oct1);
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
    DayReport r;
    try {
      run_day(w, tab, rng, &r, o);
    } catch (const std::exception& e) {
      aborted = true; abort_reason = std::string("exception ") + e.what() + " at " + ds(w.date);
      break;
    }
    ++steps;
    ++sc.steps;
    sc.played += r.matches_played; sc.playoffs += r.playoffs_created; sc.groups += r.group_stages_created; sc.kos += r.knockouts_created;
    sc.lists += r.next_lists_built; sc.builds += r.continental_builds; sc.cwc += r.cwc_created; sc.fills += r.bracket_fills; sc.released += r.contracts_released;
    sc.ko_draws += r.ko_draws;
    if (day_number(w.date) <= today) {
      if (++stalls > 5) { aborted = true; abort_reason = "date does not advance at " + ds(w.date); break; }
    } else stalls = 0;
    // Preseason deal days: 1 July .. 31 July, one model day each (day index 181 .. 211); 1 July itself ran after the switch.
    {
      const int64_t j = day_number(make_date(int(w.date & 0xFFFF), 7, 1));
      for (int64_t d = std::max<int64_t>(today + 1, j + 1); d <= day_number(w.date) && d <= j + 30 && last_switch_year == int(w.date & 0xFFFF); ++d)
        preseason_deals += run_preseason_day(w, tab, int(181 + (d - j)), rng);
    }
    // Checkpoints (first step at or after the date).
    auto cp = [&](int id, int month, int day, auto&& fn) {
      const int key = int(w.date & 0xFFFF) * 100 + id;
      if (cp_done[key]) return;
      const int64_t d = day_number(make_date(int(w.date & 0xFFFF), month, day));
      if (day_number(w.date) < d || today >= d) return;  // fires on the step that crosses the date
      cp_done[key] = true;
      fn();
    };
    cp(1, 10, 1, [&] {
      const Snap oct = take(w, tab, active);
      std::printf("\n--- 1 October %d (%s) ---\n", int(w.date & 0xFFFF), ds(w.date).c_str());
      print_snap("october", oct);
      if (have_end) print_moves("summer window (1 July step to October)", moves(season_end, oct));
      std::printf("[october] preseason deals counted from the driver: %zu (1 July to 31 July)\n", preseason_deals);
      const Inv c = check(w, tab, active);
      print_inv("october", c);
      note(c);
      prev_oct = oct;
    });
    cp(2, 12, 20, [&] { dec = take(w, tab, active); have_dec = true; });
    cp(3, 2, 5, [&] {
      feb = take(w, tab, active);
      std::printf("\n--- 5 February %d (%s) ---\n", int(w.date & 0xFFFF), ds(w.date).c_str());
      print_snap("february", feb);
      if (have_dec) print_moves("winter window (20 December to 5 February)", moves(dec, feb));
      const Inv c = check(w, tab, active);
      print_inv("february", c);
      note(c);
    });
    (void)pre_deal_date;
  }
  if (aborted) std::printf("\nRUN STOPPED: %s\n", abort_reason.c_str());
  std::printf("\nEND at %s after %zu day steps, %d season switches\n", ds(w.date).c_str(), steps, switches_done);
  std::printf("first date each invariant exceeded the start baseline:\n");
  for (const auto& [k, v] : first_break) std::printf("   %s: %s\n", k.c_str(), v.c_str());
  std::printf("audit done\n");
  return 0;
}
