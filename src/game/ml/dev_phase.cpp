#include "ml/dev_phase.h"

#include <cstring>

namespace pes::ml {
namespace {

constexpr int kPhases = 23;

int row_i32(const pes::team::DevTables& t, int phase, size_t off) {
  int32_t v;
  std::memcpy(&v, t.phase_rows[size_t(phase)].data() + off, 4);
  return v;
}
uint8_t row_u8(const pes::team::DevTables& t, int phase, size_t off) { return t.phase_rows[size_t(phase)][off]; }
int category(const pes::team::DevTables& t, int phase) { return phase_category(t, phase); }
int pair_cat(const pes::team::DevTables& t, int phase, int j) { return phase_pair_category(t, phase, j); }
bool pair_flag(const pes::team::DevTables& t, int phase, int j) { return phase_pair_flag(t, phase, j); }
int threshold1(const pes::team::DevTables& t, int phase) { return phase_threshold(t, phase, 0); }
int threshold2(const pes::team::DevTables& t, int phase) { return phase_threshold(t, phase, 1); }

}  // namespace

int phase_category(const pes::team::DevTables& t, int phase) { return phase >= 0 && phase < kPhases ? row_i32(t, phase, 0) : 0; }
int phase_pair_category(const pes::team::DevTables& t, int phase, int j) { return row_i32(t, phase, 4 + 8 * size_t(j)); }
bool phase_pair_flag(const pes::team::DevTables& t, int phase, int j) { return row_u8(t, phase, 8 + 8 * size_t(j)) != 0; }
int phase_threshold(const pes::team::DevTables& t, int phase, int which) { return int8_t(row_u8(t, phase, which == 0 ? 0x24 : 0x25)); }
bool phase_bucket_flag(const pes::team::DevTables& t, int phase) { return phase >= 0 && phase < kPhases && row_u8(t, phase, 0x27) != 0; }

int category_score(const DevBytes& d, const pes::team::DevTables& t, int c) {
  for (int j = 0; j < 4; ++j) {
    if (t.pairs[size_t(2 * j)] == c) return int8_t(-d.pair[size_t(j)]);
    if (t.pairs[size_t(2 * j + 1)] == c) return d.pair[size_t(j)];
  }
  return 0;
}

void set_category_score(DevBytes& d, const pes::team::DevTables& t, int c, int8_t v) {
  for (size_t j = 0; j < 4; ++j) {
    int8_t x;
    if (t.pairs[2 * j] == c) x = int8_t(uint8_t(-uint8_t(v)));
    else if (t.pairs[2 * j + 1] == c) x = v;
    else continue;
    d.pair[j] = x < -100 ? int8_t(-100) : x > 100 ? int8_t(100) : x;
    return;
  }
}

void raise_category_capped(pes::team::DevSamplePlayer& p, const pes::team::DevTables& t, int c, int8_t v) {
  if (c >= 8) return;
  const auto cap = pes::team::category_scores(p, t);
  if (v < 0) {
    for (size_t j = 0; j < 4; ++j) {  // FUN_1414DB870: the first pair holding the category
      const int lo = t.pairs[2 * j], hi = t.pairs[2 * j + 1];
      if (lo != c && hi != c) continue;
      c = hi == c ? lo : hi;
      break;
    }
    v = int8_t(uint8_t(-uint8_t(v)));
  }
  DevBytes d{p.phase, p.pairs, uint8_t(p.progress)};
  const int16_t sum = int16_t(category_score(d, t, c) + v);
  const int16_t lim = int16_t(int8_t(cap[size_t(c)]));
  set_category_score(d, t, c, sum > lim ? int8_t(lim) : int8_t(uint8_t(sum)));
  p.pairs = d.pair;
}

std::array<bool, 2> phase_check(const DevBytes& d, const pes::team::DevTables& t, int ph) {
  if (ph >= kPhases) return {false, false};
  const int thr1 = threshold1(t, ph), thr2 = threshold2(t, ph);
  auto score = [&](int c) { return category_score(d, t, c); };
  switch (category(t, ph)) {
    case 1: return {true, true};
    case 2: case 4: {
      int n = 0;
      for (int j = 0; j < 4; ++j) {
        if (!pair_flag(t, ph, j)) continue;
        const int c = pair_cat(t, ph, j);
        if (c == 8) {  // either category of pair j
          if (score(t.pairs[size_t(2 * j)]) >= thr1 || score(t.pairs[size_t(2 * j + 1)]) >= thr1) ++n;
        } else if (score(c) >= thr1) {
          ++n;
        }
      }
      return {n == 4, category(t, ph) == 2 ? d.progress > 0x3F : d.progress > 0x9F};
    }
    case 3:
      for (int j = 0; j < 4; ++j)
        if (pair_flag(t, ph, j) && pair_cat(t, ph, j) < 8 && thr1 <= score(pair_cat(t, ph, j))) return {true, d.progress > 0x3F};
      return {false, d.progress > 0x3F};
    case 5:
      for (int j = 0; j < 4; ++j) {
        const int c = pair_cat(t, ph, j);
        if (!pair_flag(t, ph, j) || c >= 8 || thr1 > score(c)) continue;
        for (int k = 0; k < 4; ++k) {
          const int o = pair_cat(t, ph, k);
          if (o != c && o < 8 && thr2 <= score(o)) return {true, d.progress > 0x9F};
        }
        return {false, d.progress > 0x9F};
      }
      return {false, d.progress > 0x9F};
    case 6: {
      int eights = 0, found = 8;
      for (int j = 0; j < 4; ++j) {
        const int c = pair_cat(t, ph, j);
        if (c == 8) ++eights;
        if (pair_flag(t, ph, j) && thr1 <= score(c)) { found = c; break; }
      }
      if (eights == 4) return {true, d.progress == 0xFF};
      if (found < 8)
        for (int k = 0; k < 4; ++k) {
          const int o = pair_cat(t, ph, k);
          if (o != found && o < 8 && thr2 <= score(o)) return {true, d.progress == 0xFF};
        }
      return {false, d.progress == 0xFF};
    }
    case 7: return {true, d.progress == 0xFF};
    default: return {false, false};
  }
}

std::vector<int> phase_candidates(const DevBytes& d, const pes::team::DevTables& t) {
  const int cur = d.phase < kPhases ? d.phase : 0;
  std::vector<int> c;
  for (int ph = 1; ph < kPhases; ++ph)
    if (category(t, cur) <= category(t, ph)) {
      const auto ok = phase_check(d, t, ph);
      if (ok[0] && ok[1]) c.push_back(ph);
    }
  if (c.size() < 2) return c;
  int best = 8, top = 0;  // the record's best category (the first with the highest positive score)
  for (int k = 0; k < 8; ++k)
    if (const int s = category_score(d, t, k); s > top) { top = s; best = k; }
  auto sum = [&](int ph) {
    int s = 0;
    for (int j = 0; j < 4; ++j) if (pair_flag(t, ph, j)) s += category_score(d, t, pair_cat(t, ph, j));
    return s;
  };
  std::vector<int> out;
  for (int ph : c) {
    auto pos = out.begin();
    for (; pos != out.end(); ++pos) {
      if (row_u8(t, ph, 0x28) < row_u8(t, *pos, 0x28)) break;
      if (category(t, ph) != category(t, *pos)) continue;
      if (category(t, ph) == 3 && best < 8) {
        bool holds = false;
        for (int j = 0; j < 4; ++j) holds = holds || (pair_flag(t, ph, j) && pair_cat(t, ph, j) == best);
        if (holds) break;
      } else if (category(t, ph) == 5 && sum(*pos) < sum(ph)) {
        break;
      }
    }
    out.insert(pos, ph);
  }
  return out;
}

int next_phase(const DevBytes& d, const pes::team::DevTables& t) { return next_phase(d, t, nullptr); }

int next_phase(const DevBytes& d, const pes::team::DevTables& t, const std::function<bool(int)>& gate) {
  const int cur = d.phase < kPhases ? d.phase : 0;
  for (int ph : phase_candidates(d, t))
    if (ph != d.phase && uint32_t(row_i32(t, cur, 0x2C)) < uint32_t(row_i32(t, ph, 0x2C)) &&
        (row_u8(t, ph, 0x26) == 0 || (gate && gate(ph))))
      return ph;
  return 0;
}

int dev_bucket(const DevBytes& d, const pes::team::DevTables& t) {
  if (d.phase >= kPhases || row_u8(t, d.phase, 0x27) == 0) return 0;
  int lo, hi;
  switch (category(t, d.phase)) {
    case 1: lo = 0x20; hi = 0x30; break;
    case 3: lo = 0x60; hi = 0x80; break;
    case 5: lo = 0xC0; hi = 0xE0; break;
    default: return 0;
  }
  if (d.progress < lo) return 1;
  return d.progress < hi ? 2 : 3;
}

}  // namespace pes::ml
