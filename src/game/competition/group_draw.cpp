#include "competition/group_draw.h"

#include <algorithm>
#include <array>
#include <utility>

namespace pes::competition {
namespace {

struct Key { int32_t country = -1, league = -1; };

struct Entry {
  uint32_t handle = kInvalidTeamHandle;
  int pot = 4;
  int half = 2;
  Key key;
};

using Group = std::array<Entry, 4>;

bool same_assoc(const Key& a, const Key& b) {  // setup grouping and the placement conflict check
  if (a.country == -1 && a.league == -1) return false;
  if (b.country == -1 && b.league == -1) return false;
  return a.league == -1 ? a.country == b.country : a.league == b.league;
}

struct Assoc {
  Key key;
  std::vector<Entry> ents;
};

struct Failure {};  // quota failure

class Drawer {
 public:
  Drawer(std::vector<GroupDrawTeam> teams, unsigned groups, std::span<const uint32_t> priority, Xorshift128& rng)
      : rng_(rng) {
    for (size_t i = 0; i < teams.size(); ++i)  // Competition_TeamList_SortByClubRank: exchange sort, strict <
      for (size_t j = i + 1; j < teams.size(); ++j)
        if (teams[j].rank < teams[i].rank) std::swap(teams[i], teams[j]);
    if (!priority.empty()) {
      std::vector<GroupDrawTeam> pri, rest;
      for (uint32_t h : priority)
        for (auto& t : teams)
          if (t.handle == h) { pri.push_back(t); break; }
      for (auto& t : teams) {
        bool is_pri = std::any_of(pri.begin(), pri.end(), [&](auto& p) { return p.handle == t.handle; });
        if (!is_pri) rest.push_back(t);
      }
      pri.insert(pri.end(), rest.begin(), rest.end());
      teams = std::move(pri);
    }
    for (size_t i = 0; i < teams.size(); ++i) {
      Entry e{teams[i].handle, int(i / groups), 2, {teams[i].country, teams[i].league}};
      auto it = std::find_if(assoc_.begin(), assoc_.end(), [&](Assoc& a) { return same_assoc(a.key, e.key); });
      if (it != assoc_.end()) it->ents.push_back(e);
      else assoc_.push_back({e.key, {e}});
    }
    for (size_t i = 0; i < assoc_.size(); ++i)  // by size desc; equal sizes swap when Percent99 % 3 == 0
      for (size_t j = i + 1; j < assoc_.size(); ++j)
        if (assoc_[i].ents.size() < assoc_[j].ents.size() ||
            (assoc_[i].ents.size() == assoc_[j].ents.size() && pct() % 3 == 0))
          std::swap(assoc_[i], assoc_[j]);
    for (auto& h : half_) h.assign(groups / 2, Group{});
  }

  std::vector<uint32_t> run() {  // SplitHalves + PlaceAll + Write
    for (auto& a : assoc_) {
      split(a.ents);
      for (auto& e : a.ents) place(e);
    }
    std::vector<uint32_t> out;
    for (int h = 0; h < 2; ++h) {
      std::vector<size_t> idx(half_[h].size());
      for (size_t i = 0; i < idx.size(); ++i) idx[i] = i;
      while (!idx.empty()) {
        size_t k = pct() % 100 % idx.size();
        size_t g = idx[k];
        idx[k] = idx.back();
        idx.pop_back();
        for (auto& s : half_[h][g]) out.push_back(s.handle);
      }
    }
    return out;
  }

 private:
  Xorshift128& rng_;
  std::vector<Assoc> assoc_;
  std::array<std::vector<Group>, 2> half_;

  uint32_t pct() { return rng_.below(99); }  // Random_Percent99

  bool conflict(const Entry& e, int h, size_t g) const {
    if (g >= half_[h].size()) return false;
    for (int s = 0; s < 4; ++s)
      if (s != e.pot && same_assoc(half_[h][g][s].key, e.key)) return true;
    return false;
  }

  int free_at(int h, int pot) const {
    int n = 0;
    for (auto& g : half_[h]) n += g[pot].handle == kInvalidTeamHandle;
    return n;
  }

  int c10(int pot) const {  // FUN_141599c10 (odd member rule)
    int c[2] = {0, 0};
    for (int h = 0; h < 2; ++h)
      for (auto& g : half_[h]) {
        if (pot != 4 && g[pot].handle == kInvalidTeamHandle) ++c[h];
        for (auto& s : g) c[h] += s.handle == kInvalidTeamHandle;
      }
    return c[0] <= c[1] ? 2 - (c[0] < c[1]) : 0;
  }

  void split(std::vector<Entry>& ents) {  // FUN_14159a0d0
    struct Tr { Entry e; int a, b; };
    std::vector<Tr> tr;
    for (auto& e : ents) tr.push_back({e, free_at(0, e.pot), free_at(1, e.pot)});
    for (size_t i = 0; i < tr.size(); ++i) {
      int mi = std::min(tr[i].a, tr[i].b);  // computed once per i, not refreshed after swaps (as in the binary)
      for (size_t j = i + 1; j < tr.size(); ++j) {
        int mj = std::min(tr[j].a, tr[j].b);
        if (mj < mi || (mj == mi && pct() % 3 == 0)) std::swap(tr[i], tr[j]);
      }
    }
    size_t n = ents.size();
    size_t q0 = n / 2, q1 = n / 2;
    if (n & 1) {
      if (c10(n == 1 ? ents[0].pot : 4) == 1) ++q1;
      else ++q0;
    }
    size_t c0 = 0, c1 = 0;
    for (auto& t : tr) {
      int side;
      if (c0 < q0) side = c1 < q1 ? (t.a <= t.b ? 1 : 0) : 0;
      else {
        if (c1 >= q1) throw Failure{};
        side = 1;
      }
      t.e.half = side;
      (side == 0 ? c0 : c1)++;
    }
    for (size_t i = 0; i < n; ++i) ents[i] = tr[i].e;
  }

  std::vector<Entry>& members_of(const Entry& e) {  // FUN_141599e70
    for (auto& a : assoc_)
      if (same_assoc(a.key, e.key)) return a.ents;
    throw Failure{};  // Python: StopIteration, unreachable for grouped entries
  }

  bool placed(uint32_t h) const {
    for (auto& hh : half_) for (auto& g : hh) for (auto& s : g) if (s.handle == h) return true;
    return false;
  }

  bool swap_half(Entry& e) {  // FUN_141598980: take the half of the first unplaced teammate in the other half
    for (auto& u : members_of(e)) {
      if (placed(u.handle) || u.half == e.half) continue;
      e.half = u.half;  // only the placed copy carries e's new half
      for (auto& g : half_[e.half])
        if (g[e.pot].handle == kInvalidTeamHandle) { g[e.pot] = e; return true; }  // no association check
      e.half = 1 - e.half;
      return false;
    }
    return false;
  }

  bool can_move(const Entry& x) {  // FUN_1415988b0
    if (x.handle == kInvalidTeamHandle) return true;
    int n[2] = {0, 0};
    for (auto& u : members_of(x)) for (int h = 0; h < 2; ++h) n[h] += u.half == h;
    return (x.half == 0 && n[1] <= n[0]) || (x.half == 1 && n[0] <= n[1]);
  }

  bool bump(const Entry& e) {  // FUN_141599430
    int h = e.half, o = 1 - e.half, pot = e.pot;
    auto& own = half_[h];
    auto& oth = half_[o];
    for (size_t gi = 0; gi < own.size(); ++gi) {
      if (conflict(e, h, gi)) continue;
      Entry x = own[gi][pot];
      bool done = x.handle == kInvalidTeamHandle;
      if (!done)
        for (size_t k = 0; k < own.size(); ++k)
          if (own[k][pot].handle == kInvalidTeamHandle && !conflict(x, h, k)) {
            own[k][pot] = x;
            done = true;
            break;
          }
      if (!done && (x.handle == kInvalidTeamHandle || can_move(x)))
        for (size_t k = 0; k < oth.size(); ++k)
          if (oth[k][pot].handle == kInvalidTeamHandle && !conflict(x, o, k)) {
            x.half = o;  // only the slot copy changes half
            oth[k][pot] = x;
            done = true;
            break;
          }
      if (done) {
        own[gi][pot] = e;
        return true;
      }
    }
    return false;
  }

  bool change_halves(Entry& e) {  // 0x141598FC0: into the other half, whose club of that pot comes over into a free group here
    if (!can_move(e)) return false;
    const int h = e.half, o = 1 - h;
    for (size_t g = 0; g < half_[o].size(); ++g) {
      if (conflict(e, o, g)) continue;
      Entry& x = half_[o][g][e.pot];
      if (x.handle != kInvalidTeamHandle) {
        if (!can_move(x)) return false;
        size_t k = 0;
        while (k < half_[h].size() && (half_[h][k][e.pot].handle != kInvalidTeamHandle || conflict(x, h, k))) ++k;
        if (k == half_[h].size()) continue;
        x.half = h;
        half_[h][k][e.pot] = x;
      }
      e.half = o;
      x = e;
      return true;
    }
    return false;
  }

  bool anywhere(Entry& e, int h) {  // 0x141599F10: the first free place of its pot, whoever is in the group
    for (auto& g : half_[h])
      if (g[e.pot].handle == kInvalidTeamHandle) {
        e.half = h;
        g[e.pot] = e;
        return true;
      }
    return false;
  }

  void place(Entry& e) {  // FUN_14159af70 inner body
    int h = e.half, o = 1 - e.half, pot = e.pot;
    for (size_t g = 0; g < half_[h].size(); ++g)
      if (half_[h][g][pot].handle == kInvalidTeamHandle && !conflict(e, h, g)) { half_[h][g][pot] = e; return; }
    for (size_t g = 0; g < half_[o].size(); ++g)
      if (half_[o][g][pot].handle == kInvalidTeamHandle && !conflict(e, o, g) && swap_half(e)) return;
    if (!bump(e) && !change_halves(e) && !anywhere(e, h)) anywhere(e, o);
  }
};

}  // namespace

std::optional<std::vector<uint32_t>> draw_groups(std::vector<GroupDrawTeam> teams, unsigned groups,
                                                 std::span<const uint32_t> priority, Xorshift128& rng) {
  if (groups < 2 || groups % 2 != 0 || teams.size() != size_t(groups) * 4) return std::nullopt;
  try {
    return Drawer(std::move(teams), groups, priority, rng).run();
  } catch (const Failure&) {
    return std::nullopt;
  }
}

int country_index(int32_t nation) {
  static constexpr struct { int32_t code; int index; } kTable[] = {
      {0xCC, 2}, {0xEC, 4}, {0xD7, 5}, {0xE4, 6}, {0xD0, 3}, {0xE0, 7}, {0xC5, 8}, {0xE6, 9}, {0xEE, 10},
      {0xBE, 0x1B}, {0xE8, 0xF}, {0xE2, 0xE}, {0xCB, 0xC}, {0xE3, 0xB}, {0xED, 0xD}, {0x92, 0x10}, {0x90, 0x11},
      {0x93, 0x12}, {0x7C, 0x14}, {0x94, 0x13}, {7, 0x15}, {0x24, 0x1C}, {-2, 0x16}, {-3, 0x17}, {-4, 0x18}};
  for (const auto& e : kTable)
    if (e.code == nation) return e.index;
  return -1;
}

std::vector<uint32_t> pot1_priority(uint32_t holder, std::span<const GroupDrawTeam> entrants, unsigned groups,
                                    std::span<const uint32_t> cup_champions) {
  std::vector<uint32_t> pot;
  auto listed = [&](uint32_t h) { return std::find(pot.begin(), pot.end(), h) != pot.end(); };
  auto entrant = [&](uint32_t h) {
    return std::any_of(entrants.begin(), entrants.end(), [&](const GroupDrawTeam& e) { return e.handle == h; });
  };
  if (entrant(holder)) pot.push_back(holder);
  size_t i = 0;
  for (int32_t nation : kChampionCountryOrder) {
    if (pot.size() >= groups) break;
    const uint32_t champ = i < cup_champions.size() ? cup_champions[i] : kInvalidTeamHandle;
    ++i;
    if (champ != kInvalidTeamHandle) {
      if (entrant(champ) && !listed(champ)) pot.push_back(champ);
      continue;
    }
    const GroupDrawTeam* best = nullptr;
    for (const auto& e : entrants)
      if (e.nation == nation && (!best || e.rank < best->rank)) best = &e;
    if (best && !listed(best->handle)) pot.push_back(best->handle);
  }
  return pot;
}

}  // namespace pes::competition
