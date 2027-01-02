#include <stdexcept>
#include "match/match_day.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <string>

#include "competition/club_ranking.h"

namespace pes::match {

using pes::competition::MatchGoals;
using pes::competition::MatchOutcome;
using pes::competition::Xorshift128;
using pes::team::RatingTables;

namespace {
// Lineup_ScoreCandidates' criteria list by context mode (0x141503854): modes 1 and 3 use 0x14297E460 then 6, 4; mode 2 uses 0x14297E480
// then 4; mode 4 uses 0x14297E490 then 0, 6. The lists of modes 5 and 6 are not ported.
constexpr int kCrits13[6] = {1, 7, 5, 0, 6, 4};
constexpr int kCrits2[5] = {1, 3, 0, 2, 4};
constexpr int kCrits4[6] = {1, 5, 7, 4, 0, 6};
struct CritList { const int* c; int n; };
CritList crits_of(int mode) {
  if (mode == kLineupByAbility) return {kCrits2, 5};
  if (mode == kLineupByForm) return {kCrits4, 6};
  if (mode == kLineupRepair || mode == kLineupRebuild) return {kCrits13, 6};
  throw std::invalid_argument("Team_AutoSelectLineup: context mode " + std::to_string(mode) + " not ported");
}
constexpr uint8_t kVariantSkips[16][5] = {  // 0x143508930 (file-initialised .data)
    {0, 0, 0, 0, 0}, {0, 0, 0, 0, 1}, {0, 0, 0, 1, 0}, {0, 0, 0, 1, 1}, {0, 0, 1, 0, 0}, {0, 0, 1, 0, 1},
    {0, 0, 1, 1, 0}, {0, 1, 0, 0, 0}, {0, 1, 0, 0, 1}, {0, 1, 0, 1, 0}, {0, 1, 1, 0, 0}, {1, 0, 0, 0, 0},
    {1, 0, 0, 0, 1}, {1, 0, 0, 1, 0}, {1, 0, 1, 0, 0}, {1, 1, 0, 0, 0}};
// Lineup_VariantWeights 0x14297E438, u8 [mode][5]: reg, flag, S, cond, F (exe bytes, rows 0-4).
constexpr int kVariantWeights[5][5] = {{0, 0, 1, 0, 0}, {0, 0, 1, 0, 0}, {1, 3, 3, 1, 1}, {3, 5, 2, 3, 1}, {5, 7, 1, 10, 1}};
// Lineup_ScoreCandidates' score weights 0x14297E3E0, u8 [mode][12] indexed by criterion id (exe bytes, rows 0-4); the score sums
// weight x value over the mode's criteria list (0x141503B5F), skipping negative values.
constexpr int kScoreWeights[5][12] = {{1, 5, 0, 0, 1, 1, 1, 1, 0, 0, 0, 0}, {1, 5, 0, 0, 1, 1, 1, 1, 0, 0, 0, 0},
                                      {1, 5, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0}, {1, 10, 0, 0, 1, 1, 1, 1, 0, 0, 0, 0},
                                      {1, 5, 0, 0, 5, 5, 1, 1, 0, 0, 0, 0}};
constexpr int kScorerWeights[5] = {20, 10, 5, 2, 1};   // 0x1428E61C8
constexpr int kAssistWeights[5] = {20, 15, 10, 5, 50};  // 0x1428E61E0
// MatchSim_SideEventsB's ratings (x 10) by the player's rank in the side: 0x1428E61F8 for the winner, 0x1428E6228 for the loser,
// 0x1428E6258 for a draw.
constexpr uint8_t kRatingWin[11] = {62, 62, 61, 61, 60, 60, 60, 58, 58, 55, 55};
constexpr uint8_t kRatingLoss[11] = {60, 60, 58, 58, 55, 55, 55, 53, 53, 50, 50};
constexpr uint8_t kRatingDraw[11] = {60, 60, 58, 58, 56, 56, 56, 54, 54, 52, 52};
// 0x141331640: registered position (raw code 0..12) to the entry's group.
constexpr uint8_t kEntryRole[13] = {0, 1, 2, 2, 3, 4, 5, 5, 6, 8, 8, 7, 9};

int group(int raw) { return raw >= 1 && raw <= 3 ? 0 : raw >= 4 && raw <= 8 ? 1 : raw >= 9 && raw <= 12 ? 2 : 3; }

int reg_pos(const SimPlayer& p) { return p.g[0]; }

// Lineup_CriterionValue (0x141502EB0), the criteria modes 1-3 use.
int criterion(int c, const SimPlayer& p, int pos, const RatingTables& t) {
  const int reg = reg_pos(p);
  switch (c) {
    case 1: return p.flag(pos);
    case 2: case 3:  // 0x1415031D4: the 6/7 guards, then the position rating at condition 2
      if (pos == 0 && !p.flag(0)) return 1;
      if (p.flag(0) && pos != 0 && !p.flag(pos)) return 1;
      return pes::team::position_rating(p.g, t, pos, 2) & 0xff;
    case 4: case 5:
      if (pos == 0 && !p.flag(0)) return 0;
      if (p.flag(0) && pos != 0 && !p.flag(pos)) return 0;
      return p.cond;
    case 6: case 7: {
      if (pos == 0 && !p.flag(0)) return 1;
      if (p.flag(0) && pos != 0 && !p.flag(pos)) return 1;
      int r = pes::team::position_rating(p.g, t, pos, p.cond);
      if ((pos == 6 || pos == 7) && (reg == 9 || reg == 10)) return r & 0xff;
      if (group(pos) < 2 && group(reg) == 2) r = int(float(r) * 0.85f);  // 0x1425AB120
      return r & 0xff;
    }
    case 0: {
      if (pos == reg) return 2;
      auto beats = [&] { return pes::team::position_rating(p.g, t, reg, 2) <= pes::team::position_rating(p.g, t, pos, 2); };
      if (reg <= 3) {
        if (beats()) return 2;
        if (unsigned(pos - 1) <= 2 || (reg == 1 && pos == 4) || (reg == 2 && pos == 6) || (reg == 3 && pos == 7)) return 1;
        return 0;
      }
      if (reg <= 8) {
        if (beats()) return 2;
        if (unsigned(pos - 4) <= 4 || (reg == 8 && pos >= 9 && pos <= 12) || (reg == 4 && pos == 1) ||
            (reg == 6 && (pos == 2 || pos == 9)) || (reg == 7 && (pos == 3 || pos == 10)))
          return 1;
        return 0;
      }
      if (reg <= 12) {
        if (pos >= 9 && pos <= 12) return beats() ? 2 : 1;
        if ((reg == 9 && (pos == 2 || pos == 6)) || (reg == 10 && (pos == 3 || pos == 7))) return 1;
        return 0;
      }
      return 0;
    }
  }
  return 0;
}

struct Cand {
  int i = 0;
  bool avail = false;
  int score = 0;
  std::map<int, int> vals;
};

// Lineup_CandidateLess (0x1414FFE80): available first, score descending, then the entry's criteria list with its tolerances. The
// list is crits_of as Lineup_BuildCandidates writes it; 0x141505410 replaces it before the bench (bench_crits_of).
constexpr int kBenchCrits[6] = {7, 6, 5, 1, 0, 4};   // 0x14297E470 (7, 6, 5, 1), then 0 and 4 (0x141505410, modes 1 and 3)
constexpr int kBenchCrits2[5] = {3, 2, 4, 1, 0};     // 0x1425C5640, then 0
constexpr int kBenchCrits4[6] = {5, 7, 4, 6, 1, 0};  // 0x14297E4D0, then 1 and 0
CritList bench_crits_of(int mode) {
  if (mode == kLineupByAbility) return {kBenchCrits2, 5};
  if (mode == kLineupByForm) return {kBenchCrits4, 6};
  return {kBenchCrits, 6};
}
bool cand_less(const Cand& a, const Cand& b, const int* crits, int n = 6) {
  if (a.avail != b.avail) return a.avail;
  if (a.score != b.score) return a.score > b.score;
  int tol = 0;
  for (int k = 0; k < n; ++k) {
    const int c = crits[k];
    const int x = a.vals.at(c), y = b.vals.at(c);
    if (x == y) continue;
    if (c == 3 || c == 7 || c == 9) {
      if (std::abs(x - y) < 6) { tol = (x - y) >= 0 ? (x - y) / 2 : -((y - x) / 2); continue; }
    } else if (c == 5 && std::abs(x - y) < 2) {
      continue;
    }
    if (y <= x) return true;
    if (x + tol < y) return false;
  }
  return false;
}

// Lineup_ScoreCandidates (0x141503610) and its sort (Lineup_CandidateLess 0x1414FFE80, MSVC std::sort). The criteria list and score
// weights are the mode's; criteria outside the list keep the initial 0xFFFF (-1, 0x141503780); the stamina scaling runs in mode 3 only
// (0x141503A71).
std::vector<Cand> candidates(const SimTeam& team, int pos, const RatingTables& t, int mode) {
  const CritList L = crits_of(mode);
  std::vector<Cand> v;
  for (size_t i = 0; i < team.roster.size(); ++i) {
    const SimPlayer& p = team.roster[i];
    Cand e;
    e.i = int(i);
    e.avail = p.available;
    for (int c = 0; c < 12; ++c) e.vals[c] = -1;
    int score = 0;
    for (int k = 0; k < L.n; ++k) {
      const int c = L.c[k];
      int x = criterion(c, p, pos, t);
      if (mode == kLineupRebuild && (c == 2 || c == 3 || c == 6 || c == 7) && p.stamina < 0x50)
        x = int(int64_t((1.0f - (1.0f - float(p.stamina) / 100.0f) * 0.35f) * float(x))) & 0xffff;
      e.vals[c] = x & 0xff;  // stored as the low byte (0x141503ACD)
      score += kScoreWeights[mode][c] * e.vals[c];
    }
    e.score = int16_t(score);
    v.push_back(e);
  }
  pes::competition::msvc_sort(v, [&](const Cand& a, const Cand& b) { return cand_less(a, b, L.c, L.n); });
  return v;
}

using Totals = detail::VariantTotals;

// Lineup_VariantBetter (0x1415041A0): a higher flag count loses, then the mode's weighted sum, then reg; modes 2 and 3 break a remaining
// tie on S (0x1415042B4 / 0x1415042BE), mode 4 on the players' form, mode 1 keeps the earlier variant (returns false).
bool better_variant(const Totals& a, const Totals& b, int mode) {
  const int* w = kVariantWeights[mode];
  const int A = a.F * w[4] + a.reg * w[0] + a.flag * w[1] + a.cond * w[3] + a.S * w[2];
  const int B = b.F * w[4] + b.reg * w[0] + b.flag * w[1] + b.cond * w[3] + b.S * w[2];
  if (a.flag > b.flag) return false;
  if (A != B) return A < B;
  if (a.reg != b.reg) return a.reg < b.reg;
  if (mode == kLineupByForm) return a.cond < b.cond;
  return (mode == kLineupByAbility || mode == kLineupRebuild) && a.S < b.S;
}

float f32(double x) { return float(x); }
}  // namespace

namespace detail {
bool variant_better(const VariantTotals& a, const VariantTotals& b, int mode) { return better_variant(a, b, mode); }
std::vector<int> candidate_order(const SimTeam& team, int pos, const RatingTables& t, int mode) {
  std::vector<int> v;
  for (const Cand& c : candidates(team, pos, t, mode)) v.push_back(c.i);
  return v;
}
}  // namespace detail

int SimPlayer::flag(int raw_pos) const {
  return pes::team::position_flag(g, raw_pos);
}

std::array<int, 11> auto_lineup(const SimTeam& team, const RatingTables& t) {
  std::array<int, 11> none;
  none.fill(-1);
  return auto_lineup(team, t, none);
}

std::array<int, 11> auto_lineup(const SimTeam& team, const RatingTables& t, const std::array<int, 11>& keep, int mode) {
  const size_t n = team.roster.size();
  std::map<int, std::vector<Cand>> C;
  for (uint8_t p : team.pos) if (!C.count(p)) C[p] = candidates(team, p, t, mode);

  auto priority = [&](int p, const std::array<int, 11>& slots, const std::vector<bool>& used) {  // Lineup_SlotPriority
    float f = 100.0f;
    for (size_t j = 0; j < n; ++j) {
      const SimPlayer& pl = team.roster[j];
      if (!pl.available || used[j] || !pl.flag(p)) continue;
      int cnt = 0;
      for (int k = 0; k < 11; ++k) cnt += slots[size_t(k)] < 0 && pl.flag(team.pos[size_t(k)]) != 0;
      f = f32(f - (cnt ? f32(1.0 / cnt) : 1.0f));
    }
    return f;
  };
  auto next_slot = [&](const std::array<int, 11>& slots, const std::vector<bool>& used) {  // Lineup_NextSlot
    float best = -1.0f;
    int bs = -1;
    for (int k = 0; k < 11; ++k) {
      if (slots[size_t(k)] >= 0) continue;
      if (team.pos[size_t(k)] == 0) return k;
      const float v = priority(team.pos[size_t(k)], slots, used);
      if (best <= v) { best = v; bs = k; }
    }
    return bs;
  };
  // round: Lineup_BuildVariant's 8th argument (SearchVariants' duplicate-rebuild round, 0 for the first build; disassembly 0x141504EE3):
  // 1 gives picks 5-9 the variant's skips 0-4 too, 2 does the same and sets the skip of picks 0-4 to 0.
  auto build = [&](int b, Totals& tot, int round = 0) {  // Lineup_BuildVariant
    std::array<int, 11> slots;
    slots.fill(-1);
    std::vector<bool> used(n, false);
    int gk = 0, locked = 0;
    // kept starters (Lineup_AssignA's prefilled slots). Lineup_BuildVariant (0x141504E10) sets its goalkeeper flag only when
    // Lineup_NextSlot hands it the goalkeeper slot, so a kept goalkeeper does not shift the skip index of the first five picks.
    for (size_t k = 0; k < 11; ++k)
      if (keep[k] >= 0 && size_t(keep[k]) < n && !used[size_t(keep[k])]) {
        slots[k] = keep[k];
        used[size_t(keep[k])] = true;
        ++locked;
      }
    for (int i = 0; i < 11 - locked; ++i) {
      const int k = next_slot(slots, used);
      if (k < 0) continue;
      const int p = team.pos[size_t(k)];
      size_t skip = 0;
      if (p == 0) gk = 1;
      else if (round != 0 && i >= 5 && i < 10) skip = kVariantSkips[b][i - 5];
      else if (i < 5 && round != 2) skip = kVariantSkips[b][i - gk];
      const auto& L = C[p];
      if (L.empty()) continue;
      int j;
      if (L.size() <= skip) {
        j = L[0].i;  // Lineup_PickNthCandidate: a list shorter than the skip yields its first entry
      } else {
        while (skip < L.size() && L[skip].i < 40 && used[size_t(L[skip].i)]) ++skip;
        if (skip >= L.size()) continue;
        j = L[skip].i;
      }
      used[size_t(j)] = true;
      slots[size_t(k)] = j;
      const SimPlayer& pl = team.roster[size_t(j)];
      tot.S += criterion(6, pl, p, t);
      tot.cond += pl.cond;
      tot.F += pl.user_tied ? 1 : 99;  // Lineup_LinkValue: 99 in ML for players not tied to the user's team (SimPlayer::user_tied)
      tot.reg += reg_pos(pl) == p;
      tot.flag += pl.flag(p) != 0;
      tot.avail += pl.available;
    }
    return slots;
  };
  // Lineup_SearchVariants: CPU matches evaluate variants 0, 4, 8, 12.
  std::array<int, 11> best;  // the result array as the search finds it: the locked entries (mode 1 keeps the map; mode 3 has none)
  for (size_t k = 0; k < 11; ++k) best[k] = keep[k] >= 0 && size_t(keep[k]) < n ? keep[k] : -1;
  // Lineup_SearchVariants (0x141500630, disassembly read 2026-11-29): its 6th argument, the user-match flag (Lineup_IsTodaysUserMatch),
  // builds all 16 variants instead of those with (v & 3) == 0. With the flag, a variant whose totals and player set equal an earlier variant
  // that is not itself a duplicate is rebuilt with round 1, and with round 2 when the rebuild is not better (Lineup_VariantBetter); a
  // better rebuild replaces it and ends the rounds.
  struct V { std::array<int, 11> s; Totals t; bool built = false, dup = false; };
  std::array<V, 16> vs;
  auto same = [](const V& a, const V& b) {
    if (a.t.S != b.t.S || a.t.avail != b.t.avail || a.t.reg != b.t.reg || a.t.flag != b.t.flag || a.t.cond != b.t.cond || a.t.F != b.t.F)
      return false;
    for (int x : a.s) if (std::find(b.s.begin(), b.s.end(), x) == b.s.end()) return false;
    return true;
  };
  for (int b = 0; b < 16; ++b) {
    if (!team.user_match && (b & 3) != 0) continue;
    V& v = vs[size_t(b)];
    v.s = build(b, v.t);
    v.built = true;
    if (!team.user_match) continue;
    for (int round = 1; round <= 2; ++round) {
      int d = -1;
      for (int e = 0; e < b && d < 0; ++e) if (vs[size_t(e)].built && !vs[size_t(e)].dup && same(vs[size_t(e)], v)) d = e;
      if (d < 0) break;
      v.dup = true;
      Totals tt;
      const auto ss = build(b, tt, round);
      if (better_variant(v.t, tt, mode)) { v.s = ss; v.t = tt; v.dup = false; break; }
    }
  }
  Totals bt;
  bool have = false;
  for (const V& v : vs) {
    if (!v.built || v.t.S == 0) continue;
    if (!have || better_variant(bt, v.t, mode)) { best = v.s; bt = v.t; have = true; }
  }
  return best;
}

// Team_AutoSelectLineup mode 3 in full: the XI above, then the bench of Lineup_AssignB (0x141500EF0): its first flag argument is
// SimTeam::user_match, the second is clear in the career (oracle runs with both clear, probe 56). `cap` is the lineup context's byte +8 (7 in MLSetup_RebuildLineupsByKind, 0x17 from
// Lineup_Context_Init otherwise). Lineup_RetagCandidates (0x1415051C0) and Lineup_SetEntryCriteria (0x141505410) re-tag the entries without
// reordering, so the lists keep the
// Lineup_BuildCandidates order. In rounds over formation slots 0-10, each slot takes the first unused entry of its position list
// (Lineup_PickNthCandidate, skip 0; 0xFF when none), at most once per position per round. While fewer than `cap` slots are filled:
// one bench goalkeeper only; defender/midfielder/forward picks stop at quotas from the formation's group counts ((cap - 12) * count / 10,
// rounded half away, forwards the rest); positions 2/3, 6/7, 9/10 take the alternative position's candidate instead when
// Lineup_CandidateLess prefers it under the bench criteria order (kBenchCrits) and the alternative has not been picked more (0x141504150, 0x141502DF0, tabulated by emulation).
// With 11 < cap the entries 11..cap-1 and cap..39 are each sorted by registered position, then roster index, empty last (qsort with
// 0x141505C30). Last, the unavailable players not placed, in roster order.
namespace {
// Lineup_AssignB (0x141500EF0) after the XI: `bench` (mode 1 only) is the map's slots 11-39 as they stood; see auto_lineup_slots and
// repair_lineup_slots.
std::array<int, 40> assign_bench(const SimTeam& team, const RatingTables& t, int cap, int mode, const std::array<int, 11>& xi,
                                 const std::array<int, 40>* bench) {
  struct Entry { int player = -1, reg = 13; };
  std::array<Entry, 40> e{};
  const size_t n = std::min<size_t>(team.roster.size(), 40);
  std::array<bool, 40> used{};
  for (size_t k = 0; k < 11; ++k) {
    e[k].player = xi[k];
    if (xi[k] >= 0 && size_t(xi[k]) < n) used[size_t(xi[k])] = true;
  }
  std::map<int, std::vector<Cand>> C;
  for (uint8_t p : team.pos) if (!C.count(p)) C[p] = candidates(team, p, t, mode);
  const CritList bench_list = bench_crits_of(mode);
  auto first_unused = [&](int p) -> int {  // index into C[p], -1 when none
    const auto it = C.find(p);
    if (it == C.end()) return -1;
    for (size_t k = 0; k < it->second.size(); ++k)
      if (it->second[k].i < 40 && !used[size_t(it->second[k].i)]) return int(k);
    return -1;
  };
  static constexpr int kAltOk[13] = {0, 0, 1, 1, 0, 0, 1, 1, 0, 1, 1, 0, 0};
  static constexpr int kAlt[13] = {13, 13, 3, 2, 13, 13, 7, 6, 13, 10, 9, 13, 13};
  int quota[3] = {0, 0, 0};
  {
    int gc[3] = {0, 0, 0};
    for (uint8_t p : team.pos) if (group(p) < 3) ++gc[group(p)];
    const float f = float(cap - 12);
    auto rnd = [](float x) { return x >= 0.0f ? x + 0.5f : x - 0.5f; };
    const float q0 = rnd(f * (float(gc[0]) / 10.0f)), q1 = rnd(f * (float(gc[1]) / 10.0f));
    quota[0] = int(uint32_t(int64_t(float(int(q0)))));
    quota[1] = int(uint32_t(int64_t(float(int(q1)))));
    quota[2] = int(uint32_t(int64_t((f - float(uint32_t(quota[0]))) - float(uint32_t(quota[1])))));
    // With the user-match flag (the manager's match of the day, and the page of his game plan): two defenders at least, and one forward more at the cost of the
    // larger of the other groups when there is none, only one for two or more forwards of the formation, or less than 18 of 100.
    if (team.user_match) {
      for (; quota[0] < 2; ++quota[0]) --quota[quota[1] <= quota[2] ? 2 : 1];
      if (quota[2] == 0 || (gc[2] > 1 && quota[2] <= 1) || float(quota[2]) / f < 0.18f) {
        --quota[quota[1] <= quota[0] ? 0 : 1];
        ++quota[2];
      }
    }
  }
  // With the flag, too: how well he plays the position counts as good for everybody who can play it, except a forward in midfield and a midfielder in attack.
  if (team.user_match)
    for (auto& [p, list] : C) {
      for (Cand& e : list) {
        const int at = group(p), own = group(reg_pos(team.roster[size_t(e.i)]));
        if ((at == 1 && own == 2) || (at == 2 && own == 1)) continue;
        for (const int c : {0, 1}) if (e.vals[c] > 0) e.vals[c] = 2;
        int score = 0;
        for (int k = 0; k < bench_list.n; ++k) if (const int c = bench_list.c[k]; e.vals[c] >= 0) score += kScoreWeights[mode][c] * e.vals[c];
        e.score = int16_t(score);
      }
      pes::competition::msvc_sort(list, [&](const Cand& a, const Cand& b) { return cand_less(a, b, bench_list.c, bench_list.n); });
    }
  std::array<int, 13> picks{};
  int grp[3] = {0, 0, 0};
  size_t count = 11;
  if (mode == kLineupRepair && bench) {  // 0x141501143: the old bench entries first, in order: available, unused players of the roster
    for (size_t k = 11; k < 40; ++k) {
      const int x = (*bench)[k];
      if (x < 0 || size_t(x) >= n || !team.roster[size_t(x)].available || used[size_t(x)]) continue;
      const int reg = reg_pos(team.roster[size_t(x)]);
      for (size_t s = 0; s < 11; ++s)  // one pick per formation slot of his registered position (the round limit below)
        if (team.pos[s] == reg) ++picks[size_t(reg)];
      e[count].player = x;
      e[count].reg = reg;
      ++count;
      used[size_t(x)] = true;
    }
  }
  const size_t sorted_from = count;  // 0x14150287F: the qsorts start after the entries placed so far (11 in mode 3)
  for (int round = 0; count < n; ++round) {
    // A round that adds nothing while every slot's pick count is already within the round changes no state but `round`, so every later
    // round adds nothing too and the game's loop would never end (a team without formation positions: every slot skipped). Stop there.
    const size_t count_before = count;
    for (size_t k = 0; k < 11 && count < n; ++k) {
      int p = team.pos[k];
      if (p < 0 || p >= 13) continue;
      if (!(size_t(cap) <= count || p != 0 || picks[0] != 1)) continue;
      int ci = first_unused(p);
      int cand = ci < 0 ? -1 : C[p][size_t(ci)].i;
      if (count < size_t(cap) && kAltOk[p]) {
        const int alt = kAlt[p];
        if (alt < 13 && C.count(alt) && !C[alt].empty() && picks[size_t(p)] <= picks[size_t(alt)]) {
          const int ai = first_unused(alt);
          const int acand = ai < 0 ? -1 : C[alt][size_t(ai)].i;
          if (acand != cand && ai >= 0 && ci >= 0 && cand_less(C[alt][size_t(ai)], C[p][size_t(ci)], bench_list.c, bench_list.n)) { p = alt; cand = acand; }
        }
      }
      int g = group(p);
      if (p == 0 || g > 2) g = 3;
      else if (count < size_t(cap) && quota[g] <= grp[g]) continue;
      if (picks[size_t(p)] > round) continue;
      ++picks[size_t(p)];
      e[count].player = cand;
      e[count].reg = cand >= 0 ? reg_pos(team.roster[size_t(cand)]) : 13;
      ++count;
      if (g < 3) ++grp[g];
      if (cand >= 0) used[size_t(cand)] = true;
    }
    if (count == count_before && *std::max_element(picks.begin(), picks.end()) <= round) break;
  }
  if (sorted_from < size_t(cap)) {
    auto less = [](const Entry& a, const Entry& b) {
      if (a.player < 0) return false;
      if (b.player < 0) return true;
      if (a.reg != b.reg) return a.reg < b.reg;
      return a.player < b.player;
    };
    const size_t c = std::min<size_t>(size_t(cap), 40);
    std::sort(e.begin() + long(sorted_from), e.begin() + long(c), less);
    std::sort(e.begin() + long(c), e.end(), less);
  }
  for (size_t i = 0; i < n && count < 40; ++i)
    if (!used[i] && !team.roster[i].available) { e[count++].player = int(i); used[i] = true; }
  std::array<int, 40> slots;
  for (size_t k = 0; k < 40; ++k) slots[k] = e[k].player;
  return slots;
}
}  // namespace

int captain_score(int age, int f27, int f30, int f5c, int f5e) {
  const int fixed = f5e * 5 + f5c * 15 - int(float(f27 + 1) * -0.05f) + std::min(f30, 7) * 4;
  const uint8_t b = uint8_t(uint8_t(int(float(fixed) + float(age - 25) * 1.5f)) + 30);
  return b < 40 ? 40 : std::min<int>(b, 99);
}

int lineup_captain(const SimTeam& team, const std::array<int, 40>& slots, int captain) {
  auto ok = [&](int x) { return x >= 0 && size_t(x) < team.roster.size() && team.roster[size_t(x)].available; };
  if (ok(captain) && std::find(slots.begin(), slots.begin() + 11, captain) != slots.begin() + 11) return captain;
  int best = slots[0], top = 0;
  for (size_t k = 0; k < 11; ++k)
    if (ok(slots[k]) && team.roster[size_t(slots[k])].captain_score > top) { best = slots[k]; top = team.roster[size_t(slots[k])].captain_score; }
  return best < 0 || size_t(best) >= team.roster.size() ? -1 : best;
}

std::array<int, 6> lineup_takers(const SimTeam& team, const std::array<int, 40>& slots, std::array<int, 6> takers, const std::function<int(int, int)>& score) {
  for (int role = 0; role < 6; ++role) {
    int& taker = takers[size_t(role)];
    const bool starts = taker >= 0 && std::find(slots.begin(), slots.begin() + 11, taker) != slots.begin() + 11;
    if (starts && (role != 2 || taker != takers[1])) continue;
    int best = slots[0], top = 0;
    for (size_t k = 0; k < 11; ++k) {
      const int x = slots[k];
      if (x < 0 || size_t(x) >= team.roster.size() || !team.roster[size_t(x)].available || (role == 2 && x == takers[1])) continue;
      const int value = team.pos[k] == 0 && role != 0 ? 1 : score(role, x);
      if (value > top) best = x, top = value;
    }
    taker = best;
  }
  return takers;
}

std::array<int, 40> auto_lineup_slots(const SimTeam& team, const RatingTables& t, int cap, int mode) {
  std::array<int, 11> none;
  none.fill(-1);
  return assign_bench(team, t, cap, mode, auto_lineup(team, t, none, mode), nullptr);
}

std::array<int, 40> repair_lineup_slots(const SimTeam& team, const RatingTables& t, const std::array<int, 40>& map, int cap) {
  const size_t n = std::min<size_t>(team.roster.size(), 40);
  auto ok = [&](int x) { return x >= 0 && size_t(x) < n && team.roster[size_t(x)].available; };
  std::array<int, 40> out = map;
  std::array<int, 11> keep;
  bool fill = false;
  for (size_t k = 0; k < 40; ++k) {  // Team_AutoSelectLineup_Core 0x141504699, mode 1
    if (k < 11) { keep[k] = ok(map[k]) ? map[k] : -1; out[k] = keep[k]; }
    if (k < n && !ok(map[k])) fill = true;
  }
  if (!fill) return out;  // only Lineup_FinaliseA/B run: they set the captain and set-piece roles, not the slots
  return assign_bench(team, t, cap, kLineupRepair, auto_lineup(team, t, keep, kLineupRepair), &map);
}

namespace {
std::vector<int> build_squad(const SimTeam& team, const RatingTables& t, Xorshift128& rng,
                             std::array<int, 11>* starters = nullptr) {
  std::array<int, 11> xi;
  if (team.cpu) xi = auto_lineup(team, t);
  else for (size_t k = 0; k < 11; ++k) xi[k] = team.slots[k] < team.roster.size() ? team.slots[k] : -1;
  if (starters) *starters = xi;
  struct Key { int i; uint32_t key; };
  std::vector<Key> bench;
  for (size_t i = 0; i < team.roster.size(); ++i)
    if (std::find(xi.begin(), xi.end(), int(i)) == xi.end() && team.roster[i].available)
      bench.push_back({int(i), rng.below(100)});
  pes::competition::msvc_sort(bench, [](const Key& a, const Key& b) { return a.key > b.key; });
  std::vector<int> order;
  for (const auto& k : bench) order.push_back(k.i);
  const uint32_t a = rng.below(5);
  const int b0 = int(rng.below(5 - (a != 0))) + (a != 0);
  const int c = int(rng.below(4)) + 4;
  const int d = int(rng.below(4)) + 7;
  for (int u : {b0, c, d}) {  // MatchSim_PickSubstitute
    if (u >= 11) continue;
    const int code = team.pos[size_t(u)];
    int pick = -1, best = 0;
    for (int j : order) {
      const SimPlayer& pl = team.roster[size_t(j)];
      if (pl.flag(code)) { pick = j; break; }
      const int r = pes::team::position_rating(pl.g, t, code, 2) & 0xff;
      if (best < r && code != 0) { pick = j; best = r; }
    }
    if (pick >= 0) {
      order.erase(std::find(order.begin(), order.end(), pick));
      // The user club's scorer and assist lists keep its stored XI: the substitution draws happen but do not change
      // it (probe 38 and 40: the first scorer bound equals the stored XI's for 4 of 4 user-side picks).
      if (team.cpu) xi[size_t(u)] = pick;
    }
  }
  std::vector<int> out;
  for (int x : xi) if (x >= 0) out.push_back(x);
  return out;
}

int team_rating(const SimTeam& team, const RatingTables& t) {
  std::vector<uint8_t> r;
  for (const auto& p : team.roster) r.push_back(uint8_t(pes::team::player_rating(p.g, t)));
  return pes::team::team_rating(r);
}

void goal_events(const SimTeam& team, const std::vector<int>& xi, int goals, Xorshift128& rng, std::vector<EntryStats>& stats) {
  if (goals <= 0 || xi.empty()) return;  // a side without a lineup (a user club the model leaves idle until it has no players) scores without scorers; the game never has one
  struct E { int i; int key; };
  std::vector<E> sc, as;
  for (int j : xi) {
    const SimPlayer& p = team.roster[size_t(j)];
    int a = p.g[0x14], s = p.g[0x15] + p.g[0x16];
    const int pos = reg_pos(p);
    if (pos >= 2 && pos <= 3) { if (a - 5 != 0) a -= 5; if (s - 10 > 0) s -= 10; }
    else if (pos == 1) { if (a - 10 != 0) a -= 10; if (s - 20 > 0) s -= 20; }
    else if (pos == 0) { a = 0; s = 0; }
    sc.push_back({j, a & 0xff});
    as.push_back({j, s & 0xff});
  }
  auto desc = [](const E& x, const E& y) { return x.key > y.key; };
  pes::competition::msvc_sort(sc, desc);
  pes::competition::msvc_sort(as, desc);
  for (int g = 0; g < goals; ++g) {  // MatchSim_PickGoalEventPlayer: scorer, then assist
    const int b0 = sc[0].key;
    const int base = b0 > 20 ? b0 - 20 : b0;
    int cum = 0, bands[5];
    for (int i = 0; i < 5; ++i) {
      int w = kScorerWeights[i];
      if (size_t(i) < sc.size() && base < sc[size_t(i)].key && sc[size_t(i)].key - base > w) w = sc[size_t(i)].key - base;
      cum += w;
      bands[i] = cum;
    }
    const int r = int(rng.below(uint32_t(cum)));
    int k = 0;
    while (k < 5 && r >= bands[k]) ++k;
    const int scorer = k < 5 && size_t(k) < sc.size() ? sc[size_t(k)].i : -1;
    cum = 0;
    for (int i = 0; i < 5; ++i)
      if (!(size_t(i) < as.size() && as[size_t(i)].i == scorer)) cum += kAssistWeights[i];
    const int ra = int(rng.below(uint32_t(cum)));
    int assist = -1;  // the fifth band is "no assist"
    cum = 0;
    for (int i = 0; i < 4 && assist < 0; ++i) {
      if (size_t(i) < as.size() && as[size_t(i)].i == scorer) continue;
      cum += kAssistWeights[i];
      if (ra < cum && size_t(i) < as.size()) assist = as[size_t(i)].i;
    }
    for (size_t k2 = 0; k2 < xi.size(); ++k2) {
      if (xi[k2] == scorer && stats[k2].goals < 99) ++stats[k2].goals;
      if (xi[k2] == assist && stats[k2].assists < 99) ++stats[k2].assists;
    }
  }
}

// MatchSim_SideEventsB (0x141333730): the side's players by their rating in the registered position get the rank's rating of the result, 3 more
// with a goal, else 2 more with an assist.
void side_ratings(const SimTeam& team, const std::vector<int>& xi, const uint8_t (&by_rank)[11], const RatingTables& t, std::vector<EntryStats>& stats) {
  struct E { size_t k; int key; };
  std::vector<E> order;
  for (size_t k = 0; k < xi.size(); ++k) {
    const SimPlayer& p = team.roster[size_t(xi[k])];
    order.push_back({k, pes::team::position_rating(p.g, t, 0xD, 2) & 0xff});
    if (const int pos = reg_pos(p); pos >= 0 && pos < 13) stats[k].role = kEntryRole[pos];
  }
  pes::competition::msvc_sort(order, [](const E& x, const E& y) { return x.key > y.key; });
  for (size_t r = 0; r < order.size() && r < 11; ++r) {
    EntryStats& s = stats[order[r].k];
    s.rating = uint8_t(std::min(100, by_rank[r] + (s.goals ? 3 : s.assists ? 2 : 0)));
  }
}
}  // namespace

MatchGoalsOut sim_cpu_match(const SimTeam& home, const SimTeam& away, const pes::competition::TieRules& rules,
                            const RatingTables& t, Xorshift128& rng, bool et_away_goals) {
  using namespace pes::competition;
  MatchGoalsOut r;
  const auto xh = build_squad(home, t, rng, &r.start_home);
  const auto xa = build_squad(away, t, rng, &r.start_away);
  const uint8_t rh = uint8_t(team_rating(home, t)), ra = uint8_t(team_rating(away, t));
  auto kpos = [](const SimTeam& s) {
    std::array<uint8_t, 11> p;
    std::copy(s.pos.begin(), s.pos.end(), p.begin());
    return formation_goal_bonus(p);
  };
  auto outcome_score = [&] {
    r.outcome = draw_outcome(rh, ra, rng);
    const int k = r.outcome == kHomeWin ? kpos(home) : r.outcome == kAwayWin ? kpos(away) : 0;
    const auto g = draw_score(r.outcome, rh, ra, k, rng);
    r.goals.home = g.first;
    r.goals.away = g.second;
  };
  outcome_score();
  if (!result_allowed(r.goals, rules)) {  // MatchSim_SimCpuMatch knockout path
    r.outcome = kDraw;
    if (!rules.penalties)
      while (!result_allowed(r.goals, rules)) outcome_score();
    if (rules.extra_time && r.outcome == kDraw) r.outcome = extra_time(r.goals, rules, rng, et_away_goals);
    if (rules.penalties && r.outcome == kDraw) r.outcome = penalties(r.goals, rng);
  }
  r.stats_home.resize(xh.size());
  r.stats_away.resize(xa.size());
  goal_events(home, xh, r.goals.home + r.goals.et_home, rng, r.stats_home);
  goal_events(away, xa, r.goals.away + r.goals.et_away, rng, r.stats_away);
  side_ratings(home, xh, r.outcome == kDraw ? kRatingDraw : r.outcome == kHomeWin ? kRatingWin : kRatingLoss, t, r.stats_home);
  side_ratings(away, xa, r.outcome == kDraw ? kRatingDraw : r.outcome == kAwayWin ? kRatingWin : kRatingLoss, t, r.stats_away);
  for (const auto& [s, rolls] : {std::pair{&home, &r.rolls_home}, std::pair{&away, &r.rolls_away}})  // MatchSim_PostMatch: one MatchSim_PostMatchDraw per roster player
    for (size_t k = 0; k < s->post_count && k < s->roster.size(); ++k) rolls->push_back(s->roster[k].post_draw ? int(rng.below(99)) : -1);
  r.xi_home = xh;
  r.xi_away = xa;
  return r;
}

}  // namespace pes::match
