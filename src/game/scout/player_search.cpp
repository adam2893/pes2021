#include "scout/player_search.h"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <map>
#include <optional>
#include <stdexcept>

#include "competition/club_ranking.h"
#include "ml/career_values.h"
#include "ml/date.h"
#include "ml/ml_day_internal.h"
#include "ml/regulation_queries.h"
#include "ml/season_build.h"
#include "ml/squad_meter.h"
#include "ml/user_tracker.h"
#include "scout/club_plan.h"
#include "scout/day_calendar.h"
#include "team/rating.h"

namespace pes::scout {
namespace {

constexpr uint32_t kNoTeam = 0xFFFFFFFFu;
// DAT_14351AE28, the "no value" constant (-1 in the image; a runtime value, read from the static data: probable)
constexpr uint32_t kNoValue = 0xFFFFFFFFu;
constexpr int kTotalList = 13;  // lists 0..12 are the positions; list 13 (+0x190) takes everything in total-quota mode
using Getters = std::array<int32_t, pes::team::kGetters>;

using Entry = ml::SearchIndexEntry;  // an index entry (0x18 bytes): ref, team handle, [league value], flags, position mask
struct Cand {  // a position-list entry (0x10 bytes): ref, score, kind
  uint32_t player = 0;
  int32_t score = 0;
  uint32_t kind = 0;
};
struct PoolEntry { uint32_t player = 0, mask = 0; };

// The search context (agent +0x268 + 0x198, fields from +0x690), as PlayerSearch_Context_Reset leaves it.
struct Ctx {
  uint32_t kind = 0xE;
  std::array<int8_t, 13> lo{}, hi{};  // signed bytes, as the game compares them
  int8_t age_lo = 0x0F, age_hi = 0x3F;
  bool check_pos = false;
  uint32_t pos_mask = 0;
  int8_t cls_lo = 0, cls_hi = 7;
  uint16_t nationality = 0xFFFF;
  int8_t tier_lo = 0, tier_hi = 9;
  uint32_t plan_mask = 0xFFFFFFFFu;
  int team_class = 0;
  uint32_t club = kNoTeam;         // +0x6A0, set by Layer_Select
  uint32_t league_handle = kNoTeam;  // +0x694
  uint32_t league_value = kNoValue;  // +0x698
  void reset() {
    const uint32_t keep = club;
    *this = Ctx{};
    lo.fill(0x6D);
    hi.fill(0x28);
    club = keep;
  }
};

struct Proc {
  uint8_t id = 0;
  bool active = false;
  std::array<int, 14> quota{};  // proc +0x1C + 4k; entry 13 is the total quota (+0x50)
  std::array<std::vector<Cand>, 14> lists;
  std::vector<SearchResult> results;
  std::vector<std::pair<uint32_t, bool>> sales;  // the sale list (proc +0x1A8): player index, loan
};

class Search {
 public:
  // `index`: the agent's persistent index (World::agents.index); none = a local one, built at the first pass (the creation-day pass and
  // the pool comparison, which start from a fresh index).
  Search(const ml::World& w, const ml::MlTables& t, pes::competition::Xorshift128& rng, ml::SearchIndex* index = nullptr)
      : w_(w), t_(t), rng_(rng), idx_(index ? index : &own_index_) {
    g_.resize(w.players.size());
    for (size_t i = 0; i < g_.size(); ++i) std::copy_n(w.dev[i].f.begin(), g_[i].size(), g_[i].begin());
    plans_.resize(w.teams.size());
    // Include's "kind-3 team" (EditData_FindTeamByKind 1414BB650, kind 3): the manager's club (ml::detail::manager_team), which exists
    // when the club is played by the CPU (the audit's policy cpu). With none, Team_InvalidHandle would also exclude every club-less record.
    const ml::Team* u = ml::detail::manager_team(w);
    user_ = u ? u->handle : kNoTeam;
  }

  std::vector<uint32_t> pool_for(uint32_t club, uint32_t kind, const std::array<int8_t, 13>& lo, const std::array<int8_t, 13>& hi) {
    start_pass();
    ctx_.club = club;
    set_kind(kind);
    ctx_.lo = lo;
    ctx_.hi = hi;
    std::vector<uint32_t> out;
    for (const PoolEntry& pe : build_pool()) out.push_back(pe.player);
    return out;
  }

  // The sale processes mark players on the World (Player +0x148 bits 17 and 18); `mw` is the same object as the constructor's world.
  void enable_marking(ml::World* mw) { mw_ = mw; }
  const std::vector<std::string>& issues() const { return issues_; }

  // PlayerSearch_BuildLayers (0x140F9BC70) as the index sees it: Rebuild, then Refresh. It draws nothing (FINDINGS session 89). The game
  // runs it in ComAgentComponent_Ctor (0x140F267D0) at every career load; a run calls this at its first step (ml::run_day).
  void build_index() {
    rebuild();
    refresh();
    idx_->built = true;
  }
  // A pass's start (ComAgent_SearchPassClubs 0x140F2B310 and ComAgent_SearchPassLayers 0x140F28240 both begin with
  // PlayerSearch_Index_RefreshIfDue). An index not built yet (a local index, or a pass driven directly on a pass-entry dump without a
  // step) is built here from that day's World; inside a run the step has already built it at load.
  void start_pass() {
    if (!idx_->built) build_index();
    if (transfer_window_date(w_.date)) refresh();  // RefreshIfDue (FUN_14151E340)
  }
  void prepare() { start_pass(); }
  void rebuild_index() {  // PlayerSearch_Index_RebuildStep (0x140F9C130): Rebuild only
    rebuild();
    idx_->built = true;
  }

  void mark_used(uint32_t p) {  // FUN_140F98D40
    const size_t b = size_t(uint32_t(rating_at(p, 0xD) - 0x28));
    if (b < idx_->buckets.size())
      for (Entry& e : idx_->buckets[b]) if (e.player == p) { e.flags = 0; return; }
    for (auto& bk : idx_->buckets)
      for (Entry& e : bk) if (e.player == p) { e.flags = 0; return; }
  }

  // PlayerSearch_Layer_Select (0x140F9AD40): the processes of `set` in order over the club's cached plan.
  ClubSearch layer_club(uint32_t handle, int set) {
    ClubSearch cs;
    const ml::Team* tm = w_.team_of(handle);
    if (!tm) { issue("a layer club without a team record"); return cs; }
    cs.team = size_t(tm - w_.teams.data());
    if (set < 1 || set > 4) { issue("process set " + std::to_string(set) + " does not exist"); return cs; }
    const ClubPlan& plan = plan_of(cs.team);
    ctx_.club = handle;
    const uint8_t first[] = {0, 1, 3, 8, 17}, last[] = {0, 2, 7, 16, 24};
    for (uint8_t id = first[set]; id <= last[set]; ++id) {
      Proc pr;
      pr.id = id;
      run_process(pr, plan, set);
      cs.results.insert(cs.results.end(), pr.results.begin(), pr.results.end());
    }
    return cs;
  }

  std::vector<ClubSearch> run(const AfterClub& after) {
    start_pass();
    std::vector<ClubSearch> out;
    for (size_t i = 0; i < w_.teams.size(); ++i) {
      const ml::Team& tm = w_.teams[i];
      // shortcut: +0x41D != 0 is read as "not the user's" (see club_plan.cpp mark_listed_players); game kind 10 (a second user) not modelled.
      if (!agent_club(tm) || tm.roster.empty() || tm.user) continue;
      ClubSearch cs;
      cs.team = i;
      const ClubPlan& plan = plan_of(i);
      ctx_.club = tm.handle;
      for (uint8_t id = 1; id <= 2; ++id) {  // layer 1's processes in order
        Proc pr;
        pr.id = id;
        run_process(pr, plan);
        cs.results.insert(cs.results.end(), pr.results.begin(), pr.results.end());
      }
      if (after) after(cs, rng_);
      if (!cs.results.empty()) out.push_back(std::move(cs));
    }
    return out;
  }

 private:
  const ml::World& w_;
  const ml::MlTables& t_;
  const TeamSearchFields& fields(const ml::Team& tm) const { return tm.search; }
  pes::competition::Xorshift128& rng_;
  std::vector<Getters> g_;
  std::vector<std::optional<ClubPlan>> plans_;
  ml::SearchIndex own_index_;
  ml::SearchIndex* idx_;
  Ctx ctx_;
  uint32_t user_ = kNoTeam;
  ml::World* mw_ = nullptr;
  std::vector<std::string> issues_;
  std::optional<DayCalendar> cal_;
  std::map<uint32_t, int> team_ratings_;
  // Process 23's map (the sale object's sub-object +0x148, map +0x78): Finance_Player_Value(ref, 0) of every record, filled by
  // PlayerSearch_SaleObject_FillValues (0x140F59360) at the ML setup and at the end of every day step after the switch events
  // (0x140F68760 from ML_DayStep_Outer). The pass executes its deals at its end, so the values at its first use equal that refill
  // (probe 81 leg B SC lines: every miss is a getter our development changed; FINDINGS 2026-12-05 session 87).
  std::vector<int32_t> sale_values_;
  int32_t sale_value(uint32_t p) {
    if (sale_values_.empty())
      for (uint32_t i = 0; i < w_.players.size(); ++i) sale_values_.push_back(ml::record_value(w_, t_.development.rating, i));
    return sale_values_[p];
  }
  void issue(const std::string& s) { if (std::find(issues_.begin(), issues_.end(), s) == issues_.end()) issues_.push_back(s); }
  const DayCalendar& cal() {
    if (!cal_) cal_.emplace(w_, false, issues_);
    return *cal_;
  }

  int rating_at(uint32_t p, int pos) const { return pes::team::position_rating(g_[p], t_.development.rating, pos, 2) & 0xFF; }

  const ClubPlan& plan_of(size_t team) {
    auto& slot = plans_[team];
    if (!slot) slot = mw_ ? agent_club_plan(*mw_, t_, team) : club_plan(w_, t_, team);
    return *slot;
  }

  // Team_ClassOfKind (0x14150D4C0): the kind byte (+0x41C & 0x7F) to a class 1..7.
  int class_of_kind(uint32_t handle) const {
    const ml::Team* tm = w_.team_of(handle);
    // shortcut: kind 0x16 (replaced by the first team of the user's regulation, EditData +0x1789404) is read as the default class 7.
    switch (tm ? tm->kind & 0x7F : 0) {
      case 0: case 7: case 8: case 9: case 10: case 0xb: case 0xc: case 0x10: case 0x32: case 0x33: case 0x34: case 0x35: case 0x45: return 2;
      case 1: case 0x4b: return 3;
      case 2: case 3: case 0xd: case 0xe: case 0xf: case 0x11: case 0x49: return 5;
      case 4: case 0x12: case 0x46: return 1;
      case 0x54: return 4;
      default: return 7;
    }
  }

  // ---- the index (PlayerSearch_Index_Include 0x140F989B0, _Rebuild 0x140F98FD0, _Refresh 0x140F98EE0) ----
  // `excluded`: the rebuild's exclusion list (FUN_140F97E80, ml::queued_deal_players), consulted for players outside the kind-3 team only
  // (PS4 sub_1238220 agrees).
  bool include(uint32_t p, const std::vector<uint32_t>& excluded) const {
    const ml::Player& pl = w_.players[p];
    const uint32_t state = pl.w13c & 0xF;
    return w_.dev[p].present && (pl.f14a & 1) == 0 && state != 3 && state != 5 && state != 6 && pl.team0 != user_ &&
           std::find(excluded.begin(), excluded.end(), p) == excluded.end();
  }

  void rebuild() {
    for (auto& b : idx_->buckets) b.clear();
    std::map<uint32_t, uint32_t> league_values;  // team handle -> league value, per rebuild
    const std::vector<uint32_t> excluded = ml::queued_deal_players(w_.deals);
    for (uint32_t p = 0; p < w_.players.size(); ++p) {
      if (!include(p, excluded)) continue;
      const int r = rating_at(p, 0xD);
      if (uint32_t(r - 0x28) >= 0x46) continue;
      const ml::Player& pl = w_.players[p];
      Entry e;
      e.player = p;
      e.team = pl.team0;
      const uint32_t state = pl.w13c & 0xF;
      uint32_t f = state == 1 ? 0x10 : state == 2 ? 0x18 : state == 4 ? 4 : 0;
      if (ml::days_between(ml::contract_date(pl), w_.date) < 182) f |= 0x18;
      if (pl.f14a & 6) f |= 2;  // +0x148 & 0x60000 = +0x14A bits 1 / 2
      if (e.team != kNoTeam) {
        const ml::Team* tm = w_.team_of(e.team);
        const size_t n = tm ? tm->roster.size() : 0;
        if (n >= 0x23) f |= 0x20;
        if (n >= 0x19) f |= 0x40;
        if (n >= 0x14) f |= 0x80;
        if (n >= 0x17) f |= 0x700;
        // Competition_Regulation_GetLeagueValue (0x14150B7D0) of the team's league regulation (mode 0 = the first league regulation): the
        // regulation row's +0x80, none when no row has the id; the flags 0x3800 are set when there is one.
        auto lv = league_values.find(e.team);
        if (lv == league_values.end()) {
          const auto rw = w_.reg_words.find(ml::first_league_regulation(w_, e.team));
          lv = league_values.emplace(e.team, rw == w_.reg_words.end() ? kNoValue : uint32_t(rw->second.kind)).first;
        }
        e.league_value = lv->second;
        if (e.league_value != kNoValue) f |= 0x3800;
      }
      e.flags = f;
      for (int i = 0; i < 13; ++i)
        if (pes::team::position_flag(g_[p], i) > 1) e.mask |= 1u << i;
      idx_->buckets[size_t(r - 0x28)].push_back(e);
    }
  }

  void refresh() {  // skips entries whose flags are 0, so FUN_140F98D40's marks last until the next rebuild
    for (uint32_t p : ml::offer_table_players(w_.deals)) mark_used(p);  // FUN_140F993A0, first
    for (auto& b : idx_->buckets)
      for (Entry& e : b) {
        if (e.flags == 0) continue;
        const ml::Player& pl = w_.players[e.player];
        if ((pl.w13c & 0x30) != 0 || (pl.w13c & 0xF) == 3) {
          e.flags = 0;
        } else {
          if (pl.f14a & 6) e.flags |= 2;  // +0x148 & 0x60000
          e.team = pl.team0;
        }
      }
  }

  // ---- PlayerSearch_Context_SetKind (0x140F98E20), CoinFlipFilter (0x140F98900) ----
  void set_kind(uint32_t kind) {
    if ((1u << kind & 0x700) != 0) {  // kinds 8..10: the club's league handle slot kind - 8
      const ml::Team* c = w_.team_of(ctx_.club);
      ctx_.league_handle = c && kind - 8 < 3 ? fields(*c).league_slot[kind - 8] : kNoTeam;
    }
    if ((1u << kind & 0x3800) != 0) {  // kinds 11..13: the club's league value slot kind - 11 (+0x66C), none for any other kind
      const ml::Team* c = w_.team_of(ctx_.club);
      ctx_.league_value = c && kind - 11 < 3 ? fields(*c).league_value[kind - 11] : kNoValue;
    }
    ctx_.kind = kind;
  }

  bool coin_flip(const Entry& e) {
    const uint32_t bit = 1u << ctx_.kind;
    if ((e.flags & bit) == 0) return false;
    if ((bit & 0x3800) != 0) {  // kinds 11..13: a coin flip, then the club's league value equals the player's team's
      if (rng_.below(100) >= 50) return false;
      return ctx_.league_value == e.league_value;
    }
    if ((bit & 0x700) == 0) return true;
    if (rng_.below(100) >= 50) return false;
    return ((ctx_.league_handle ^ e.team) & 0xFFFFC000u) == 0;
  }

  // ---- PlayerSearch_BuildPool (0x140F97C40) ----
  std::vector<PoolEntry> build_pool() {
    std::vector<PoolEntry> pool;
    if (ctx_.kind == 0) return pool;
    int lo = ctx_.lo[0], hi = ctx_.hi[0];
    for (size_t i = 1; i < 13; ++i) {
      lo = std::min<int>(lo, ctx_.lo[i]);
      hi = std::max<int>(hi, ctx_.hi[i]);
    }
    for (int r = lo; r < hi; ++r) {  // the maximum itself is not visited
      uint32_t rmask = 0;
      for (int i = 0; i < 13; ++i)
        if (ctx_.lo[size_t(i)] <= r && r <= ctx_.hi[size_t(i)]) rmask |= 1u << i;
      if (rmask == 0 || uint32_t(r - 0x28) >= 0x46) continue;
      for (const Entry& e : idx_->buckets[size_t(r - 0x28)])
        if ((e.mask & rmask) != 0 && e.flags != 0 && coin_flip(e) && e.team != ctx_.club) pool.push_back({e.player, e.mask & rmask});
    }
    return pool;
  }

  // ---- PlayerSearch_MatchCriteria (0x140F98B50) ----
  bool match(uint32_t p) {
    const Getters& g = g_[p];
    if (ctx_.check_pos && !(ctx_.pos_mask >> (uint32_t(g[0]) & 31) & 1)) return false;
    // Player_GetField 0x2D reads the record's age bits (+0x1C bits 0-5) = Player::age
    const int age = w_.players[p].age & 0xFF;
    if (age < ctx_.age_lo || age > ctx_.age_hi) return false;
    const ml::Player& pl = w_.players[p];
    if (ctx_.nationality != 0xFFFF && uint16_t(pl.f144) != ctx_.nationality) return false;
    const int cls = std::min<int>(w_.dev[p].f[0x30] & 0xFF, 7);  // FUN_141517C30
    if (cls < ctx_.cls_lo || cls > ctx_.cls_hi) return false;
    if (pl.team0 == kNoTeam) return true;
    const ml::Team* tm = w_.team_of(pl.team0);
    if (!tm) return false;
    const ClubPlan& plan = plan_of(size_t(tm - w_.teams.data()));  // FUN_140EE1920: the player's club's cached plan
    if (plan.tier < ctx_.tier_lo || plan.tier > ctx_.tier_hi) return false;
    uint32_t flags = 0;  // FUN_140F5D460: the plan entry's flags, 0 when he has none
    for (const PlanEntry& e : plan.squad) if (e.player == p) { flags = e.flags; break; }
    if ((ctx_.plan_mask & flags) == 0) return false;
    return ctx_.team_class == 0 || class_of_kind(pl.team0) == ctx_.team_class;
  }

  void add_result(Proc& pr, const PoolEntry& pe) {  // PlayerSearch_AddResult
    if (pr.quota[kTotalList] != 0) {
      pr.lists[kTotalList].push_back({pe.player, 0, ctx_.kind});
      return;
    }
    for (int b = 0; b < 13; ++b)
      if (pe.mask >> b & 1) pr.lists[size_t(b)].push_back({pe.player, 0, ctx_.kind});
  }

  void sample(Proc& pr) {  // PlayerSearch_SampleCandidates (0x140F98630)
    const std::vector<PoolEntry> pool = build_pool();
    if (pool.empty()) return;
    if (pool.size() < 100) {
      for (const PoolEntry& pe : pool) if (match(pe.player)) add_result(pr, pe);
      return;
    }
    std::vector<uint32_t> pick(100);
    for (uint32_t& v : pick) v = rng_.below(uint32_t(pool.size()));
    std::sort(pick.begin(), pick.end());
    pick.erase(std::unique(pick.begin(), pick.end()), pick.end());
    for (uint32_t i : pick) if (match(pool[i].player)) add_result(pr, pool[i]);
  }

  // PlayerSearch_FillPositionQuotas (0x140FB5510) over the first `n` kinds of a try table (a zero ends it)
  void fill_quotas(Proc& pr, const int32_t* tries, size_t n) {
    const int total = pr.quota[kTotalList];
    for (size_t ti = 0; ti < n; ++ti) {
      const int kind = tries[ti];
      if (kind == 0) return;
      set_kind(uint32_t(kind));
      sample(pr);
      if (total == 0) {
        bool met = true;
        for (size_t k = 0; k < 13 && met; ++k) met = pr.lists[k].size() >= size_t(pr.quota[k]);
        if (met) return;
      } else {
        size_t sum = 0;  // lists 0..12 only: the total list (13) is not counted, so total mode runs every try
        for (size_t k = 0; k < 13; ++k) sum += pr.lists[k].size();
        if (sum >= size_t(total)) return;
      }
    }
  }

  // ---- the two layer-1 processes (CreateLayerProcesses kind 1... plan kind 2: vtables 0x1427FAA40 and 0x1427FAA80) ----
  void quota_p1(Proc& pr, const ClubPlan& plan) {  // 0x140FB2870
    if (plan.squad.size() < 18) {
      pr.active = true;
      pr.quota[kTotalList] = int(18 - plan.squad.size());
    }
  }

  void quota_p2(Proc& pr, const ClubPlan& plan) {  // ComAgent_TopUpPositions 0x140FB28A0
    std::array<int, 14> group{};
    for (const PlanEntry& e : plan.squad) if (e.reg_pos >= 0 && e.reg_pos < 13) ++group[size_t(e.reg_pos)];
    auto sum = [&](size_t a, size_t b) { int s = 0; for (size_t i = a; i <= b; ++i) s += group[i]; return s; };
    if (group[0] == 0) {
      pr.active = true;
      ++pr.quota[0];
    }
    // groups 1..3, 4..8 and 9..12 (the stack buffer's byte ranges 0..2, 3..7, then the next four); missing counts to 4, 5 and 3
    const struct { size_t first, last; int want; uint32_t bound; size_t base; } rows[] = {{1, 3, 4, 3, 1}, {4, 8, 5, 5, 4}, {9, 12, 3, 4, 9}};
    for (const auto& r : rows) {
      const int have = sum(r.first, r.last);
      if (have >= r.want) continue;
      pr.active = true;
      for (int m = r.want - have; m > 0; --m) {
        const size_t slot = r.base + rng_.below(r.bound);
        if (slot < 14) ++pr.quota[slot];
      }
    }
  }

  void criteria_p1(Proc& pr, const ClubPlan& plan) {  // PlayerSearch_Criteria_SimilarRating 0x140FB1970
    const uint8_t lo = uint8_t(plan.average - 3), hi = uint8_t(plan.average + 3);  // byte arithmetic, as the game
    const uint8_t rlo = lo > 0x28 ? lo : 0x28, rhi = hi < 0x6D ? hi : 0x6D;
    uint32_t mask = 0;
    for (size_t i = 0; i < 13; ++i) {
      ctx_.lo[i] = int8_t(rlo);
      ctx_.hi[i] = int8_t(rhi);
      if (plan.starters_at[i] != 0) mask |= 1u << i;
    }
    ctx_.pos_mask = mask;
    ctx_.check_pos = true;
    fill_quotas(pr, t_.transfers.search.tries_l1.data(), 4);
  }

  void criteria_p2(Proc& pr, const ClubPlan& plan) {  // PlayerSearch_Criteria_QuotaSimilarRating 0x140FB1A30
    const uint8_t lo = uint8_t(plan.average - 3), hi = uint8_t(plan.average + 3);
    const uint8_t rlo = lo > 0x28 ? lo : 0x28, rhi = hi < 0x6D ? hi : 0x6D;
    for (size_t i = 0; i < 13; ++i)
      if (pr.quota[i] != 0) {
        ctx_.lo[i] = int8_t(rlo);
        ctx_.hi[i] = int8_t(rhi);
        ctx_.pos_mask |= 1u << i;
      }
    ctx_.check_pos = true;
    fill_quotas(pr, t_.transfers.search.tries_l1.data(), 4);
  }

  // Slot 5 (0x140FB4D20 through the jump stub 0x140F9BEC0, then 0x140FB4DF0, 0x140FB4EB0, 0x140FB50B0): every list entry's score.
  // The chain is entered at the set's level (set 1 at 4D20, set 2 at 4DF0, set 3 at 4EB0, set 4 at 50B0; each calls the next): `stage` 1..4.
  void score(Proc& pr, const ClubPlan& plan, int stage) {
    const size_t tier = std::min<size_t>(plan.tier, 9);  // shortcut: the tables hold 10 tiers; a larger byte is clamped
    const int avg = plan.average;
    const ml::Team& club = *w_.team_of(plan.team);
    const TeamSearchFields& cf = fields(club);
    const int club_class = class_of_kind(plan.team);
    size_t best_age = 0;  // the first maximum of the squad mix's age shares (+0x655..+0x657)
    for (size_t i = 1; i < 3; ++i) if (club.mix_age_share[best_age] < club.mix_age_share[i]) best_age = i;
    const bool cap_ok = (cf.w63c & 0x18000000) == 0 || (cf.w63c & 0x60000000) == 0;
    for (size_t k = 0; k < 14; ++k)
      for (Cand& c : pr.lists[k]) {
        const uint32_t p = c.player;
        const ml::Player& pl = w_.players[p];
        const int r = rating_at(p, int(k) == kTotalList ? 0xD : int(k));
        // FUN_140F9BEC0: closeness to the squad average; the double |d| is truncated into a signed byte
        const int8_t d = int8_t(std::abs(int8_t(uint8_t(r - avg))));
        if (stage <= 1 && d <= 3) c.score += 3 - d;
        // FUN_140FB4DF0: inside the tier's rating band
        if (stage <= 2 && t_.transfers.search.tier_band[tier * 2] <= r && r <= t_.transfers.search.tier_band[tier * 2 + 1]) ++c.score;
        // FUN_140FB4EB0: the total list rates him at his registered position
        const int pos = int(k) == kTotalList ? g_[p][0] : int(k);
        const int r2 = int(k) == kTotalList ? rating_at(p, pos) : r;
        const int low = plan.low[size_t(pos) % 13];
        const int step = r2 >= low ? 4 : r2 >= low - 5 ? 8 : r2 >= low - 10 ? 0x10 : 0x80;  // FUN_140F5D420
        const int age = w_.players[p].age & 0xFF;
        if (stage <= 3) {
          if (step == 8 || step == 0x10) ++c.score;
          if (avg + 5 <= r2) ++c.score;
          if (r2 <= avg - 5) ++c.score;
          if (age < 0x1C) ++c.score;
          if (age < 0x14 && r2 > 0x40) ++c.score;
          if (pl.team0 != kNoTeam && class_of_kind(pl.team0) == club_class) ++c.score;
        }
        // FUN_140FB50B0: the club's regions, leagues and links
        for (uint16_t reg : cf.region3) if (uint16_t(pl.f144) == reg) ++c.score;
        if (pl.team0 != kNoTeam) {
          const uint32_t th = pl.team0 >> 14;
          for (uint32_t h : cf.league_slot) if (th == h >> 14) ++c.score;
          // A team in no first league gives 0xFFFF, as Competition_Team_FirstLeagueRegulation (0x141510160) returns.
          const uint16_t lr = uint16_t(ml::first_league_regulation(w_, pl.team0));
          for (uint16_t reg : cf.region3) if (lr == reg) ++c.score;
          for (uint32_t h : cf.link_a) if (th == h >> 14) ++c.score;
          for (uint32_t h : cf.link_b) if (th == h >> 14) c.score -= 100;
        }
        const int cls = std::min<int>(w_.dev[p].f[0x30] & 0xFF, 7);
        const int band = age <= 23 ? 0 : age < 29 ? 1 : 2;  // FUN_141512F90
        if (size_t(band) == best_age) ++c.score;
        if (cap_ok && cls <= t_.transfers.search.tier_field_max[tier]) ++c.score;
      }
  }

  // Slot 6 (0x140FB4A10): per list sort by score, take the quota (at least one of a non-empty list), mark them used; then FUN_140F5DB40.
  void collect(Proc& pr, const ClubPlan& plan) {
    for (size_t k = 0; k < 14; ++k) {
      auto& list = pr.lists[k];
      if (list.empty()) continue;
      pes::competition::msvc_sort(list, [](const Cand& a, const Cand& b) { return a.score > b.score; });
      size_t taken = 0;
      do {
        const Cand& c = list[taken];
        pr.results.push_back({plan.team, c.player, pr.id, c.kind});
        mark_used(c.player);
        ++taken;
      } while (taken < size_t(pr.quota[k]) && taken < list.size());
    }
    // FUN_140F5DB40: sorted by player reference (the index), equal references collapsed to the first
    std::stable_sort(pr.results.begin(), pr.results.end(), [](const SearchResult& a, const SearchResult& b) { return a.player < b.player; });
    pr.results.erase(std::unique(pr.results.begin(), pr.results.end(), [](const SearchResult& a, const SearchResult& b) { return a.player == b.player; }),
                     pr.results.end());
  }

  // ---- the layer processes of sets 2 and 3 (ids 3..16, vtables 0x1427FAAC0..0x1427FADC0) ----
  static bool is_sale(uint8_t id) { return id == 5 || id == 6 || id == 7 || (id >= 13 && id <= 16) || id >= 21; }
  uint8_t band_lo(const ClubPlan& p) const { return t_.transfers.search.tier_band[std::min<size_t>(p.tier, 9) * 2]; }
  uint8_t band_hi(const ClubPlan& p) const { return t_.transfers.search.tier_band[std::min<size_t>(p.tier, 9) * 2 + 1]; }
  static uint8_t clamp_lo(uint8_t v) { return v > 0x28 ? v : 0x28; }  // the criteria clamp every range written to 0x28..0x6D, as bytes
  static uint8_t clamp_hi(uint8_t v) { return v < 0x6D ? v : 0x6D; }
  void range(size_t i, uint8_t lo, uint8_t hi) {
    ctx_.lo[i] = int8_t(lo);
    ctx_.hi[i] = int8_t(hi);
    ctx_.pos_mask |= 1u << i;
  }
  void tier_window(const ClubPlan& plan, int lo, int hi) {
    ctx_.tier_lo = int8_t(uint8_t(plan.tier + lo));
    ctx_.tier_hi = int8_t(uint8_t(plan.tier + hi));
  }
  void sell(Proc& pr, const ClubPlan& plan, size_t squad_index, bool loan) {
    pr.active = true;
    pr.sales.push_back({plan.squad[squad_index].player, loan});
  }
  // FUN_140FB4C70: the integer average age of a list of plan entries, 0 when empty.
  static uint32_t average_age(const ClubPlan& plan, const std::vector<uint32_t>& list) {
    if (list.empty()) return 0;
    uint32_t sum = 0;
    for (uint32_t i : list) sum += uint32_t(plan.squad[i].age);
    return sum / uint32_t(list.size());
  }
  // Calendar_EventStartedThisSeason(3, today) and not Calendar_EventPassedThisSeason(5, today): the gate of ids 8 and 9.
  bool gate_3_not_5() { return cal().started(3, w_.date) && !cal().passed(5, w_.date); }

  // slot 3 of ids 3..16: the quotas (or, for the sale processes, the sale list)
  void quota_layer(Proc& pr, const ClubPlan& plan) {
    const auto flags_of = [&](uint32_t i) { return plan.squad[i].flags; };
    switch (pr.id) {
      case 3:  // ReplaceBelowTierMin 0x140FB2A50
        for (uint32_t i : plan.starters)
          if (plan.squad[i].rating < band_lo(plan)) {
            pr.active = true;
            if (plan.squad[i].slot_pos < 14) ++pr.quota[size_t(plan.squad[i].slot_pos)];
          }
        break;
      case 4:  // GoalkeeperMin3 0x140FB2AF0
        if (plan.by_pos[0].size() < 3) {
          pr.active = true;
          pr.quota[0] = int(3 - plan.by_pos[0].size());
        }
        break;
      case 5:  // SaleAboveTierMax 0x140FB2B30
        for (uint32_t i : plan.by_rating) {
          if (plan.squad[i].rating <= band_hi(plan)) break;
          sell(pr, plan, i, false);
        }
        break;
      case 6:  // SaleUnusedPlayers 0x140FB2C80
        for (uint32_t i = 0; i < plan.squad.size(); ++i) if (plan.squad[i].slot_pos == 13) sell(pr, plan, i, false);
        break;
      case 7:  // surplus per position 0x140FB2DC0
        for (size_t pos = 0; pos < 13; ++pos) {
          const auto& list = plan.by_pos[pos];
          const int k = int(list.size()) - int(plan.starters_at[pos]);
          if (k <= 3) continue;
          pr.active = true;
          int pushed = 0;
          for (size_t j = list.size(); j > 0;) {
            sell(pr, plan, list[--j], false);
            if (++pushed >= k - 3) break;
          }
        }
        break;
      case 8:  // AgeingStarterNoCover 0x140FB3650
        if (!gate_3_not_5()) break;
        for (size_t pos = 1; pos < 13; ++pos) {
          const auto& list = plan.by_pos[pos];
          bool old_starter = false;
          for (uint32_t i : list) if (plan.squad[i].age >= 0x21 && (flags_of(i) & 4)) { old_starter = true; break; }
          if (!old_starter) continue;
          int young_cover = 0;
          for (uint32_t i : list) if (plan.squad[i].age < 0x21 && (flags_of(i) & 8)) ++young_cover;
          if (young_cover == 0) { pr.active = true; ++pr.quota[pos]; }
        }
        break;
      case 9:  // PositionWithoutCover 0x140FB3740
        if (!gate_3_not_5()) break;
        for (size_t pos = 0; pos < 13; ++pos) {
          const auto& list = plan.by_pos[pos];
          if (list.empty()) continue;
          bool any = false;
          for (uint32_t i : list) if (flags_of(i) & 0x18) { any = true; break; }
          if (!any) { pr.active = true; ++pr.quota[pos]; }
        }
        break;
      case 10:  // StarterBelowAverage 0x140FB2F60
        for (uint32_t i : plan.starters)
          if (int(plan.squad[i].rating) <= int(plan.average) - 6) {
            pr.active = true;
            if (plan.squad[i].slot_pos < 14) ++pr.quota[size_t(plan.squad[i].slot_pos)];
          }
        break;
      case 11:  // ReplaceOldestStarter 0x140FB2FB0
        if (average_age(plan, plan.starters) > 0x1D) {
          uint32_t best = 0;
          int pos = 13;
          for (uint32_t i : plan.starters)
            if (plan.squad[i].slot_pos != 0 && uint32_t(plan.squad[i].age) > best) { pos = plan.squad[i].slot_pos; best = uint32_t(plan.squad[i].age); }
          pr.active = true;
          if (pos < 14) pr.quota[size_t(pos)] = 1;
        }
        break;
      case 12: {  // NoYoungTalent 0x140FB3030
        bool any = false;
        for (const PlanEntry& e : plan.squad) if (e.flags & 0x20) { any = true; break; }
        if (!any) { pr.active = true; pr.quota[kTotalList] = 1; }
        break;
      }
      case 13:  // SaleExcessCover 0x140FB3060
        for (size_t pos = 0; pos < 13; ++pos) {
          const auto& list = plan.by_pos[pos];
          int starters = 0, covers = 0;
          for (uint32_t i : list) {
            if (flags_of(i) & 4) ++starters;
            else if (flags_of(i) & 8) ++covers;
          }
          if (starters > covers || covers - starters <= 1) continue;
          pr.active = true;
          int pushed = 0;
          for (size_t j = list.size(); j > 0;) {
            sell(pr, plan, list[--j], false);
            if (++pushed >= covers - starters - 1) break;
          }
        }
        break;
      case 14:  // SaleExcessBelowCover 0x140FB3220
        for (size_t pos = 0; pos < 13; ++pos) {
          const auto& list = plan.by_pos[pos];
          int below = 0;
          for (uint32_t i : list) if (flags_of(i) & 0x10) ++below;
          if (below <= 1) continue;
          pr.active = true;
          int pushed = 0;
          for (size_t j = list.size(); j > 0;) {
            sell(pr, plan, list[--j], false);
            if (++pushed >= below - 1) break;
          }
        }
        break;
      case 15:  // LoanYoungSurplus 0x140FB33F0
        for (uint32_t i = 0; i < plan.squad.size(); ++i)
          if ((flags_of(i) & 0x20) && (flags_of(i) & 0x90)) sell(pr, plan, i, true);
        break;
      case 16:  // SaleOldSquad 0x140FB34C0
        if (!plan.starters.empty() && average_age(plan, plan.starters) > 0x1D) {
          pr.active = true;
          int pushed = 0;
          for (size_t j = plan.by_rating.size(); j > 0 && pushed < 3;) {
            const uint32_t i = plan.by_rating[--j];
            if (plan.squad[i].age < 0x1E || (flags_of(i) & 2)) continue;
            sell(pr, plan, i, false);
            ++pushed;
          }
        }
        break;
      default: issue("process id " + std::to_string(pr.id) + " is not ported"); break;
    }
  }

  // slot 4 of ids 3..12: the criteria; each ends in FillPositionQuotas over its try table
  bool criteria_layer(Proc& pr, const ClubPlan& plan) {
    const uint8_t blo = band_lo(plan), bhi = band_hi(plan);
    const auto quota_ranges = [&](auto lo_of, auto hi_of, size_t first) {
      for (size_t i = first; i < 13; ++i)
        if (pr.quota[i] != 0) range(i, lo_of(i), hi_of(i));
    };
    const int32_t* tries = t_.transfers.search.tries_l3.data();
    switch (pr.id) {
      case 3:  // QuotaTierBand 0x140FB1AF0
        quota_ranges([&](size_t) { return clamp_lo(blo); }, [&](size_t) { return clamp_hi(bhi); }, 0);
        ctx_.check_pos = true;
        tries = t_.transfers.search.tries_l2.data();
        break;
      case 4:  // GoalkeeperTierBand 0x140FB1BB0
        range(0, clamp_lo(blo), clamp_hi(bhi));
        tries = t_.transfers.search.tries_l2.data();
        break;
      case 8:  // QuotaNearWeakest 0x140FB1F20
        ctx_.age_lo = 0x0F;
        ctx_.age_hi = 0x20;
        quota_ranges([&](size_t i) { return clamp_lo(uint8_t(plan.low[i] - 5)); }, [&](size_t i) { return clamp_hi(plan.low[i]); }, 0);
        tier_window(plan, 1, 2);
        ctx_.plan_mask = 0x1F0;
        break;
      case 9:  // QuotaWeakestBand 0x140FB2030 (+0x6C4 is a dead store)
        quota_ranges([&](size_t i) { return clamp_lo(uint8_t(plan.low[i] - 10)); }, [&](size_t i) { return clamp_hi(plan.low[i]); }, 0);
        tier_window(plan, -1, 1);
        ctx_.plan_mask = 6;
        break;
      case 10:  // QuotaAboveSquad 0x140FB1C20
        quota_ranges([&](size_t) { return clamp_lo(uint8_t(plan.average - 5)); }, [&](size_t) { return clamp_hi(bhi); }, 0);
        tier_window(plan, -1, 1);
        ctx_.plan_mask = 6;
        break;
      case 11:  // QuotaYoungTierBand 0x140FB1D20 (positions 1..12)
        ctx_.age_lo = 0x0F;
        ctx_.age_hi = 0x1B;
        quota_ranges([&](size_t) { return clamp_lo(blo); }, [&](size_t) { return clamp_hi(bhi); }, 1);
        tier_window(plan, -2, -1);
        tries = t_.transfers.search.tries_l3young.data();
        break;
      case 12: {  // FormationYoungHigh 0x140FB1E10
        const uint8_t lo = clamp_lo(std::max<uint8_t>(0x41, blo)), hi = clamp_hi(bhi);
        for (size_t i = 0; i < 13; ++i) { ctx_.lo[i] = int8_t(lo); ctx_.hi[i] = int8_t(hi); }
        ctx_.age_lo = 0x0F;
        ctx_.age_hi = 0x13;
        uint32_t mask = 0;
        for (size_t i = 0; i < 13; ++i) if (plan.starters_at[i] != 0) mask |= 1u << i;
        ctx_.pos_mask = mask;
        ctx_.check_pos = true;
        tier_window(plan, -2, -1);
        break;
      }
      default: issue("process id " + std::to_string(pr.id) + " has no criteria port"); return false;
    }
    fill_quotas(pr, tries, 3);
    return true;
  }

  // ---- the layer processes of set 4 (ids 17..24, vtables 0x1427FAE40..0x1427FAFC0) ----
  // The gate of 17 and 21..23: Calendar_EventPassedThisSeason(3, Date_Invalid) and not Passed(5, Date_Invalid); the game reads an invalid
  // date as its own today (EditData +0x1642A24), here the World's date.
  bool gate_passed_3_not_5() { return cal().passed(3, w_.date) && !cal().passed(5, w_.date); }
  uint32_t age_band(int age) const { return age < 24 ? 0 : age < 29 ? 1 : 2; }  // FUN_141512F70

  // Team_GetRatingValue type 6 of every team (cached: the squads do not change during the pass).
  int team_value(uint32_t handle) {
    const auto [it, fresh] = team_ratings_.try_emplace(handle, 0);
    if (fresh) {
      if (const ml::Team* team = w_.team_of(handle)) it->second = ml::team_rating_value(w_, t_.development, *team);
      else issue("a team rating of a team without a record");
    }
    return it->second;
  }

  void quota_set4(Proc& pr, const ClubPlan& plan) {
    const ml::Team& club = *w_.team_of(plan.team);
    const TeamSearchFields& cf = fields(club);
    const uint32_t n = uint32_t(plan.squad.size());
    if (pr.id != 17 && pr.id != 19 && pr.id != 20 && pr.id != 24 && pr.id != 23 && n == 0) { issue("a set 4 process on an empty squad (division by the squad size)"); return; }
    switch (pr.id) {
      case 17:  // WeakerThanLeague 0x140FB37F0
        if (gate_passed_3_not_5() && (cf.w63c & 0x18000000) == 0 && n < 0x24) {
          const uint8_t mine = uint8_t(team_value(plan.team));
          const auto it = w_.reg_teams.find(ml::first_league_regulation(w_, plan.team));
          if (it != w_.reg_teams.end())
            for (uint32_t h : it->second)
              if (mine < uint8_t(team_value(h))) { pr.active = true; pr.quota[kTotalList] = 1; break; }
        }
        break;
      case 18: {  // RegionShortfall 0x140FB3A80
        if (n >= 0x24) break;
        std::map<uint16_t, uint32_t> count;
        for (const PlanEntry& e : plan.squad) ++count[uint16_t(w_.players[e.player].f149)];
        for (size_t k = 0; k < 3; ++k) {
          const uint16_t id = club.mix_region[k];
          if (count[id] * 100 / n < club.mix_region_share[k]) {
            pr.active = true;
            pr.quota[kTotalList] = 1;
            ctx_.nationality = id;
            break;
          }
        }
        break;
      }
      case 19: {  // AgeBandShortfall 0x140FB3D40
        if (n >= 0x24) break;
        std::array<uint32_t, 3> count{};
        for (const PlanEntry& e : plan.squad) ++count[age_band(e.age)];
        const int8_t lo[3] = {0x0F, 0x18, 0x1E}, hi[3] = {0x17, 0x1D, 0x3F};
        for (size_t k = 0; k < 3; ++k)
          if (count[k] * 100 / n < club.mix_age_share[k]) {
            pr.active = true;
            ctx_.age_lo = lo[k];
            ctx_.age_hi = hi[k];
            break;
          }
        if (pr.active) pr.quota[kTotalList] = 1;
        break;
      }
      case 20: {  // NoYoungStar 0x140FB3E80
        if ((cf.w63c & 0x60000000) != 0 || n >= 0x24) break;
        int best_class = 0, age = 0;
        for (const PlanEntry& e : plan.squad) {
          const int cls = std::min<int>(w_.dev[e.player].f[0x30] & 0xFF, 7);
          if (best_class <= cls) { age = e.age; best_class = cls; }
        }
        if (age > 0x16) break;
        pr.active = true;
        pr.quota[kTotalList] = 1;
        break;
      }
      case 21: {  // SaleRegionExcess 0x140FB3F40
        if (!gate_passed_3_not_5()) break;
        std::map<uint16_t, uint32_t> count;
        for (uint32_t i : plan.by_rating) ++count[uint16_t(w_.players[plan.squad[i].player].f144)];
        for (size_t k = 0; k < 3; ++k) {
          const uint16_t id = club.mix_region[k];
          const uint32_t pct = club.mix_region_share[k];
          if (!(pct < count[id] * 100 / n)) continue;
          pr.active = true;
          int excess = int(count[id]) - int(float(int(n) * int(pct)) / 100.0f);
          for (size_t j = plan.by_rating.size(); j > 0 && excess != 0;) {
            const uint32_t i = plan.by_rating[--j];
            if (uint16_t(w_.players[plan.squad[i].player].f144) == id) { sell(pr, plan, i, false); --excess; }
          }
        }
        break;
      }
      case 22: {  // SaleAgeBandExcess 0x140FB4440
        if (!gate_passed_3_not_5()) break;
        std::array<uint32_t, 3> count{};
        for (uint32_t i : plan.by_rating) ++count[age_band(plan.squad[i].age)];
        for (size_t k = 0; k < 3; ++k) {
          const uint32_t pct = club.mix_age_share[k];
          if (!(pct < count[k] * 100 / n)) continue;
          pr.active = true;
          int excess = int(count[k]) - int(float(int(pct) * int(n)) / 100.0f);
          for (size_t j = plan.by_rating.size(); j > 0 && excess != 0;) {
            const uint32_t i = plan.by_rating[--j];
            const uint8_t a = t_.transfers.search.age_pairs[2 * k], b = t_.transfers.search.age_pairs[2 * k + 1];
            if (a <= plan.squad[i].age && plan.squad[i].age <= b) { sell(pr, plan, i, false); --excess; }
          }
        }
        break;
      }
      case 23:  // SaleOneForObject 0x140FB4790
        // The sale object (FUN_140C78C90) exists from the ML setup on. Over the squad in plan order, entries aged under 28 (+0x18 < 0x1C):
        // the first with the strictly highest map value (PlayerSearch_SaleObject_Score 0x140F56320, best starting at 0) is pushed as a
        // non-loan sale; +0x18 is set even when none qualifies.
        if (gate_passed_3_not_5() && (cf.w63c & 0x6000000) == 0x2000000) {
          pr.active = true;
          int32_t best = 0;
          size_t pick = plan.squad.size();
          for (size_t i = 0; i < plan.squad.size(); ++i) {
            if (plan.squad[i].age >= 0x1C) continue;
            const int32_t v = sale_value(plan.squad[i].player);
            if (best < v) { best = v; pick = i; }
          }
          if (pick < plan.squad.size()) sell(pr, plan, pick, false);
          else issue("process 23 (SaleOneForObject): no entry under 28 with a value; the game pushes SquadRef_Invalid (consumer unread)");
        }
        break;
      case 24:  // LoanYouth 0x140FB4950
        if ((cf.w63c & 0x6000000) == 0x4000000)
          for (uint32_t i = 0; i < plan.squad.size(); ++i) {
            const uint32_t f = plan.squad[i].flags;
            if ((f & 0x20) || (plan.squad[i].age < 0x17 && (f & 0x90))) sell(pr, plan, i, true);
          }
        break;
      default: issue("process id " + std::to_string(pr.id) + " is not ported"); break;
    }
  }

  // slot 4 of ids 17..20: the criteria over the coin try table (kinds 8..13) with six tries
  bool criteria_set4(Proc& pr, const ClubPlan& plan) {
    const ml::Team& club = *w_.team_of(plan.team);
    const uint8_t blo = band_lo(plan), bhi = band_hi(plan);
    const uint8_t fmax = t_.transfers.search.tier_field_max[std::min<size_t>(plan.tier, 9)];
    uint32_t starters_mask = 0;
    for (size_t i = 0; i < 13; ++i) if (plan.starters_at[i] != 0) starters_mask |= 1u << i;
    const auto class_range = [&] {  // [fmax-1, fmax > 6 ? fmax-1 : fmax]
      ctx_.cls_lo = int8_t(uint8_t(fmax - 1));
      ctx_.cls_hi = int8_t(uint8_t(fmax > 6 ? fmax - 1 : fmax));
    };
    // every position: [max(0x28, max(blo, low-10)), min(min(low, bhi), 0x6D)]
    const auto wide_ranges = [&](bool with_low10) {
      for (size_t i = 0; i < 13; ++i) {
        uint8_t lo = blo;
        if (with_low10 && lo < uint8_t(plan.low[i] - 10)) lo = uint8_t(plan.low[i] - 10);
        ctx_.lo[i] = int8_t(clamp_lo(lo));
        ctx_.hi[i] = int8_t(clamp_hi(std::min<uint8_t>(plan.low[i], bhi)));
      }
      ctx_.pos_mask = starters_mask;
    };
    switch (pr.id) {
      case 17:  // FormationTierCoin 0x140FB2120 (blo only: no low-10 term)
        class_range();
        wide_ranges(false);
        tier_window(plan, -1, 0);
        break;
      case 18:  // UpperTierCoinCapped 0x140FB22A0
        if (plan.tier >= 10) return false;
        wide_ranges(true);
        tier_window(plan, 1, 2);
        ctx_.plan_mask = 0x1F0;
        ctx_.team_class = class_of_kind(plan.team);
        break;
      case 19:  // UpperTierCoin 0x140FB2460
        wide_ranges(true);
        tier_window(plan, 1, 2);
        ctx_.plan_mask = 0x1F0;
        ctx_.team_class = class_of_kind(plan.team);
        break;
      case 20:  // ByTier 0x140FB2610
        class_range();
        ctx_.age_lo = 0x0F;
        ctx_.age_hi = 0x17;
        wide_ranges(true);
        tier_window(plan, -2, -1);
        ctx_.plan_mask = 6;
        break;
      default: issue("process id " + std::to_string(pr.id) + " has no criteria port"); return false;
    }
    (void)club;
    fill_quotas(pr, t_.transfers.search.tries_coin.data(), 6);
    return true;
  }

  // PlayerSearch_Process_MarkSaleListed (0x140FB27A0)
  void mark_sales(const Proc& pr, const ClubPlan& plan) {
    if (!mw_) { issue("sale processes ran without a mutable World"); return; }
    for (const auto& [p, loan] : pr.sales) {
      ml::Player& pl = mw_->players[p];
      if (pl.id30 == 0 || ml::is_club_icon(t_.development, plan.team, pl.id30)) continue;
      const uint32_t bits = loan ? 0x40000u : 0x20000u;
      pl.f14a |= bits >> 16;  // +0x148 bits 17 / 18 = +0x14A bits 1 / 2 (f14a, C26a)
    }
  }

  void run_process(Proc& pr, const ClubPlan& plan, int set = 1) {  // PlayerSearch_Process_Run (0x140FB4C00)
    ctx_.reset();
    if (set == 1) {
      if (pr.id == 1) quota_p1(pr, plan); else quota_p2(pr, plan);
    } else {
      if (set == 4) quota_set4(pr, plan); else quota_layer(pr, plan);
    }
    if (!pr.active) return;
    if (set >= 2 && is_sale(pr.id)) { mark_sales(pr, plan); return; }
    if (set == 1) {
      if (pr.id == 1) criteria_p1(pr, plan); else criteria_p2(pr, plan);
    } else {
      if (!(set == 4 ? criteria_set4(pr, plan) : criteria_layer(pr, plan))) return;  // fail closed: no unfiltered results
    }
    score(pr, plan, set);
    collect(pr, plan);
  }
};

}  // namespace

bool transfer_window_date(uint32_t date) {
  const int m = ml::date_month(date);
  return m == 1 || m == 7 || m == 8;
}

std::vector<ClubSearch> search_pass_clubs(const ml::World& w, const ml::MlTables& t,
                                          pes::competition::Xorshift128& rng, const AfterClub& after_club) {
  return Search(w, t, rng).run(after_club);
}

std::vector<uint32_t> search_pool(const ml::World& w, const ml::MlTables& t,
                                  pes::competition::Xorshift128& rng, uint32_t club, uint32_t kind, const std::array<int8_t, 13>& lo,
                                  const std::array<int8_t, 13>& hi) {
  return Search(w, t, rng).pool_for(club, kind, lo, hi);
}

struct Searcher::Impl {
  Search s;
  Impl(ml::World& w, const ml::MlTables& t, pes::competition::Xorshift128& rng) : s(w, t, rng, &w.agents.index) { s.enable_marking(&w); }
};
Searcher::Searcher(ml::World& world, const ml::MlTables& t, pes::competition::Xorshift128& rng)
    : p_(std::make_unique<Impl>(world, t, rng)) {}
Searcher::~Searcher() = default;
void Searcher::prepare() { p_->s.prepare(); }
void Searcher::rebuild_index() { p_->s.rebuild_index(); }
void Searcher::build_index() { p_->s.build_index(); }
std::vector<ClubSearch> Searcher::club_pass(const AfterClub& after_club) { return p_->s.run(after_club); }
void Searcher::mark_used(uint32_t player) { p_->s.mark_used(player); }
ClubSearch Searcher::layer_club(uint32_t handle, int set) { return p_->s.layer_club(handle, set); }
const std::vector<std::string>& Searcher::issues() const { return p_->s.issues(); }

}  // namespace pes::scout
