#include "scout/club_plan.h"

#include <algorithm>

#include "competition/club_ranking.h"
#include "match/match_day.h"
#include "team/rating.h"

namespace pes::scout {
namespace {

std::array<int32_t, pes::team::kGetters> getters_of(const ml::World& w, uint32_t idx) {
  std::array<int32_t, pes::team::kGetters> g;
  std::copy_n(w.dev[idx].f.begin(), g.size(), g.begin());
  return g;
}

// Under the weakest starter `low` of a position: 0x80 more than 10 under, 0x10 5 to 10 under, 8 within 5 (FUN_140F5D030's ladder).
uint32_t under(int rating, int low) {
  if (rating < low && rating < low - 5) return low - 10 <= rating ? kBelowCover : kSurplus;
  return kCover;
}

uint32_t squad_id_sum(const ml::World& w, const ml::Team& tm) {
  uint32_t sum = 0;
  for (uint32_t idx : tm.roster) if (idx < w.players.size()) sum += w.players[idx].id30;
  return sum;
}

// The kept plan while ComAgent_ClubPlan_Invalidate (0x140F5DA70) lets it stand, else null.
const ClubPlan* kept_plan(const ml::World& w, const ml::Team& tm) {
  const auto it = w.agents.plans.find(tm.handle);
  if (it == w.agents.plans.end() || it->second.squad.size() != tm.roster.size() || it->second.id_sum != squad_id_sum(w, tm)) return nullptr;
  return &it->second;
}

}  // namespace

int plan_flag_weight(uint32_t flags) {
  static constexpr std::array<int, 8> kWeights{0, 30, 20, 10, -10, 10, -20, -30};
  int s = 0;
  for (size_t i = 0; i < kWeights.size(); ++i)
    if (flags >> i & 1) s += kWeights[i];
  return s;
}

int ranking_byte(const ml::World& w, uint32_t handle) {
  const auto it = w.club_rank_byte.find(handle);
  if (it != w.club_rank_byte.end()) return it->second;
  if (w.club_ranking.empty()) return 0;
  const auto first = w.club_rank_byte.find(w.club_ranking.front());
  return first != w.club_rank_byte.end() ? first->second : 0;
}

bool agent_club(const ml::Team& tm) {
  const uint32_t id = tm.handle >> 14;
  return tm.handle != 0xFFFFFFFFu && !tm.non_club && id != 0x136B && id != 0x1409;
}

ClubPlan build_club_plan(const ml::World& w, const ml::MlTables& t, size_t team, int age_step) {
  const ml::Team& tm = w.teams[team];
  ClubPlan p;
  p.team = tm.handle;
  p.id_sum = squad_id_sum(w, tm);
  p.low.fill(0x6D);
  // ComAgent_ClubPlan_CollectStarters (0x140F5E120, test 0x140F5E195): in game kind 9 the user's club is planned from a copy of the team
  // whose lineup Team_AutoSelectLineup rebuilds in context mode 2 (0x140F5E3BA, match 0xFFFF, cap 0x17), not from the saved formation
  // (probe 86: the captured plan's slots equal that lineup). Every other club keeps its saved slots.
  // shortcut: the game kind is taken to be the Master League's (9), as elsewhere in scout/; revisit for other kinds.
  std::array<int, 40> slot_of_roster;
  slot_of_roster.fill(-1);
  if (tm.user && !tm.roster.empty()) {
    const auto s = pes::match::auto_lineup_slots(ml::sim_team(w, tm), t.development.rating, 0x17, 2);
    for (size_t k = 0; k < 40; ++k) if (s[k] >= 0 && s[k] < 40 && slot_of_roster[size_t(s[k])] < 0) slot_of_roster[size_t(s[k])] = int(k);
  } else {
    for (size_t k = 0; k < 40; ++k) if (tm.slots[k] < 40 && slot_of_roster[tm.slots[k]] < 0) slot_of_roster[tm.slots[k]] = int(k);
  }
  // ComAgent_ClubPlan_BuildSquad: every squad ref inside the count (the roster), its first formation slot, ratings and fields.
  for (size_t k = 0; k < tm.roster.size(); ++k) {
    const uint32_t idx = tm.roster[k];
    if (idx >= w.players.size()) continue;
    PlanEntry e;
    e.player = idx;
    if (k < 40 && slot_of_roster[k] >= 0) e.slot = uint8_t(slot_of_roster[k]);
    const auto g = getters_of(w, idx);
    e.rating = uint8_t(pes::team::position_rating(g, t.development.rating, 0xD, 2));
    e.reg_pos = g[0];
    if (e.slot < 11) e.slot_pos = tm.tactics.blocks[0].position(0, e.slot);
    e.age = (w.players[idx].age + age_step) & 0xFF;
    p.squad.push_back(e);
  }
  if (p.squad.empty()) return p;
  p.tier = uint8_t(ranking_byte(w, tm.handle));
  // ComAgent_ClubPlan_CountFormationPositions: the formation's 11 positions.
  for (uint8_t pos : tm.tactics.positions()) if (pos < 13) ++p.starters_at[pos];
  // ComAgent_ClubPlan_CollectStarters: the starters are the entries with a slot < 11 (for the user's club, of the mode 2 lineup above).
  // ComAgent_ClubPlan_BuildRatings: the lowest starter rating per slot position and the starters' average.
  uint32_t sum = 0, count = 0;
  for (const PlanEntry& e : p.squad) {
    if (e.slot >= 11) continue;
    const int r = pes::team::position_rating(getters_of(w, e.player), t.development.rating, e.slot_pos, 2) & 0xFF;
    if (e.slot_pos < 13) p.low[size_t(e.slot_pos)] = uint8_t(std::min<int>(p.low[size_t(e.slot_pos)], r));
    sum += uint32_t(r);
    ++count;
  }
  const size_t fb = size_t(p.tier) * 2;
  p.average = count == 0 || sum < 0x28 ? (fb < t.transfers.renew.avg_fallback.size() ? t.transfers.renew.avg_fallback[fb] : 0) : uint8_t(sum / count);
  // FUN_140F5DF70 with FUN_140F5D030.
  for (PlanEntry& e : p.squad) {
    if (p.average + 5 <= e.rating) e.flags |= kAboveAverage;
    if (e.slot < 11) {
      e.flags |= kStarter;
    } else if (e.reg_pos >= 0 && e.reg_pos < 13 && p.starters_at[size_t(e.reg_pos)] != 0) {
      e.flags |= under(e.rating, p.low[size_t(e.reg_pos)]);
      e.slot_pos = e.reg_pos;  // FUN_140F5D030 stores the position he covers in +0x14
    } else {
      // No starter at his registered position: the best place among the positions he can play that have a starter (the last of equals).
      const auto g = getters_of(w, e.player);
      uint32_t best = kSurplus;
      for (int pos = 0; pos < 13; ++pos) {
        if (p.low[size_t(pos)] >= 0x6D || pes::team::position_flag(g, pos) == 0) continue;
        const int r = pes::team::position_rating(g, t.development.rating, pos, 2) & 0xFF;
        const uint32_t c = r < p.low[size_t(pos)] ? under(r, p.low[size_t(pos)]) : kStarter;
        if (c <= best) { best = c; e.slot_pos = pos; }
      }
      e.flags |= best == kStarter ? kCover : best;
    }
    if (e.age < 20) e.flags |= e.rating > 0x40 ? kYoungAbove : kYoung;
    if (e.flags > kSurplus) e.flags &= ~uint32_t(kSurplus);
  }
  for (uint8_t s = 0; s < 11; ++s)
    for (uint32_t i = 0; i < p.squad.size(); ++i) if (p.squad[i].slot == s) { p.starters.push_back(i); break; }
  for (uint32_t i = 0; i < p.squad.size(); ++i) p.by_rating.push_back(i);
  pes::competition::msvc_sort(p.by_rating, [&](uint32_t a, uint32_t b) { return p.squad[a].rating > p.squad[b].rating; });
  for (uint32_t i : p.by_rating) {
    const PlanEntry& e = p.squad[i];
    const int pos = e.slot_pos == 13 ? e.reg_pos : e.slot_pos;
    if (pos >= 0 && pos < 13) p.by_pos[size_t(pos)].push_back(i);
  }
  return p;
}

ClubPlan club_plan(const ml::World& w, const ml::MlTables& t, size_t team) {
  const ClubPlan* kept = w.agents.index.built ? kept_plan(w, w.teams[team]) : nullptr;
  return kept ? *kept : build_club_plan(w, t, team);
}

ClubPlan agent_club_plan(ml::World& w, const ml::MlTables& t, size_t team, int age_step) {
  if (!w.agents.index.built) return build_club_plan(w, t, team, age_step);
  if (const ClubPlan* kept = kept_plan(w, w.teams[team])) return *kept;
  return w.agents.plans[w.teams[team].handle] = build_club_plan(w, t, team, age_step);
}

uint32_t plan_flags_of(const ml::World& w, const ml::MlTables& t, const ClubPlan& plan, uint32_t player) {
  if (plan.team == 0xFFFFFFFFu) return 0;
  for (const PlanEntry& e : plan.squad)
    if (e.player == player) return e.flags;
  // FUN_140F5D270 (the game's list search uses the ref; a player index names the same record).
  const auto g = getters_of(w, player);
  const int rating = pes::team::position_rating(g, t.development.rating, 0xD, 2) & 0xFF;
  uint32_t above = rating < plan.average + 5 ? 0 : 2, place = 0x80, young = 0;
  for (int pos = 0; pos < 13; ++pos) {
    if (pes::team::position_flag(g, pos) == 0) continue;
    const int r = pes::team::position_rating(g, t.development.rating, pos, 2) & 0xFF;
    const int low = plan.low[size_t(pos)];
    const uint32_t c = r < low ? (r < low - 5 ? (low - 10 <= r ? kBelowCover : kSurplus) : kCover) : uint32_t(kStarter);
    place = std::min(place, c);
  }
  if ((w.players[player].age & 0xFF) < 20) young = rating > 0x40 ? kYoungAbove : kYoung;
  return young | above | place;
}

int tier_of(const ml::World& w, const ml::MlTables& t, const ClubPlan& plan, uint32_t player) {
  if (plan.team == 0xFFFFFFFFu) return 0;
  const uint32_t f = plan_flags_of(w, t, plan, player);
  for (int b = 1; b < 8; ++b) if (f >> b & 1) return b;
  return 0;
}

uint32_t listing_bits(uint32_t flags) {
  uint32_t b = 0;
  if (flags & 0xD0) b |= 0x20000;
  if ((flags & 0x50) || ((flags & 0x20) && (flags & 0x08))) b |= 0x40000;
  return b;
}

size_t mark_listed_players(ml::World& w, const ml::MlTables& t) {
  size_t changed = 0;
  for (size_t k = 0; k < w.teams.size(); ++k) {
    const ml::Team& tm = w.teams[k];
    // shortcut: +0x41D != 0 is read as "not the user's" (the World keeps user = +0x41D != 0xFF; a single-player career's user club holds 0),
    // revisit for a multi-user career.
    if (!agent_club(tm) || tm.roster.empty() || tm.user) continue;
    const ClubPlan& plan = w.agents.plans[tm.handle] = build_club_plan(w, t, k);
    for (const PlanEntry& e : plan.squad) {
      ml::Player& pl = w.players[e.player];
      const uint32_t before = pl.f14a;
      pl.f14a |= listing_bits(e.flags) >> 16;  // +0x148 bits 17 / 18 are +0x14A bits 1 / 2, held in f14a (C26a)
      if (pl.f14a != before) ++changed;
    }
  }
  return changed;
}

}  // namespace pes::scout
