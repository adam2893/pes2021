#include "ml/player_event.h"

namespace pes::ml {
namespace {
// The static type objects 0x1434C6530.. in array (= roll) order; two of them have id 6.
constexpr std::array<int, 21> kOrder = {21, 5, 1, 2, 6, 3, 4, 9, 10, 11, 12, 6, 14, 15, 16, 17, 18, 13, 19, 20, 8};
constexpr int month(uint32_t d) { return int(d >> 16 & 0xFF); }
constexpr int dayn(uint32_t d) { return int(d >> 24); }
constexpr int key(uint32_t d) { return month(d) * 32 + dayn(d); }

uint32_t add_day(uint32_t d) {  // FUN_140f66300 start + 1 day
  static constexpr int len[] = {0, 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  int m = month(d), dd = dayn(d) + 1;
  if (dd > len[m]) { dd = 1; m = m % 12 + 1; }
  return (d & 0xFFFF) | uint32_t(m) << 16 | uint32_t(dd) << 24;
}
}  // namespace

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
  for (const auto& c : cands) {
    if (hooks.pending && hooks.pending(c.index)) continue;
    for (int type : kOrder) {
      const auto& row = tb.rows[size_t(type)];
      if (c.state == 3 && !row.allow_state3) continue;
      bool ok = false;
      switch (type) {
        case 8: ok = day.today_has_event_5_or_8 && mgr(8, c.index); break;
        case 9: ok = in_window(ev(6), ev(8), day.today) && mgr(9, c.index); break;
        case 10: case 13: ok = in_window(add_day(ev(8)), ev(1), day.today) && mgr(type, c.index); break;
        case 16: ok = in_window(ev(3), ev(8), day.today) && mgr(16, c.index); break;
        case 18: ok = age_curve_class(tb, c.position, c.age, c.age_adj) == 2; break;
        case 19: ok = in_window(ev(6), ev(25), day.today); break;
        default: break;  // never eligible here, see the header
      }
      if (!ok) continue;
      if (hooks.on_draw) hooks.on_draw(c.index, type);
      if (int(below(10000)) >= int(row.p * 10000.0f)) continue;
      out.push_back({c.index, type, row.lo + int(below(uint32_t(row.hi - row.lo)))});
      break;
    }
  }
  return out;
}

}  // namespace pes::ml
