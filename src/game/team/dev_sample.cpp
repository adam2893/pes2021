#include "team/dev_sample.h"

#include <algorithm>

namespace pes::team {

namespace {
int c8(int x) { x &= 0xFF; return x > 127 ? x - 256 : x; }

}  // namespace

std::array<int, 8> category_scores(const DevSamplePlayer& p, const DevTables& t) {
  const int pos = p.f[0];
  const int pg = pos == 0 ? 4 : pos <= 3 ? 3 : pos <= 8 ? 2 : pos <= 12 ? 1 : 0;
  const int mask = pg == 4 ? 8 : pg == 3 ? 4 : pg == 2 ? 2 : pg == 1 ? 1 : 0;
  struct Coll { size_t e; float s; };
  std::vector<Coll> coll;
  float total = 0.0f;
  for (size_t e = 0; e < t.entries.size(); ++e) {
    const auto& en = t.entries[e];
    if (pg && !(en[6] & mask)) continue;
    const int v = p.f[size_t(t.ability_ids[size_t(en[0])]) % kDevFields] & 0xFF;
    const float hi = en[1] == 1 ? 2.0f : en[1] == 2 ? 7.0f : en[1] == 3 ? 3.0f : 99.0f;
    const float lo = (en[1] >= 1 && en[1] <= 3) ? 0.0f : 40.0f;
    const float s = (100.0f / (hi - lo)) * (float(v) - lo);
    total = total + s;
    coll.push_back({e, s});
  }
  std::array<int, 8> acc{};
  if (!coll.empty()) {
    const float mean = total / float(coll.size());
    for (const Coll& c : coll) {
      if (!(mean < c.s || 75.0f <= c.s)) continue;
      const int w[4] = {8, 7, 6, 5};
      for (int j = 0; j < 4; ++j) {
        const int cat = t.entries[c.e][size_t(2 + j)];
        if (cat >= 8) continue;
        float fac = 1.0f;
        for (const auto& r : t.rows) if (r.cat == cat && pg < 5) { fac = r.factor[size_t(pg)]; break; }
        const double x = double(float(w[j]) * fac);
        const int xi = x >= 0 ? int(x + 0.5) : int(x - 0.5);
        acc[size_t(cat)] = std::min(127, c8(xi) + acc[size_t(cat)]);
      }
    }
  }
  const int age = std::min(41, std::max(16, int(p.f[0x2D])));
  for (int cat : {1, 2, 5, 7}) acc[size_t(cat)] = std::min(127, acc[size_t(cat)] - c8(age - 16) + 35);
  for (int cat : {0, 3, 4, 6}) acc[size_t(cat)] = std::min(127, acc[size_t(cat)] - c8(41 - age) + 35);
  for (const auto& sk : t.skills) {
    if (p.f[size_t(t.skill_ids[size_t(sk[0])]) % kDevFields] != 1) continue;
    if (sk[1] < 8) acc[size_t(sk[1])] = std::min(127, acc[size_t(sk[1])] + c8(sk[2]));
    if (sk[3] < 8) acc[size_t(sk[3])] = std::min(127, acc[size_t(sk[3])] + c8(sk[4]));
  }
  for (int& a : acc) a = c8(a);
  return acc;
}

std::array<int, 4> dev_record(const DevSamplePlayer& p, const DevTables& t) {
  const auto s = category_scores(p, t);
  std::array<int, 4> out{};
  for (size_t u = 0; u < 4; ++u) {
    const size_t a = size_t(t.pairs[2 * u]), b = size_t(t.pairs[2 * u + 1]);
    size_t k;
    if (s[a] > s[b]) k = a;
    else if (s[b] > s[a]) k = b;
    else k = p.f[0x30] > 4 ? b : a;
    out[u] = std::max(-100, std::min(100, k == a ? -s[k] : s[k]));
  }
  return out;
}

std::vector<DevStep> daily_dev_sample(std::span<const DevSamplePlayer> players, const DevTables& t,
                                      const RatingTables& rt, competition::Xorshift128& rng) {
  std::vector<DevStep> out;
  const size_t k = players.size() / 500;
  if (k == 0) return out;
  const size_t r = rng.below(uint32_t(k));
  for (size_t i = r; i < players.size(); i += k) {
    const DevSamplePlayer& p = players[i];
    if (!p.present || p.user_club || p.state == 3 || p.state == 5) continue;
    const int cat = p.phase >= 0 && p.phase < 23 ? t.phase_category[size_t(p.phase)] : 0;
    if (cat == 3) {
      if (rng.below(4) < 1) continue;
    } else if (cat == 5) {
      if (p.bucket >= 2) continue;
      if (rng.below(3) < 2) continue;
    } else if (cat == 6 || cat == 7) {
      continue;
    }
    std::array<int32_t, kGetters> g;
    std::copy_n(p.f.begin(), kGetters, g.begin());
    const int rating = std::min(100, rating_at_code(g, rt, position_code(g[0])));
    const bool hit = int(rng.below(100)) >= rating && p.progress < 0xFC;
    DevStep s;
    s.index = i;
    s.stepped = hit;
    s.progress = hit ? std::min(0xFF, p.progress + 3) : p.progress;
    if (hit) s.record = dev_record(p, t);
    out.push_back(s);
  }
  return out;
}

}  // namespace pes::team
