#include "competition/knockout_draw.h"

#include <utility>

namespace pes::competition {

namespace {
constexpr uint32_t kNone = 0xFFFFFFFFu;
constexpr uint16_t kNo = 0xFFFF;

struct Entry {
  KnockoutTeam t;
  uint32_t n = 0;  // conflict count
};

bool conflict(const KnockoutTeam& x, const KnockoutTeam& y) {
  if (x.group != kNone && y.group != kNone && x.group == y.group) return true;
  if ((x.league == kNo && x.country == kNo) || (y.league == kNo && y.country == kNo)) return false;
  return x.league != kNo ? x.league == y.league : x.country == y.country;
}

void count_sort(std::vector<Entry>& a, const std::vector<Entry>& b) {
  for (auto& x : a) {
    x.n = 0;
    for (const auto& y : b) x.n += conflict(x.t, y.t);
  }
  for (size_t i = 0; i < a.size(); ++i)
    for (size_t j = i + 1; j < a.size(); ++j)
      if (a[i].n > a[j].n) std::swap(a[i], a[j]);
}

void erase_handle(std::vector<Entry>& v, uint32_t h) {  // order-preserving, first match
  for (size_t i = 0; i < v.size(); ++i)
    if (v[i].t.handle == h) { v.erase(v.begin() + long(i)); return; }
}
}  // namespace

std::optional<std::vector<uint32_t>> pair_knockout(std::vector<KnockoutTeam> a_in, std::vector<KnockoutTeam> b_in) {
  if (a_in.size() != b_in.size()) return std::nullopt;
  const KnockoutTeam blank{kNone, kNone, kNo, kNo};
  std::vector<Entry> a, b;
  for (const auto& t : a_in) a.push_back({t});
  for (const auto& t : b_in) b.push_back({t});
  const std::vector<KnockoutTeam> c = a_in;
  std::vector<KnockoutTeam> d(c.size(), blank);
  for (size_t round = 0; round < c.size(); ++round) {
    count_sort(a, b);
    count_sort(b, a);
    const KnockoutTeam bt = b.back().t;
    uint32_t h = kNone;
    for (size_t k = a.size(); k-- > 0;)
      if (!conflict(bt, a[k].t)) {
        h = a[k].t.handle;
        a[k] = a.back();
        a.pop_back();
        break;
      }
    // Re-pair: take a paired winner c[p] that fits, and move its opponent to an unpaired winner c[r] it fits.
    for (size_t p = 0; h == kNone && p < c.size(); ++p) {
      if (c[p].handle == kNone || conflict(bt, c[p])) continue;
      for (size_t r = 0; r < c.size(); ++r) {
        if (r == p || d[r].handle != kNone || conflict(d[p], c[r])) continue;
        d[r] = d[p];
        d[p] = blank;
        erase_handle(a, c[r].handle);
        h = c[p].handle;
        break;
      }
    }
    // Forced: the first unpaired winner.
    for (size_t r = 0; h == kNone && r < d.size(); ++r)
      if (d[r].handle == kNone) {
        h = c[r].handle;
        erase_handle(a, h);
      }
    size_t p = 0;
    while (p < c.size() && c[p].handle != h) ++p;
    if (p == c.size()) continue;  // the game skips the round when the handle is not in c
    if (d[p].handle != kNone) return std::nullopt;
    d[p] = bt;
    b.pop_back();
  }
  std::vector<uint32_t> out;
  for (size_t i = 0; i < c.size(); ++i) {
    out.push_back(c[i].handle);
    out.push_back(d[i].handle);
  }
  return out;
}

void knockout_lists(const std::vector<KnockoutTeam>& in, unsigned groups, std::vector<KnockoutTeam>& a,
                    std::vector<KnockoutTeam>& b) {
  a.clear();
  b.clear();
  unsigned extra = 0;
  for (size_t i = 0; i < in.size(); ++i) {
    KnockoutTeam t = in[i];
    if (i < size_t(groups) * 2) {
      t.group = uint32_t(i / 2);
      (i % 2 ? a : b).push_back(t);
    } else {
      t.group = kNone;
      (extra++ < 4 ? a : b).push_back(t);
    }
  }
}

}  // namespace pes::competition
