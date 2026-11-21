#include "match/match_day.h"

#include <algorithm>
#include <map>

#include "competition/club_ranking.h"

namespace pes::match {

using pes::competition::MatchGoals;
using pes::competition::MatchOutcome;
using pes::competition::Xorshift128;
using pes::team::RatingTables;

namespace {
constexpr int kPosField[13] = {13, 10, 11, 12, 6, 7, 8, 9, 5, 3, 4, 2, 1};  // 0x142978F90
constexpr int kCrits[6] = {1, 7, 5, 0, 6, 4};                              // mode 3 criteria (0x14297E460)
constexpr uint8_t kVariantSkips[16][5] = {  // 0x143508930 (file-initialised .data)
    {0, 0, 0, 0, 0}, {0, 0, 0, 0, 1}, {0, 0, 0, 1, 0}, {0, 0, 0, 1, 1}, {0, 0, 1, 0, 0}, {0, 0, 1, 0, 1},
    {0, 0, 1, 1, 0}, {0, 1, 0, 0, 0}, {0, 1, 0, 0, 1}, {0, 1, 0, 1, 0}, {0, 1, 1, 0, 0}, {1, 0, 0, 0, 0},
    {1, 0, 0, 0, 1}, {1, 0, 0, 1, 0}, {1, 0, 1, 0, 0}, {1, 1, 0, 0, 0}};
constexpr int kVariantWeights[5] = {3, 5, 2, 3, 1};  // 0x14297E438 mode 3: reg, flag, S, cond, F
constexpr int kScorerWeights[5] = {20, 10, 5, 2, 1};   // 0x1428E61C8
constexpr int kAssistWeights[5] = {20, 15, 10, 5, 50};  // 0x1428E61E0

int group(int raw) { return raw >= 1 && raw <= 3 ? 0 : raw >= 4 && raw <= 8 ? 1 : raw >= 9 && raw <= 12 ? 2 : 3; }

int reg_pos(const SimPlayer& p) { return p.g[0]; }

// Lineup_CriterionValue (0x141502EB0), the criteria mode 3 uses.
int criterion(int c, const SimPlayer& p, int pos, const RatingTables& t) {
  const int reg = reg_pos(p);
  switch (c) {
    case 1: return p.flag(pos);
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

// Lineup_ScoreCandidates (0x141503610) and its sort (Lineup_CandidateLess 0x1414FFE80, MSVC std::sort).
std::vector<Cand> candidates(const SimTeam& team, int pos, const RatingTables& t) {
  std::vector<Cand> v;
  for (size_t i = 0; i < team.roster.size(); ++i) {
    const SimPlayer& p = team.roster[i];
    Cand e;
    e.i = int(i);
    e.avail = p.available;
    for (int c : kCrits) {
      int x = criterion(c, p, pos, t);
      if ((c == 2 || c == 3 || c == 6 || c == 7) && p.stamina < 0x50)
        x = int(int64_t((1.0f - (1.0f - float(p.stamina) / 100.0f) * 0.35f) * float(x))) & 0xffff;
      e.vals[c] = x;
    }
    e.score = 10 * e.vals[1] + e.vals[7] + e.vals[5] + e.vals[0] + e.vals[6] + e.vals[4];
    v.push_back(e);
  }
  pes::competition::msvc_sort(v, [](const Cand& a, const Cand& b) {
    if (a.avail != b.avail) return a.avail;
    if (a.score != b.score) return a.score > b.score;
    int tol = 0;
    for (int c : kCrits) {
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
  });
  return v;
}

struct Totals { int S = 0, avail = 0, reg = 0, flag = 0, cond = 0, F = 0; };

bool variant_better(const Totals& a, const Totals& b) {  // Lineup_VariantBetter (0x1415041A0), mode 3
  const int* w = kVariantWeights;
  const int A = a.F * w[4] + a.reg * w[0] + a.flag * w[1] + a.cond * w[3] + a.S * w[2];
  const int B = b.F * w[4] + b.reg * w[0] + b.flag * w[1] + b.cond * w[3] + b.S * w[2];
  if (a.flag > b.flag) return false;
  if (A != B) return A < B;
  if (a.reg != b.reg) return a.reg < b.reg;
  return a.S < b.S;
}

float f32(double x) { return float(x); }
}  // namespace

int SimPlayer::flag(int raw_pos) const {
  return raw_pos >= 0 && raw_pos < 13 ? g[size_t(kPosField[raw_pos])] : 0;
}

std::array<int, 11> auto_lineup(const SimTeam& team, const RatingTables& t) {
  std::array<int, 11> none;
  none.fill(-1);
  return auto_lineup(team, t, none);
}

std::array<int, 11> auto_lineup(const SimTeam& team, const RatingTables& t, const std::array<int, 11>& keep) {
  const size_t n = team.roster.size();
  std::map<int, std::vector<Cand>> C;
  for (uint8_t p : team.pos) if (!C.count(p)) C[p] = candidates(team, p, t);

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
  auto build = [&](int b, Totals& tot) {  // Lineup_BuildVariant
    std::array<int, 11> slots;
    slots.fill(-1);
    std::vector<bool> used(n, false);
    int gk = 0, locked = 0;
    for (size_t k = 0; k < 11; ++k)  // kept starters (Lineup_AssignA's prefilled slots)
      if (keep[k] >= 0 && size_t(keep[k]) < n && !used[size_t(keep[k])]) {
        slots[k] = keep[k];
        used[size_t(keep[k])] = true;
        ++locked;
        if (team.pos[k] == 0) gk = 1;
      }
    for (int i = 0; i < 11 - locked; ++i) {
      const int k = next_slot(slots, used);
      if (k < 0) continue;
      const int p = team.pos[size_t(k)];
      size_t skip = 0;
      if (p == 0) gk = 1;
      else if (i < 5) skip = kVariantSkips[b][i - gk];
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
      tot.F += 99;  // Lineup_LinkValue: 99 in ML for players not tied to the user's team
      tot.reg += reg_pos(pl) == p;
      tot.flag += pl.flag(p) != 0;
      tot.avail += pl.available;
    }
    return slots;
  };
  // Lineup_SearchVariants: CPU matches evaluate variants 0, 4, 8, 12.
  std::array<int, 11> best;
  best.fill(-1);
  Totals bt;
  bool have = false;
  for (int b = 0; b < 16; b += 4) {
    Totals tot;
    const auto s = build(b, tot);
    if (tot.S == 0) continue;
    if (!have || variant_better(bt, tot)) { best = s; bt = tot; have = true; }
  }
  return best;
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

void goal_events(const SimTeam& team, const std::vector<int>& xi, int goals, Xorshift128& rng) {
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
    rng.below(uint32_t(cum));
  }
}
}  // namespace

MatchGoalsOut sim_cpu_match(const SimTeam& home, const SimTeam& away, const pes::competition::TieRules& rules,
                            const RatingTables& t, Xorshift128& rng) {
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
    if (rules.extra_time && r.outcome == kDraw) r.outcome = extra_time(r.goals, rules, rng);
    if (rules.penalties && r.outcome == kDraw) r.outcome = penalties(r.goals, rng);
  }
  goal_events(home, xh, r.goals.home + r.goals.et_home, rng);
  goal_events(away, xa, r.goals.away + r.goals.et_away, rng);
  for (const SimTeam* s : {&home, &away})  // MatchSim_PostMatch: one MatchSim_PostMatchDraw per roster player
    for (size_t k = 0; k < s->post_count && k < s->roster.size(); ++k)
      if (s->roster[k].post_draw) rng.below(99);
  r.xi_home = xh;
  r.xi_away = xa;
  return r;
}

}  // namespace pes::match
