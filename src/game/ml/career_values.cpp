#include "ml/awards.h"
#include "ml/career_values.h"

#include <algorithm>
#include <cmath>

#include "ml/ml_day.h"
#include "ml/x86_convert.h"

// Each step rounds as the game's separate single-precision SSE instructions do.
#pragma STDC FP_CONTRACT OFF

namespace pes::ml {

int club_rank_byte(uint32_t rank) {
  if (rank == 0 || rank > 400) return 0;
  if (rank <= 10) return 9;
  if (rank <= 30) return 8;
  if (rank <= 60) return 7;
  if (rank <= 100) return 6;
  return 5 - int((rank - 101) / 60);
}

int fame_rank_term(uint32_t state, bool has_team, int rank_byte) {
  if (state == 2 || state == 6) return 2;
  if (state == 1) return 5;
  if (state == 0 && has_team) return std::min(rank_byte, 9);
  return 0;
}

int creation_fame(int rating, int cls, int k) {
  return std::max(0, (k + (std::min(cls, 7) - 12) * 2) * 50 + rating * 20);
}

int32_t creation_wage(uint32_t stored_wage, const WageInput& in) {
  if (int32_t(stored_wage) > 0) return int32_t(stored_wage);
  return player_value(in);
}

namespace {

// The stored branch Finance_Player_WageValue and Finance_Player_Value share: trunc(powf(rating / stored rating, |age - stored age|) x stored).
int32_t scaled_stored(int32_t stored, int rating, int stored_rating, int age, int stored_age) {
  const float ratio = static_cast<float>(rating & 0xFF) / static_cast<float>(stored_rating & 0xFF);
  const float expo = static_cast<float>(cvtt(std::fabs(static_cast<float>((age & 0xFF) - (stored_age & 0xFF)))));
  const float f = (expo == 0.0f || ratio == 1.0f) ? 1.0f : std::pow(ratio, expo);
  return cvtt(f * static_cast<float>(stored));
}

// Finance_PositionValueAdj (0x14298A450), by registered position.
constexpr float kPositionAdj[13] = {-0.6f, 0.0f, 0.0f, 0.0f, 0.1f, 0.1f, 0.1f, 0.1f, 0.1f, 0.15f, 0.15f, 0.15f, 0.15f};


// Finance_Player_BaseValue (0x141566AD0).
int32_t base_value(int r) {
  if (r < 66) return r * 50;
  if (r < 76) return r * 9675 - 625625;
  if (r < 86) return r * 26000 - 1850000;
  return r * 81850 - 6597250;
}

// Finance_Player_ValueFactor (0x141567300): the sum in the game's order, clamped to [0.1, 100].
float value_factor(const ValueInput& in) {
  const float fame = (static_cast<float>(in.fame & 0xFFF) - 1000.0f) / 10000.0f;
  float rank = 0.0f, tier = 0.0f;
  if (in.team_valid) {
    rank = (static_cast<float>(in.rank_byte) - 5.0f) / 20.0f;
    if (in.tier != 0) tier = (5.0f - static_cast<float>(in.tier)) / 20.0f;
  }
  const float cls = (static_cast<float>(std::min(in.cls, 7)) - 3.0f) / 15.0f;
  const int pos = in.position >= 0 && in.position < 13 ? in.position : 0;
  float s = kPositionAdj[pos];
  s = s + 1.0f;
  s = s + fame;
  s = s + rank;
  s = s + tier;
  s = s + cls;
  s = s + in.star_terms;
  s = s + static_cast<float>(in.value_bonus & 0xFF) / 500.0f;
  if (s > 100.0f) return 100.0f;
  return std::max(0.1f, s);
}

int32_t clamp_value(int32_t v) { return v > 99999900 ? 99999900 : std::max(1, v); }

}  // namespace

int32_t finance_player_wage(const StoredWage& s, const WageInput& in) {
  if (s.wage <= 0) return player_value(in);
  if (s.stored_age == 0 || s.stored_rating == 0) return s.wage;
  return std::clamp(scaled_stored(s.wage, in.rating, s.stored_rating, s.age, s.stored_age), 0, 99999900);
}

int32_t finance_player_value(const ValueInput& in) {
  if (in.stored_value > 0) {
    if (in.stored_age == 0 || in.stored_rating == 0) return in.stored_value;
    const int32_t v = scaled_stored(in.stored_value, in.rating, in.stored_rating, in.age, in.stored_age);
    if (v > 100) return clamp_value(v);
  }
  const int32_t base = base_value(in.rating & 0xFF);
  if ((in.age & 0xFF) == 0) return base;
  float a = 27.0f / static_cast<float>(in.age & 0xFF);
  const float factor = value_factor(in);
  a = a * a;
  a = a * static_cast<float>(base);
  return clamp_value(cvtt(factor * a));
}

int32_t record_value(const World& w, const pes::team::RatingTables& rt, uint32_t idx) {
  const Player& pl = w.players[idx];
  std::array<int32_t, pes::team::kGetters> g;
  std::copy_n(w.dev[idx].f.begin(), g.size(), g.begin());
  ValueInput v;
  v.rating = pes::team::position_rating(g, rt, 0xD, 2) & 0xFF;
  v.age = pl.age & 0xFF;
  v.position = w.dev[idx].f[0];
  v.fame = pl.f13c;
  v.cls = w.dev[idx].f[0x30];
  v.value_bonus = pl.f149;
  if (const Team* tm = w.team_of(on_loan(pl) ? pl.loan_owner : pl.team0)) {
    v.team_valid = true;
    const auto rb = w.club_rank_byte.find(tm->handle);
    v.rank_byte = rb == w.club_rank_byte.end() ? 0 : rb->second;
    v.tier = tm->tier;
  }
  v.stored_value = int32_t(pl.stored_value);
  v.stored_age = pl.stored_age;
  v.stored_rating = pl.stored_rating;
  // Finance_Player_StarTerms (0x141568D00). shortcut: without the players of the year (EditData +0x1824478).
  if (const int state = w.dev[idx].state; v.cls >= 5 && state != 1 && state != 3) v.star_terms = float(best_player_terms(w, idx)) / 100.0f;
  return finance_player_value(v);
}

}  // namespace pes::ml
