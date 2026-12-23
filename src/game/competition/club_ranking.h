// Club ranking (Competition_Ranking_Build): per-club strength (Team_ComputeStrength) and the rank order
// (Competition_Ranking_AssignClubRanks). Pure logic on plain data: no game structs, no addresses.
// fidelity: exact on 555 clubs (rank27 capture) and, heap sort included, against the game's sort (src/tools/oracle/spec_msvc_sort.py).
// The ranking sort is MSVC STL std::sort (introsort); tie order depends on it, so msvc_sort ports it and the host's
// std::sort must not be used.
#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>
#include <vector>

namespace pes::competition {

// Strength = sum of the 11 largest values (value = player rating byte + min(field30, 7), computed by the caller).
// Fewer than 11 players: sum of what exists.
uint32_t club_strength(std::span<const uint8_t> player_values);

struct ClubStrength {
  uint32_t handle = 0;    // (id << 14) | index
  uint32_t strength = 0;
};

// clubs_in_record_order: team-record order, only clubs that take part. Returns handles, best club first (rank = position + 1).
std::vector<uint32_t> rank_clubs(std::vector<ClubStrength> clubs_in_record_order);

namespace detail {

template <class T, class Less>
struct MsvcSort {
  std::vector<T>& a;
  Less lt;
  using Idx = std::ptrdiff_t;

  void med3(Idx f, Idx m, Idx l) {
    if (lt(a[m], a[f])) std::swap(a[m], a[f]);
    if (lt(a[l], a[m])) {
      std::swap(a[l], a[m]);
      if (lt(a[m], a[f])) std::swap(a[m], a[f]);
    }
  }
  void guess_median(Idx f, Idx m, Idx l) {
    const Idx cnt = l - f;
    if (40 < cnt) {
      const Idx step = (cnt + 1) >> 3, two = step << 1;
      med3(f, f + step, f + two); med3(m - step, m, m + step); med3(l - two, l - step, l); med3(f + step, m, l - step);
    } else {
      med3(f, m, l);
    }
  }
  bool eq(Idx x, Idx y) { return !lt(a[x], a[y]) && !lt(a[y], a[x]); }
  std::pair<Idx, Idx> partition(Idx first, Idx last) {
    const Idx mid = first + ((last - first) >> 1);
    guess_median(first, mid, last - 1);
    Idx pf = mid, pl = mid + 1;
    while (first < pf && eq(pf - 1, pf)) --pf;
    while (pl < last && eq(pl, pf)) ++pl;
    Idx gf = pl, gl = pf;
    for (;;) {
      while (gf < last) {
        if (lt(a[pf], a[gf])) { ++gf; continue; }
        if (lt(a[gf], a[pf])) break;
        if (pl != gf) std::swap(a[pl], a[gf]);
        ++pl; ++gf;
      }
      while (first < gl) {
        if (lt(a[gl - 1], a[pf])) { --gl; continue; }
        if (lt(a[pf], a[gl - 1])) break;
        --pf;
        if (pf != gl - 1) std::swap(a[pf], a[gl - 1]);
        --gl;
      }
      if (gl == first && gf == last) return {pf, pl};
      if (gl == first) {
        if (pl != gf) std::swap(a[pf], a[pl]);
        ++pl;
        std::swap(a[pf], a[gf]);
        ++pf; ++gf;
      } else if (gf == last) {
        --gl; --pf;
        if (gl != pf) std::swap(a[gl], a[pf]);
        --pl;
        std::swap(a[pf], a[pl]);
      } else {
        --gl;
        std::swap(a[gf], a[gl]);
        ++gf;
      }
    }
  }
  void insertion(Idx first, Idx last) {
    for (Idx m = first + 1; m < last; ++m) {
      T v = std::move(a[m]);
      Idx h = m;
      if (lt(v, a[first])) {
        for (; h > first; --h) a[h] = std::move(a[h - 1]);
      } else {
        while (lt(v, a[h - 1])) { a[h] = std::move(a[h - 1]); --h; }
      }
      a[h] = std::move(v);
    }
  }
  // MSVC _Push_heap_by_index / _Pop_heap_hole_by_index; indices relative to first.
  void push_heap(Idx first, Idx hole, Idx top, T v) {
    while (top < hole) {
      const Idx idx = (hole - 1) >> 1;
      if (!lt(a[first + idx], v)) break;
      a[first + hole] = std::move(a[first + idx]);
      hole = idx;
    }
    a[first + hole] = std::move(v);
  }
  void pop_heap_hole(Idx first, Idx hole, Idx bottom, T v) {
    const Idx top = hole;
    Idx idx = hole;
    const Idx limit = (bottom - 1) >> 1;
    while (idx < limit) {
      idx = 2 * idx + 2;
      if (lt(a[first + idx], a[first + idx - 1])) --idx;
      a[first + hole] = std::move(a[first + idx]);
      hole = idx;
    }
    if (idx == limit && bottom % 2 == 0) {
      a[first + hole] = std::move(a[first + bottom - 1]);
      hole = bottom - 1;
    }
    push_heap(first, hole, top, std::move(v));
  }
  void heap_sort(Idx first, Idx last) {
    Idx n = last - first;
    for (Idx hole = n >> 1; hole > 0;) { --hole; pop_heap_hole(first, hole, n, std::move(a[first + hole])); }
    for (; n >= 2; --n) {
      T v = std::move(a[first + n - 1]);
      a[first + n - 1] = std::move(a[first]);
      pop_heap_hole(first, 0, n - 1, std::move(v));
    }
  }
  void sort(Idx first, Idx last, Idx ideal) {
    for (;;) {
      if (last - first <= 32) { insertion(first, last); return; }
      if (ideal <= 0) { heap_sort(first, last); return; }
      auto [pf, pl] = partition(first, last);
      ideal = (ideal >> 1) + (ideal >> 2);
      if (pf - first < last - pl) { sort(first, pf, ideal); first = pl; }
      else { sort(pl, last, ideal); last = pf; }
    }
  }
};

}  // namespace detail

// std::sort as MSVC's STL orders it (same results for equal elements). less(a, b) is a strict weak order.
template <class T, class Less>
void msvc_sort(std::vector<T>& v, Less less) {
  detail::MsvcSort<T, Less> s{v, less};
  s.sort(0, static_cast<std::ptrdiff_t>(v.size()), static_cast<std::ptrdiff_t>(v.size()));
}

}  // namespace pes::competition
