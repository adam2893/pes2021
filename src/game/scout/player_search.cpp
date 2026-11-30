#include "scout/player_search.h"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <optional>
#include <stdexcept>

#include "competition/club_ranking.h"
#include "ml/date.h"
#include "ml/regulation_queries.h"
#include "scout/club_plan.h"
#include "team/rating.h"

namespace pes::scout {
namespace {

constexpr uint32_t kNoTeam = 0xFFFFFFFFu;
constexpr int kTotalList = 13;  // lists 0..12 are the positions; list 13 (+0x190) takes everything in total-quota mode
using Getters = std::array<int32_t, pes::team::kGetters>;

struct Entry {  // an index entry (0x18 bytes): ref, team handle, [league value], flags, position mask
  uint32_t player = 0, team = kNoTeam, flags = 0, mask = 0;
};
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
};

class Search {
 public:
  Search(const ml::World& w, const std::vector<TeamSearchFields>& tf, const ml::MlTables& t, pes::competition::Xorshift128& rng)
      : w_(w), tf_(tf), t_(t), rng_(rng) {
    if (tf.size() != w.teams.size()) throw std::invalid_argument("search_pass_clubs: one TeamSearchFields per team record");
    g_.resize(w.players.size());
    for (size_t i = 0; i < g_.size(); ++i) std::copy_n(w.dev[i].f.begin(), g_[i].size(), g_[i].begin());
    plans_.resize(w.teams.size());
    const ml::Team* u = w.user_team();
    // shortcut: Include's "kind-3 team" (EditData_FindTeamByKind 1414BB650, kind 3) is read as the user's club (the seed of
    // MLCreation_ResetUserClub names it so); confirm by the club's players being absent from the game's index.
    user_ = u ? u->handle : kNoTeam;
  }

  std::vector<uint32_t> pool_for(uint32_t club, uint32_t kind, const std::array<int8_t, 13>& lo, const std::array<int8_t, 13>& hi) {
    rebuild();
    refresh();
    if (transfer_window_date(w_.date)) refresh();
    ctx_.club = club;
    set_kind(kind);
    ctx_.lo = lo;
    ctx_.hi = hi;
    std::vector<uint32_t> out;
    for (const PoolEntry& pe : build_pool()) out.push_back(pe.player);
    return out;
  }

  std::vector<ClubSearch> run(const AfterClub& after) {
    rebuild();
    refresh();
    if (transfer_window_date(w_.date)) refresh();  // RefreshIfDue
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
  const std::vector<TeamSearchFields>& tf_;
  const ml::MlTables& t_;
  const TeamSearchFields& fields(const ml::Team& tm) const { return tf_[size_t(&tm - w_.teams.data())]; }
  pes::competition::Xorshift128& rng_;
  std::vector<Getters> g_;
  std::vector<std::optional<ClubPlan>> plans_;
  std::array<std::vector<Entry>, 70> index_;
  Ctx ctx_;
  uint32_t user_ = kNoTeam;

  int rating_at(uint32_t p, int pos) const { return pes::team::position_rating(g_[p], t_.rating, pos, 2) & 0xFF; }

  const ClubPlan& plan_of(size_t team) {
    auto& slot = plans_[team];
    if (!slot) slot = build_club_plan(w_, t_, team);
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
  bool include(uint32_t p) const {
    const ml::Player& pl = w_.players[p];
    const uint32_t state = pl.w13c & 0xF;
    // shortcut: the exclusion list FUN_140F97E80 (and the user-club tracker FUN_140F993A0) are read as empty at creation.
    return w_.dev[p].present && (pl.f14a & 1) == 0 && state != 3 && state != 5 && state != 6 && pl.team0 != user_;
  }

  void rebuild() {
    for (auto& b : index_) b.clear();
    for (uint32_t p = 0; p < w_.players.size(); ++p) {
      if (!include(p)) continue;
      const int r = rating_at(p, 0xD);
      if (uint32_t(r - 0x28) >= 0x46) continue;
      const ml::Player& pl = w_.players[p];
      Entry e;
      e.player = p;
      e.team = pl.team0;
      const uint32_t state = pl.w13c & 0xF;
      uint32_t f = state == 1 ? 0x10 : state == 2 ? 0x18 : state == 4 ? 4 : 0;
      if (ml::days_between(ml::contract_date(pl), w_.date) < 182) f |= 0x18;
      if (pl.f148 & 0x60000) f |= 2;
      if (e.team != kNoTeam) {
        const ml::Team* tm = w_.team_of(e.team);
        const size_t n = tm ? tm->roster.size() : 0;
        if (n >= 0x23) f |= 0x20;
        if (n >= 0x19) f |= 0x40;
        if (n >= 0x14) f |= 0x80;
        if (n >= 0x17) f |= 0x700;
        // shortcut: the league-value flags 0x3800 (the team's league regulation value, row +0x80) are not built; only the try kinds
        // 11 to 13 read them and layer 1 never tries those.
      }
      e.flags = f;
      for (int i = 0; i < 13; ++i)
        if (pes::team::position_flag(g_[p], i) > 1) e.mask |= 1u << i;
      index_[size_t(r - 0x28)].push_back(e);
    }
  }

  void refresh() {
    for (auto& b : index_)
      for (Entry& e : b) {
        if (e.flags == 0) continue;
        const ml::Player& pl = w_.players[e.player];
        if ((pl.w13c & 0x30) != 0 || (pl.w13c & 0xF) == 3) {
          e.flags = 0;
        } else {
          if (pl.f148 & 0x60000) e.flags |= 2;
          e.team = pl.team0;
        }
      }
  }

  void mark_used(uint32_t p) {  // FUN_140F98D40
    const size_t b = size_t(uint32_t(rating_at(p, 0xD) - 0x28));
    if (b < index_.size())
      for (Entry& e : index_[b]) if (e.player == p) { e.flags = 0; return; }
    for (auto& bk : index_)
      for (Entry& e : bk) if (e.player == p) { e.flags = 0; return; }
  }

  // ---- PlayerSearch_Context_SetKind (0x140F98E20), CoinFlipFilter (0x140F98900) ----
  void set_kind(uint32_t kind) {
    if ((1u << kind & 0x700) != 0) {  // kinds 8..10: the club's league handle slot kind - 8
      const ml::Team* c = w_.team_of(ctx_.club);
      ctx_.league_handle = c && kind - 8 < 3 ? fields(*c).league_slot[kind - 8] : kNoTeam;
    }
    // shortcut: kinds 11..13 (the club's league value +0x66C) are not set; layer 1 never tries them (see rebuild).
    ctx_.kind = kind;
  }

  bool coin_flip(const Entry& e) {
    const uint32_t bit = 1u << ctx_.kind;
    if ((e.flags & bit) == 0) return false;
    if ((bit & 0x3800) != 0) return false;  // shortcut: league-value kinds, flags never set (see rebuild)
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
      for (const Entry& e : index_[size_t(r - 0x28)])
        if ((e.mask & rmask) != 0 && e.flags != 0 && coin_flip(e) && e.team != ctx_.club) pool.push_back({e.player, e.mask & rmask});
    }
    return pool;
  }

  // ---- PlayerSearch_MatchCriteria (0x140F98B50) ----
  bool match(uint32_t p) {
    const Getters& g = g_[p];
    if (ctx_.check_pos && !(ctx_.pos_mask >> (uint32_t(g[0]) & 31) & 1)) return false;
    const int age = w_.dev[p].f[0x2D] & 0xFF;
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

  void fill_quotas(Proc& pr) {  // PlayerSearch_FillPositionQuotas (0x140FB5510) with Tries_L1
    const int total = pr.quota[kTotalList];
    for (int kind : t_.search.tries_l1) {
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
    fill_quotas(pr);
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
    fill_quotas(pr);
  }

  // Slot 5 (0x140FB4D20 through the jump stub 0x140F9BEC0, then 0x140FB4DF0, 0x140FB4EB0, 0x140FB50B0): every list entry's score.
  void score(Proc& pr, const ClubPlan& plan) {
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
        if (d <= 3) c.score += 3 - d;
        // FUN_140FB4DF0: inside the tier's rating band
        if (t_.search.tier_band[tier * 2] <= r && r <= t_.search.tier_band[tier * 2 + 1]) ++c.score;
        // FUN_140FB4EB0: the total list rates him at his registered position
        const int pos = int(k) == kTotalList ? g_[p][0] : int(k);
        const int r2 = int(k) == kTotalList ? rating_at(p, pos) : r;
        const int low = plan.low[size_t(pos) % 13];
        const int step = r2 >= low ? 4 : r2 >= low - 5 ? 8 : r2 >= low - 10 ? 0x10 : 0x80;  // FUN_140F5D420
        if (step == 8 || step == 0x10) ++c.score;
        if (avg + 5 <= r2) ++c.score;
        if (r2 <= avg - 5) ++c.score;
        const int age = w_.dev[p].f[0x2D] & 0xFF;
        if (age < 0x1C) ++c.score;
        if (age < 0x14 && r2 > 0x40) ++c.score;
        if (pl.team0 != kNoTeam && class_of_kind(pl.team0) == club_class) ++c.score;
        // FUN_140FB50B0: the club's regions, leagues and links
        for (uint16_t reg : cf.region3) if (uint16_t(pl.f144) == reg) ++c.score;
        if (pl.team0 != kNoTeam) {
          const uint32_t th = pl.team0 >> 14;
          for (uint32_t h : cf.league_slot) if (th == h >> 14) ++c.score;
          // shortcut: a team in no first league (first_league_regulation -1) is compared as 0xFFFF; the game's own none value is not read.
          const uint16_t lr = uint16_t(ml::first_league_regulation(w_, pl.team0));
          for (uint16_t reg : cf.region3) if (lr == reg) ++c.score;
          for (uint32_t h : cf.link_a) if (th == h >> 14) ++c.score;
          for (uint32_t h : cf.link_b) if (th == h >> 14) c.score -= 100;
        }
        const int cls = std::min<int>(w_.dev[p].f[0x30] & 0xFF, 7);
        const int band = age <= 23 ? 0 : age < 29 ? 1 : 2;  // FUN_141512F90
        if (size_t(band) == best_age) ++c.score;
        if (cap_ok && cls <= t_.search.tier_field_max[tier]) ++c.score;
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

  void run_process(Proc& pr, const ClubPlan& plan) {  // PlayerSearch_Process_Run (0x140FB4C00)
    ctx_.reset();
    if (pr.id == 1) quota_p1(pr, plan); else quota_p2(pr, plan);
    if (!pr.active) return;
    if (pr.id == 1) criteria_p1(pr, plan); else criteria_p2(pr, plan);
    score(pr, plan);
    collect(pr, plan);
  }
};

}  // namespace

bool transfer_window_date(uint32_t date) {
  const int m = ml::date_month(date);
  return m == 1 || m == 7 || m == 8;
}

std::vector<ClubSearch> search_pass_clubs(const ml::World& w, const std::vector<TeamSearchFields>& team_fields, const ml::MlTables& t,
                                          pes::competition::Xorshift128& rng, const AfterClub& after_club) {
  return Search(w, team_fields, t, rng).run(after_club);
}

std::vector<uint32_t> search_pool(const ml::World& w, const std::vector<TeamSearchFields>& team_fields, const ml::MlTables& t,
                                  pes::competition::Xorshift128& rng, uint32_t club, uint32_t kind, const std::array<int8_t, 13>& lo,
                                  const std::array<int8_t, 13>& hi) {
  return Search(w, team_fields, t, rng).pool_for(club, kind, lo, hi);
}

}  // namespace pes::scout
