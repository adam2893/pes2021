#include "ml/player_event.h"

#include <algorithm>
#include <cstdlib>

namespace pes::ml {
namespace {
// The static type objects 0x1434C6530.. in array (= roll) order; two of them have id 6.
constexpr std::array<int, 21> kOrder = {21, 5, 1, 2, 6, 3, 4, 9, 10, 11, 12, 6, 14, 15, 16, 17, 18, 13, 19, 20, 8};
// Condition function of each array slot (vtable +0x10, read with the static array 0x1434C6530): 0x140F5FA90, ECD0, EBB0, EC00, ED20, EC20,
// EC90, EEE0, F000, F100, F240, ED60, F3F0, F4C0, F5B0, F7D0, F930, F300, F950, F9A0, EE20.
constexpr int month(uint32_t d) { return int(d >> 16 & 0xFF); }
constexpr int dayn(uint32_t d) { return int(d >> 24); }
constexpr int key(uint32_t d) { return month(d) * 32 + dayn(d); }

uint32_t add_day(uint32_t d) {  // FUN_140f66300 start + 1 day
  static constexpr int len[] = {0, 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  int m = month(d), dd = dayn(d) + 1;
  if (dd > len[m]) { dd = 1; m = m % 12 + 1; }
  return (d & 0xFFFF) | uint32_t(m) << 16 | uint32_t(dd) << 24;
}

int day_count(uint32_t d) {  // days since 1970-01-01 of a date word (civil calendar, y | m << 16 | d << 24)
  int y = int(d & 0xFFFF), m = month(d);
  y -= m <= 2;
  const int era = (y >= 0 ? y : y - 399) / 400, yoe = y - era * 400, doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + dayn(d) - 1;
  return era * 146097 + yoe * 365 + yoe / 4 - yoe / 100 + doy;  // offset to 1970 left out: only differences are used
}

// MSVC std::sort as the exe has it (0x140F61CE0 for 0x14-byte entries, 0x14457C820 for 0xC-byte ones; the 0xC-byte partition
// 0x140F60B60 and median 0x140F5FCC0 were read, the 0x14-byte ones are taken to be the same): insertion sort up to 32
// elements (stable), else median-guess partition. shortcut: the heap-sort fallback (ideal budget spent, unreachable for
// squads under 127) is a stable_sort here.
template <class T, class P> void insertion(T* f, T* l, P pred) {
  if (f == l) return;
  for (T* next = f + 1; next != l; ++next) {
    T val = *next;
    if (pred(val, *f)) { std::move_backward(f, next, next + 1); *f = val; continue; }
    T* h = next;
    while (pred(val, *(h - 1))) { *h = *(h - 1); --h; }
    *h = val;
  }
}
template <class T, class P> void med3(T* a, T* b, T* c, P pred) {
  if (pred(*b, *a)) std::iter_swap(a, b);
  if (pred(*c, *b)) { std::iter_swap(b, c); if (pred(*b, *a)) std::iter_swap(a, b); }
}
template <class T, class P> std::pair<T*, T*> partition_guess(T* first, T* last, P pred) {
  T* mid = first + (last - first) / 2;
  if (const long n = long(last - 1 - first); n > 40) {
    const long step = (n + 1) / 8;
    med3(first, first + step, first + 2 * step, pred);
    med3(mid - step, mid, mid + step, pred);
    med3(last - 1 - 2 * step, last - 1 - step, last - 1, pred);
    med3(first + step, mid, last - 1 - step, pred);
  } else med3(first, mid, last - 1, pred);
  T *pf = mid, *pl = mid + 1;
  while (first < pf && !pred(*(pf - 1), *pf) && !pred(*pf, *(pf - 1))) --pf;
  while (pl < last && !pred(*pl, *pf) && !pred(*pf, *pl)) ++pl;
  T *gf = pl, *gl = pf;
  for (;;) {
    for (; gf < last; ++gf) {
      if (pred(*pf, *gf)) continue;
      if (pred(*gf, *pf)) break;
      std::iter_swap(pl, gf); ++pl;
    }
    for (; first < gl; --gl) {
      if (pred(*(gl - 1), *pf)) continue;
      if (pred(*pf, *(gl - 1))) break;
      --pf; std::iter_swap(pf, gl - 1);
    }
    if (gl == first && gf == last) return {pf, pl};
    if (gl == first) { if (pl != gf) std::iter_swap(pf, pl); ++pl; std::iter_swap(pf, gf); ++pf; ++gf; }
    else if (gf == last) { --gl; --pf; if (gl != pf) std::iter_swap(gl, pf); std::iter_swap(pf, --pl); }
    else { --gl; std::iter_swap(gf, gl); ++gf; }
  }
}
template <class T, class P> void msvc_sort(T* f, T* l, size_t ideal, P pred) {
  for (;;) {
    if (l - f <= 32) { insertion(f, l, pred); return; }
    if (!ideal) { std::stable_sort(f, l, pred); return; }
    const auto [a, b] = partition_guess(f, l, pred);
    ideal = ideal / 2 + ideal / 4;
    if (a - f < l - b) { msvc_sort(f, a, ideal, pred); f = b; }
    else { msvc_sort(b, l, ideal, pred); l = a; }
  }
}
}  // namespace

bool ManagerLists::member(int type, uint32_t p) const {
  auto in = [&](const std::vector<uint32_t>& v, size_t n) { return std::find(v.begin(), v.begin() + std::min(n, v.size()), p) != v.begin() + std::min(n, v.size()); };
  switch (type) {
    case 8: return in(top_rated, 3);
    case 9: return in(ranked, 5);
    case 13: return in(low, low.size());
    default: return false;
  }
}

// PlayerEvent_Manager_BuildLists (0x140F64D90) and TopRated (0x140F649C0). Per recorded user match and per squad slot,
// the slot's player is looked up in the 34 lineup entries (first hit); a hit with a counted rating adds 1 to the slot's
// counter and the rating to its sum. The slot keeps the player once found in any lineup.
ManagerLists build_manager_lists(const ManagerInput& in) {
  struct E { uint64_t ref = 0; uint32_t count = 0, sum = 0, avg = 0; };  // the game's 0x14-byte entry
  std::vector<E> list(in.squad_by_slot.size());
  for (const ManagerMatch& m : in.matches)
    for (size_t j = 0; j < list.size(); ++j) {
      const uint64_t ref = in.squad_by_slot[j];
      if (!ref) continue;
      for (const auto& s : m.lineup)
        if (s.ref == ref) {
          if (s.rating > 0) { ++list[j].count; list[j].sum += uint32_t(s.rating); }
          list[j].ref = ref;
          break;
        }
    }
  const size_t matches = in.matches.size();
  ManagerLists out;
  if (matches > 9)  // before the filter; null entries (count 0) are in the game's list too and match nobody
    for (const E& e : list) if (e.count < 6 && e.ref) out.low.push_back(uint32_t(e.ref & 0xFFFF));
  std::vector<E> kept;
  for (const E& e : list) if (matches < size_t(e.count) * 2) kept.push_back(e);
  for (E& e : kept) e.avg = e.sum / e.count;
  msvc_sort(kept.data(), kept.data() + kept.size(), kept.size(), [](const E& a, const E& b) { return a.avg > b.avg; });
  for (const E& e : kept) out.ranked.push_back(uint32_t(e.ref & 0xFFFF));
  auto rated = in.roster_rating;
  msvc_sort(rated.data(), rated.data() + rated.size(), rated.size(), [](const auto& a, const auto& b) { return a.second > b.second; });
  for (const auto& r : rated) out.top_rated.push_back(r.first);
  return out;
}

int date_days_between(uint32_t a, uint32_t b) {
  static constexpr int cum[] = {0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334};
  auto n = [](uint32_t d) { const int m = month(d); return int(d & 0xFFFF) * 365 + (m >= 1 && m <= 12 ? cum[m - 1] : 0) + dayn(d); };
  return std::abs(n(a) - n(b));
}

bool in_window(uint32_t s, uint32_t e, uint32_t t) {
  if (month(e) >= month(s)) return key(s) <= key(t) && key(t) <= key(e);
  return key(t) >= key(s) || key(t) <= key(e);
}

int age_curve_class(const PlayerEventTables& tb, int position, int age, int adj) {
  const int x = age - adj;
  const int idx = x <= 14 ? 0 : x >= 41 ? 25 : x - 15;
  for (size_t r = 0; r < tb.curves.size(); ++r) {
    if (tb.curve_pos[r] != position) continue;
    const auto& c = tb.curves[r];
    if (c[size_t(idx)] == 0) return 1;
    for (int j = 0; j < 26; ++j)
      if (c[size_t(j)] == 0) return idx < j ? 0 : 2;
    return 2;
  }
  return 0;
}

std::vector<PlayerEventPost> roll_player_events(const std::vector<PlayerEventCandidate>& cands, const PlayerEventTables& tb,
                                                const PlayerEventDay& day, const PlayerEventHooks& hooks,
                                                const std::function<uint32_t(uint32_t)>& below) {
  std::vector<PlayerEventPost> out;
  auto ev = [&](int id) { const auto it = day.event_date.find(id); return it == day.event_date.end() ? day.today : it->second; };
  auto mgr = [&](int type, uint32_t p) { return hooks.manager && hooks.manager(type, p); };
  PlayerEventState* st = hooks.state;
  auto erase = [&](uint32_t p) { st->pending.erase(std::remove_if(st->pending.begin(), st->pending.end(), [&](const PendingEvent& e) { return e.player == p; }), st->pending.end()); };
  if (st) {  // FUN_140f2d6f0 then FUN_140f30850
    if (day.yesterday_has_event_5_or_8) st->pending.clear();
    else
      st->pending.erase(std::remove_if(st->pending.begin(), st->pending.end(), [&](const PendingEvent& e) {
        return (hooks.in_scope && !hooks.in_scope(e.player)) || (e.matured && hooks.matured_gone && hooks.matured_gone(e.player));
      }), st->pending.end());
  }
  // The maturity step of a pending record (FUN_140f62a00); true = flagged.
  auto mature = [&](PendingEvent& e) {
    int days = day_count(day.today) - day_count(e.date);
    if (day.today_has_event_5_or_8) {
      if (day.event_month < 3) return;
      days += 12 - day.event_month;
    }
    if (hooks.in_lineup && hooks.in_lineup(e.player)) { erase(e.player); return; }
    if (days < e.param) return;
    if (hooks.on_draw) hooks.on_draw(e.player, 0);
    const bool hit = int(below(10000)) < int(tb.rows[size_t(e.type)].p_mature * 10000.0f);
    if (hit && (!hooks.valid_hit || hooks.valid_hit(e.player, e.type))) e.matured = true;
    else erase(e.player);
  };
  const bool event_5_8 = day.today_has_event_5_or_8;
  for (const auto& c : cands) {
    const int gate = st && hooks.tracker_gate ? hooks.tracker_gate(c.index) : 0;
    if (gate) {
      if (gate == 2) if (PendingEvent* e = st->find(c.index); e && !e->matured) erase(c.index);
      continue;
    }
    const bool has = st ? st->find(c.index) != nullptr : hooks.pending && hooks.pending(c.index);
    if (has) {
      if (st) if (PendingEvent* e = st->find(c.index); e && !e->matured) mature(*e);
      continue;
    }
    for (size_t slot = 0; slot < kOrder.size(); ++slot) {
      const int type = kOrder[slot];
      const auto& row = tb.rows[size_t(type)];
      if (c.state == 3 && !row.allow_state3) continue;
      bool ok = false;
      switch (type) {
        case 8: ok = day.today_has_event_5_or_8 && mgr(8, c.index); break;
        case 9: ok = in_window(ev(6), ev(8), day.today) && mgr(9, c.index); break;
        case 10: case 13: ok = in_window(add_day(ev(8)), ev(1), day.today) && mgr(type, c.index); break;
        case 16: ok = in_window(ev(3), ev(8), day.today) && c.contract_end && date_days_between(c.contract_end, day.today) < 366; break;  // 0x140F5F5B0
        case 18: ok = age_curve_class(tb, c.position, c.age, c.age_adj) == 2; break;
        case 19: ok = in_window(ev(6), ev(25), day.today); break;
        // Read from code, no capture draws any of these (header). The tracker slot flag (+0xC) and the manager lists are hooks.
        case 1: ok = c.listed && mgr(1, c.index); break;                  // 0x140F5EBB0: listed bit and the slot flag
        case 2: ok = mgr(2, c.index); break;                              // 0x140F5EC00: the slot flag
        case 3: ok = c.listed; break;                                     // 0x140F5EC20
        case 4: ok = c.loan_listed && mgr(4, c.index); break;             // 0x140F5EC90: loan-listed and a date test (FUN_140F65B60)
        case 5: ok = event_5_8 && c.listed && mgr(5, c.index); break;     // 0x140F5ECD0
        case 6: ok = slot == 4 ? event_5_8 && c.listed                    // 0x140F5ED20 (first object)
                               : event_5_8 && mgr(6, c.index); break;     // 0x140F5ED60 (second object, a manager list)
        case 15: ok = day.user_league_complete && c.meter > 99; break;    // 0x140F5F4C0
        case 11: case 12: case 14: case 17: ok = mgr(type, c.index); break;  // 0x140F5F100, F240, F3F0, F7D0: manager lists and league state
        case 20: ok = c.loan_listed && mgr(20, c.index); break;           // 0x140F5F9A0
        default: break;  // 21 (0x140F5FA90): needs a date year below 2021, never in a Master League
      }
      if (!ok) continue;
      if (hooks.on_draw) hooks.on_draw(c.index, type);
      if (int(below(10000)) >= int(row.p * 10000.0f)) continue;
      const int param = row.lo + int(below(uint32_t(row.hi - row.lo)));
      if (!st || !hooks.valid_hit || hooks.valid_hit(c.index, type)) {
        out.push_back({c.index, type, param});
        if (st) {
          st->pending.push_back({c.index, type, param, day.today, false});
          mature(st->pending.back());  // the record is found again right after the roll: 0 days old, no draw
        }
      }
      break;
    }
  }
  return out;
}

}  // namespace pes::ml
