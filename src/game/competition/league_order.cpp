#include "competition/league_order.h"
#include <utility>

#include <algorithm>

namespace pes::competition {

namespace {
bool contains(const std::vector<uint32_t>& v, uint32_t h) { return std::find(v.begin(), v.end(), h) != v.end(); }
}  // namespace

uint32_t Xorshift128::below(uint32_t n) {
  if (trace) trace->push_back(n);
  uint32_t t = s[0] ^ (s[0] << 11);
  s[0] = s[1];
  s[1] = s[2];
  s[2] = s[3];
  s[3] = s[3] ^ (s[3] >> 19) ^ t ^ (t >> 8);
  return n == 0 ? 0 : s[3] % n;
}

void shuffle_teams(std::vector<uint32_t>& teams, Xorshift128& rng) {
  std::vector<uint32_t> pool = teams, out;
  while (!pool.empty()) {
    uint32_t n = static_cast<uint32_t>(pool.size());
    uint32_t k = rng.below(n) % n;
    out.push_back(pool[k]);
    pool[k] = pool.back();
    pool.pop_back();
  }
  teams = out;
}

void shuffle_msvc(std::vector<uint32_t>& a, Xorshift128& rng) {
  for (size_t k = 1; k < a.size(); ++k) {
    const uint32_t i = uint32_t(k + 1);
    uint32_t r;
    do r = rng.next();
    while (0xFFFFFFFFu / i <= r / i && 0xFFFFFFFFu % i != i - 1);
    std::swap(a[k], a[r % i]);
  }
}

std::vector<uint32_t> draw_reg69_pool(std::vector<uint32_t> pool, uint32_t user, size_t n, Xorshift128& rng,
                                      const std::function<bool(uint32_t)>& eligible, const std::vector<uint32_t>* records) {
  std::vector<uint32_t> out;
  for (size_t i = 0; i < pool.size(); ++i)
    if (pool[i] >> 14 == user >> 14) {
      out.push_back(user);
      pool[i] = pool.back();
      pool.pop_back();
      break;
    }
  shuffle_teams(pool, rng);
  for (size_t i = 0; i < pool.size() && out.size() < n; ++i) {
    if (!records) {
      if (!contains(out, pool[i]) && (!eligible || eligible(pool[i]))) out.push_back(pool[i]);
      continue;
    }
    for (uint32_t r : *records)
      if (r >> 14 == pool[i] >> 14 && (!eligible || eligible(r)) && !contains(out, r)) { out.push_back(r); break; }
  }
  shuffle_teams(out, rng);
  return out;
}

bool fill_short_list(std::vector<uint32_t>& out, size_t n, const std::vector<uint32_t>& candidates,
                     const std::function<uint32_t(uint32_t)>& value) {
  std::vector<uint32_t> l;
  for (uint32_t h : candidates)
    if (!contains(l, h)) l.push_back(h);
  for (size_t i = 0; i < l.size(); ++i)
    for (size_t j = i + 1; j < l.size(); ++j)
      if (value(l[i]) < value(l[j])) std::swap(l[i], l[j]);
  while (out.size() < n && !l.empty()) {
    if (!contains(out, l.back())) out.push_back(l.back());
    l.pop_back();
  }
  return out.size() == n;
}

std::vector<uint32_t> deal_by_association(std::vector<uint32_t> teams, unsigned groups,
                                          const std::function<int32_t(uint32_t)>& association, Xorshift128& rng) {
  shuffle_msvc(teams, rng);
  std::vector<int32_t> keys;
  std::vector<std::vector<uint32_t>> buckets;
  for (uint32_t t : teams) {
    const int32_t k = association(t);
    const auto it = std::find(keys.begin(), keys.end(), k);
    if (it == keys.end()) { keys.push_back(k); buckets.push_back({t}); }
    else buckets[size_t(it - keys.begin())].push_back(t);
  }
  std::vector<std::vector<uint32_t>> g(groups);
  size_t i = 0;
  for (const auto& b : buckets)
    for (uint32_t t : b) g[i++ % groups].push_back(t);
  std::vector<uint32_t> out;
  for (const auto& x : g) out.insert(out.end(), x.begin(), x.end());
  return out;
}

void store_reg69_groups(const std::vector<uint32_t>& dealt, std::vector<uint32_t>& reg105, std::vector<uint32_t>& reg107) {
  const size_t h = dealt.size() / 2;
  reg107.assign(dealt.rend() - h, dealt.rend());
  reg105.assign(dealt.rbegin(), dealt.rbegin() + (dealt.size() - h));
}

void sort_by_key_desc(std::vector<uint32_t>& teams, const std::function<uint8_t(uint32_t)>& key) {
  std::vector<uint8_t> k;
  for (uint32_t t : teams) k.push_back(key(t));
  for (size_t i = 0; i < teams.size(); ++i)
    for (size_t j = i + 1; j < teams.size(); ++j)
      if (k[i] < k[j]) {
        std::swap(teams[i], teams[j]);
        std::swap(k[i], k[j]);
      }
}

bool draw_pots(std::vector<uint32_t>& teams, std::span<const int32_t> slot_table, Xorshift128& rng) {
  const size_t n = teams.size();
  if (slot_table.size() != n) return false;
  for (int32_t v : slot_table)
    if (v < 1 || size_t(v) > n) return false;
  std::vector<uint32_t> cat;
  for (size_t i = 0; i < n; i += 4) {
    std::vector<uint32_t> pot(teams.begin() + i, teams.begin() + std::min(i + 4, n));
    shuffle_teams(pot, rng);
    cat.insert(cat.end(), pot.begin(), pot.end());
  }
  for (size_t i = 0; i < n; ++i) teams[i] = cat[size_t(slot_table[i]) - 1];
  return true;
}

void order_user_league(std::vector<uint32_t>& teams, const LeagueOrderQueries& q, Xorshift128& rng) {
  uint32_t user = kInvalidTeamHandle;
  for (uint32_t t : teams)
    if (!q.is_cpu(t)) { user = t; break; }
  if (user == kInvalidTeamHandle) return;

  std::vector<uint32_t> related;
  for (uint32_t t : teams)
    if (t != user && q.related(user, t)) related.push_back(t);
  if (q.sort_related) q.sort_related(related);

  // Rival: first eligible related club (removed in order), else the last related club.
  uint32_t rival = kInvalidTeamHandle;
  for (size_t i = 0; i < related.size(); ++i)
    if (q.rival_eligible(user, related[i])) {
      rival = related[i];
      related.erase(related.begin() + i);
      break;
    }
  if (rival == kInvalidTeamHandle && !related.empty()) {
    rival = related.back();
    related.pop_back();
  }

  std::vector<uint32_t> pool;
  for (uint32_t t : teams)
    if (t != user && t != rival) pool.push_back(t);
  shuffle_teams(pool, rng);

  const uint32_t n = static_cast<uint32_t>(teams.size());
  uint32_t pos = rng.below(5) + (n + 1) / 2;
  if (pos >= 2) pos -= 2;

  std::vector<uint32_t> out;
  for (uint32_t step = 0; n != 1 && step + 1 < n; ++step) {
    const bool rival_slot = rival != kInvalidTeamHandle && out.size() + 1 == pos;
    if (rival_slot) { out.push_back(rival); continue; }
    size_t sel = pool.size();
    // Before the rival slot, prefer pool clubs that are not in the related list.
    if (rival != kInvalidTeamHandle && out.size() + 1 < pos)
      for (size_t i = 0; i < pool.size(); ++i)
        if (!contains(related, pool[i]) && !contains(out, pool[i])) { sel = i; break; }
    if (sel == pool.size())
      for (size_t i = 0; i < pool.size(); ++i)
        if (!contains(out, pool[i])) { sel = i; break; }
    if (sel == pool.size()) continue;
    out.push_back(pool[sel]);
    pool[sel] = pool.back();
    pool.pop_back();
  }
  if (out.size() + 1 == n) {
    out.insert(out.begin(), user);
    teams = out;
  }
}

}  // namespace pes::competition
