#include "ml/player_event.h"

#include <algorithm>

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

int day_count(uint32_t d) {  // days since 1970-01-01 of a date word (civil calendar, y | m << 16 | d << 24)
  int y = int(d & 0xFFFF), m = month(d);
  y -= m <= 2;
  const int era = (y >= 0 ? y : y - 399) / 400, yoe = y - era * 400, doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + dayn(d) - 1;
  return era * 146097 + yoe * 365 + yoe / 4 - yoe / 100 + doy;  // offset to 1970 left out: only differences are used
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
