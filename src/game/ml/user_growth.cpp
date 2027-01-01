#include "ml/user_growth.h"

#include <algorithm>
#include <array>

#include "ml/date.h"
#include "ml/regulation_queries.h"
#include "ml/ml_day_internal.h"
#include "ml/user_dev_pass.h"
#include "ml/user_training.h"
#include "team/rating.h"

// One rounding per float operation, as the game's single-precision code (no fused multiply-add).
#pragma STDC FP_CONTRACT OFF

namespace pes::ml {
namespace {

std::array<int32_t, pes::team::kGetters> getters(const pes::team::DevSamplePlayer& d) {
  std::array<int32_t, pes::team::kGetters> g;
  std::copy_n(d.f.begin(), g.size(), g.begin());
  return g;
}

// FUN_14153C6B0's own term: the player's phase traits (0x142984F70 row, ids other than 16; none for phase 0 or 0x17) holding a trait 0
// give 5, 10 or 20 by bucket (+0x140 >> 30; 2 when the PlayerDev_Phases row's byte 0x27 is 0).
float own_phase_term(const pes::team::DevSamplePlayer& d, const DevelopmentTables& t) {
  if (d.phase == 0 || d.phase == 0x17 || size_t(d.phase) >= t.boost.traits.size()) return 0.0f;
  const auto& tr = t.boost.traits[size_t(d.phase)];
  if (std::find(tr.begin(), tr.end(), 0) == tr.end()) return 0.0f;
  int u = d.bucket;
  if (d.phase > 0x16 || t.dev.phase_rows[size_t(d.phase)][0x27] == 0) u = 2;
  return u == 1 ? 5.0f : u == 2 ? 10.0f : u == 3 ? 20.0f : 0.0f;
}

// MLUser_TrainingAbilityList(list, 1).
std::vector<int> ability_list(const DevelopmentTables& t) {
  std::vector<int> v(t.season_dev.ids.begin(), t.season_dev.ids.end());
  v.insert(v.end(), t.user_growth.extra_ids.begin(), t.user_growth.extra_ids.end());
  return v;
}

constexpr float kDaysPerYear = 365.0f;   // 0x142984840
constexpr float kAgeScale9 = 0.9f;       // Float_0_9, game kind 9
constexpr float kTrainScale9 = 0.8f;     // 0x142572348, game kind 9
constexpr float kSumScale = 10.0f;       // 0x143508C38

}  // namespace

int growth_accumulate(int16_t& acc, int id, int n) {
  if (id > 0x6B) return 0;
  const int a = acc;
  if (id > 0 && id < 0xE) {
    if (a == 10000) return 0;
    const int s = a + n;
    if (a < 5000) {
      if (s < 10000) { acc = int16_t(s); return s < 5000 ? 0 : 1; }
    } else if (s < 10000) {
      acc = int16_t(s);
      return 0;
    }
    acc = 10000;
    return 2;
  }
  if (id >= 0x3C) {
    if (a == 10000) return 0;
    if (a + n > 9999) { acc = 10000; return 1; }
    acc = int16_t(a + n);
    return 0;
  }
  const int s = a + n, q = s / 10000;
  if (q > 0) { acc = int16_t(s - q * 10000); return q; }
  if (s >= 0) { acc = int16_t(s); return 0; }
  acc = int16_t(s - q * 10000 + 10000);  // the game's rule: -10000 leaves 10000 and returns -2
  return (s - 10000) / 10000;
}

bool in_user_club(const World& w, uint32_t idx) {
  const Player& p = w.players[idx];
  if (p.id30 == 0) return false;
  const Team* club = detail::manager_team(w);
  if (!club) return false;
  // shortcut: EditData +0x1819540 (the kind-10 player key) and FUN_140B388C0 are not read; Master League only.
  const int state = int(p.w13c & 0xF);
  if (state == 5 || state == 6) return false;
  if (p.team0 == club->handle) return true;
  if ((p.f14a & 1) && p.loan_owner == club->handle) return true;
  return state == 3;
}

float growth_teammate_factor(const World& w, const DevelopmentTables& t, uint32_t idx, std::vector<std::string>* issues) {
  const Team* team = w.team_of(w.players[idx].team0);
  if (!team) return 0.0f;
  const int reg = w.dev[idx].f[0];
  float sum = 0.0f;
  uint32_t count = 0;
  for (uint32_t m : team->roster) {
    if (m == idx || m >= w.dev.size() || w.players[m].id30 == 0) continue;
    const auto& o = w.dev[m];
    const int u = o.bucket == 0 ? 2 : o.bucket;
    int cls = 0;
    if (o.phase != 0 && o.phase != 0x17) {
      if (size_t(o.phase) >= t.user_growth.teammate_class.size()) {
        if (issues) issues->push_back("user growth: teammate phase " + std::to_string(o.phase) + " outside the class table");
        continue;
      }
      cls = t.user_growth.teammate_class[size_t(o.phase)];
    }
    float f = cls == 2 ? float(u - 1) * 0.7f + 1.7f : cls == 3 ? float(u - 1) * 0.7f + 3.8f : cls == 4 ? 5.9f : 0.0f;
    const int level = pes::team::position_flag(getters(o), reg);
    if (f == 0.0f || level == 0) continue;
    if (level == 1) f = f * 0.5f;
    if (reg == 0) f = f * 1.5f;
    sum = sum + f;
    ++count;
  }
  float x = count ? (sum + sum + 2.0f) - float(count * 2) : 0.0f;
  x = (x + own_phase_term(w.dev[idx], t)) / 100.0f;
  return 1.0f < x ? 1.0f : x;  // minss(1.0, x)
}

float growth_rating_factor(const World& w, const DevelopmentTables& t, uint32_t idx) {
  const auto& d = w.dev[idx];
  if (w.players[idx].id30 == 0 || d.phase >= 0x17 || d.phase == 0) return 1.0f;
  const auto& tr = t.boost.traits[size_t(d.phase)];
  if (std::find(tr.begin(), tr.end(), 1) == tr.end()) return 1.0f;
  const int u = t.dev.phase_rows[size_t(d.phase)][0x27] == 0 ? 2 : d.bucket;
  return u == 1 ? 1.05f : u == 2 ? 1.1f : u == 3 ? 1.2f : 1.0f;
}

const Match::ResultEntry* result_entry(const Match& m, uint64_t ref) {
  for (const auto& side : m.result)
    for (const auto& e : side)
      if ((e.ref & 0xFFFF) == (ref & 0xFFFF) && e.ref >> 32 == ref >> 32) return &e;  // the game compares the index and the id
  return nullptr;
}

float growth_squad_match_factor(const World& w, const DevelopmentTables& t, uint32_t team, const Match& m) {
  const Team* tm = w.team_of(team);
  if (!tm) return 1.0f;
  float f = 1.0f;
  const uint32_t captain = tm->captain < tm->roster.size() ? tm->roster[tm->captain] : 0xFFFFFFFFu;
  for (uint32_t j : tm->roster) {
    if (j >= w.dev.size() || w.players[j].id30 == 0) continue;
    const auto& o = w.dev[j];
    const bool listed = o.phase != 0 && o.phase != 0x17 && size_t(o.phase) < t.boost.traits.size();
    if (j == captain && listed)
      for (int tr : t.user_growth.captain_traits[size_t(o.phase)]) {
        if (tr == 3) f = f * (float(uint32_t(o.bucket)) * 0.05f + 1.0f);
        else if (tr == 4) f = f * 1.3f;
        else if (tr == 5) f = f * 1.4f;
      }
    if (!listed) continue;
    for (int tr : t.boost.traits[size_t(o.phase)]) {
      if (tr == 16 || tr != 8) continue;
      if (const auto* e = result_entry(m, uint64_t(w.players[j].id30) << 32 | j)) {
        const int r = e->rating;
        if (r < 0x33) f = f * 0.7f;
        else if (r > 0x37) f = f * (r < 0x3D ? 1.1f : r < 0x42 ? 1.2f : 1.3f);
      }
      break;
    }
  }
  return f;
}

int growth_league_rounds(const World& w, uint32_t team) {
  const int reg = first_league_regulation(w, team);
  const World::RegWords* r = reg >= 0 ? reg_of(w, reg) : nullptr;
  if (!r) return 30;  // no league regulation, or none with a table row (FUN_140AF9A50): the default
  uint32_t n = 0;
  auto add = [&](int id, const World::RegWords& x) {  // +0x300 bits 19..24, less +0x308 bits 29..31 when +0x308 bit 16 and not more
    const uint32_t k = uint32_t(filed_rounds(w, id)), sub = x.legs();
    n += k;
    if ((x.w308 >> 16 & 1) && sub <= k) n -= sub;
  };
  if (r->type == 6) {  // Competition_LeagueRegulationList filtered to the same country index (+0x30C bits 7..12) and periods 12-13
    const uint32_t country = r->area();
    for (const auto& [id, x] : w.reg_words)
      if (is_league_type(period_of(x)) && x.area() == country && unsigned(period_of(x) - 12) < 2) add(id, x);
    return int(n);
  }
  bool children = false;  // Competition_Regulation_GetChildIds: the rows whose parent (+0x76) is the regulation
  for (const auto& [id, x] : w.reg_words)
    if (x.w76 == reg) { children = true; add(id, x); }
  if (!children) add(reg, *r);
  return int(n);
}

namespace {

// FUN_141535AE0(rec, &days, 0, 0, 0x1E) for game kind 9. `um` = the prepared user match (its result record), or nullptr. Returns the
// ability carries. outlook: the same call with the third argument 1 (its fourth and fifth are raw and kind): other terms, no match, and the
// accumulators stay as they are.
int grow_player(const World& w, const DevelopmentTables& t, uint32_t idx, pes::team::DevSamplePlayer& d, World::TrainingEntry* entry, uint32_t days, const Match* um,
                const GrowthOutlook* outlook, std::vector<std::string>* issues) {
  const Player& p = w.players[idx];
  const Team* club = detail::manager_team(w);
  const int state = int(p.w13c & 0xF);
  const bool loaned = club && (((p.f14a & 1) && p.loan_owner == club->handle) || state == 3);
  const auto& terms = t.user_growth.terms[outlook && outlook->raw ? 3 : loaned ? 2 : outlook ? 1 : 0];
  const int kind = outlook ? outlook->kind : 0x1E;
  const float f38c = growth_teammate_factor(w, t, idx, issues);
  // The last match: minutes factor (0.5 under 46 minutes when played, 1 from 46, else 0) and rating / 10 (5 without an entry).
  const Match::ResultEntry* me = um ? result_entry(*um, uint64_t(p.id30) << 32 | idx) : nullptr;
  const float minutes_f = !me ? 0.0f : me->minutes < 0x2E ? (me->played ? 0.5f : 0.0f) : 1.0f;
  const float rating = me ? float(me->rating) / 10.0f : 5.0f;
  // The league weight: none (the match term off) for a loaned / state-3 player or without a slot team, 30 by default.
  int rounds = 30;
  bool no_league = loaned || !w.team_of(p.team0);
  if (!no_league) {
    rounds = growth_league_rounds(w, p.team0);
    if (rounds == 0) { no_league = true; rounds = 30; }
  }
  const float u404 = growth_rating_factor(w, t, idx);
  const float f3b8 = um ? growth_squad_match_factor(w, t, p.team0, *um) : 1.0f;
  const uint32_t to_new_year = uint32_t(days_between(make_date(date_year(w.date) + 1, 1, 1), w.date));
  const bool gk = pes::team::position_flag(getters(d), 0) != 0;
  int carries = 0;
  for (int id : ability_list(t)) {
    const bool extra = std::find(t.user_growth.extra_ids.begin(), t.user_growth.extra_ids.end(), id) != t.user_growth.extra_ids.end();
    size_t row = 0;
    if (!extra) {
      while (row < t.season_dev.ids.size() && t.season_dev.ids[row] != id) ++row;
      if (row == t.season_dev.ids.size()) return carries;  // Player_AgeCurveHelper finds no row: band 3 stops the call
    }
    float sum = 0.0f;
    uint32_t chunk = std::min(days, to_new_year), done = 0;
    int age = p.age;
    while (days != 0) {
      int band = 0;
      float coef = 0.0f;
      if (extra) {
        const int a = p.age - p.age_adj;
        band = a > 0 ? 2 : a == 0 ? 1 : 0;
      } else {
        const int a = (age & 0xFF) - p.age_adj;
        const size_t col = a <= 14 ? 0 : a >= 41 ? 25 : size_t(a - 15);
        const int c = t.season_dev.coef[row][col];
        coef = float(c);
        band = c > 0 ? 0 : c < 0 ? 2 : 1;
      }
      const float a = float(band == 2 ? p.growth >> 9 & 0xFF : p.growth & 0x1FF) / 100.0f;
      const int amount = training_amount(entry, id, kind, outlook && outlook->raw, t.training);
      float age_t = ((coef - terms[0][size_t(band)]) * a) / kDaysPerYear;
      float train = 0.0f;
      if (p.days_out == 0) {  // record byte +0x148 (days out)
        train = ((float(amount) * terms[1][size_t(band)]) / 100.0f * a) / kDaysPerYear;
        train = train + train * f38c;
      }
      float match = 0.0f;
      if (age == p.age && me && !no_league)
        match = ((terms[2][size_t(band)] * minutes_f * (rating / 6.0f) * float(amount)) / 100.0f * a) / float(uint32_t(rounds)) * u404 * f3b8;
      if ((id == 0x10 || (id >= 0x1C && id <= 0x1F)) && !gk) age_t = match = 0.0f;
      if (extra) age_t = 0.0f;  // FUN_141534B50
      const float fd = float(chunk);
      sum = sum + ((fd * train * kTrainScale9 + fd * age_t * kAgeScale9) + match) * kSumScale;
      ++age;
      done += chunk;
      if (days <= done) break;
      chunk = std::min(days - done, 365u);
    }
    // FUN_1415358D0(rec, &id, &sum, 2, true): the value bounds, then the accumulator (a zeroed temporary for a player without an entry).
    const int v = d.f[size_t(id)];
    if (id == 0x2C || id == 0x20 || id == 0x28 || id == 0x29) {
      const int cap = id == 0x28 ? 7 : id == 0x29 ? 2 : 3;
      if ((0.0f < sum && v >= cap) || (sum < 0.0f && v == 0)) continue;
    } else if ((0.0f < sum && v > 0x62) || (sum < 0.0f && v < 0x29)) {
      continue;
    }
    int16_t temp = entry ? entry->acc[size_t(id)] : int16_t(0);
    const int carry = growth_accumulate(entry && !outlook ? entry->acc[size_t(id)] : temp, id, int(sum));
    if (carry != 0) {
      d.f[size_t(id)] = v + carry;
      ++carries;
    }
  }
  return carries;
}

}  // namespace

void growth_outlook(const World& w, const DevelopmentTables& t, uint32_t idx, pes::team::DevSamplePlayer& d, uint32_t days, const GrowthOutlook& how) {
  if (t.user_growth.loaded && t.season_dev.complete()) grow_player(w, t, idx, d, const_cast<World::TrainingEntry*>(find_training_entry(w, idx)), days, nullptr, &how, nullptr);
}

UserGrowthReport user_growth_step(World& w, const DevelopmentTables& t, uint32_t days) {
  UserGrowthReport r;
  if (!t.user_growth.loaded || !t.season_dev.complete()) {
    r.issues.push_back("user growth: tables not loaded, step skipped");
    return r;
  }
  if (!detail::manager_team(w)) return r;
  // ML_UserMatch_Prepare's id (owner+0x50 +0x35968): the user club's match of today, else none.
  const Match* um = nullptr;
  const uint32_t club = detail::manager_team(w)->handle;
  for (const Match& m : w.matches)
    if (m.date == w.date && (m.home == club || m.away == club)) { um = &m; break; }
  if (um && !um->has_result) {
    r.issues.push_back("user growth: today's user match has no result record (no ratings without the match engine); match term off");
    um = nullptr;
  }
  int no_entry = 0;
  for (uint32_t i = 0; i < w.players.size() && i < w.dev.size(); ++i) {
    if (!in_user_club(w, i)) continue;
    no_entry += find_training_entry(w, i) == nullptr;
    const int before = pes::team::position_rating(getters(w.dev[i]), t.rating, 0xD, 2) & 0xFF;
    r.carries += grow_player(w, t, i, w.dev[i], const_cast<World::TrainingEntry*>(find_training_entry(w, i)), days, um, nullptr, &r.issues);
    ++r.players;
    const int after = pes::team::position_rating(getters(w.dev[i]), t.rating, 0xD, 2) & 0xFF;
    if (after - before > 0) {
      add_progress(w, i, 2);
      ++r.progress;
    }
  }
  // The game gives a signing an entry with drawn accumulators (MLUser_Player_InitTraining); the host creates none after the load.
  if (no_entry)
    r.issues.push_back("user growth: " + std::to_string(no_entry) + " members without a training entry (entry creation not modelled)");
  return r;
}

}  // namespace pes::ml
