// Calendar and World queries of the Master League (moved from ml_day.cpp, 2026-11-19, engineering audit step 8 stage 2; no change): the game's
// 365-day calendar (day_number, date_from_day_number, day_of_year), the next stop of a day step (next_stop_day), team and user-club lookups,
// block names, the player-event candidates and the manager input. Public API in ml_day.h.
#include <algorithm>
#include <array>
#include <cstdint>
#include <utility>
#include <vector>

#include "ml/ml_day.h"

namespace pes::ml {
namespace {

// The game's calendar has no 29 February: every date add in the ML code uses February = 28 (inline month-length masks, Date_DaysBetween
// 0x140AC53D0), the month table at 0x142979940 maps a date to a day index 0..364 (FUN_1414c90f0, February 31..58) and the per-day record table
// at edit+0x16038A8 holds 365 slots (0x16D). So day_number counts 365-day years and 1 March is day 59 in every year, a leap year included.
// Day numbers are days since 1 January 0 on that calendar (only differences and the inverse matter).
constexpr int kMonthStart[13] = {0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334, 365};
int64_t days_from_civil(int y, int m, int d) { return int64_t(y) * 365 + kMonthStart[std::clamp(m, 1, 12) - 1] + d - 1; }
uint32_t date_from_day_number_impl(int64_t z) {
  const int64_t y = (z >= 0 ? z : z - 364) / 365;
  const int doy = int(z - y * 365);
  int m = 1;
  while (m < 12 && doy >= kMonthStart[m]) ++m;
  return make_date(int(y), m, doy - kMonthStart[m - 1] + 1);
}

}  // namespace

uint32_t date_from_day_number(int64_t n) { return date_from_day_number_impl(n); }

uint64_t squad_ref(const World& w, uint32_t idx) { return idx < w.players.size() ? uint64_t(idx) | uint64_t(w.players[idx].id30) << 16 : 0; }
int day_of_year(uint32_t d) {
  const int y = int(d & 0xFFFF);
  return int(days_from_civil(y, int(d >> 16 & 0xFF), int(d >> 24)) - days_from_civil(y, 1, 1));
}
int64_t day_number(uint32_t d) { return days_from_civil(int(d & 0xFFFF), int(d >> 16 & 0xFF), int(d >> 24)); }

const Team* World::team_of(uint32_t h) const {
  const size_t i = h & 0x3FFF;
  return h != pes::competition::kInvalidTeamHandle && i < teams.size() && teams[i].handle == h ? &teams[i] : nullptr;
}
Team* World::team_of(uint32_t h) { return const_cast<Team*>(std::as_const(*this).team_of(h)); }
const Team* World::user_team() const {
  for (const Team& t : teams) if (t.user) return &t;
  return nullptr;
}

const char* block_name(Block b) {
  static const char* n[] = {"match", "weekly", "unmodelled", "dev", "month", "injury", "condition", "boost", "transfer", "scout", "usermatch", "kodraw", "filing", "usermorale", "winterswitch", "winterdev", "winterwindow"};
  return n[int(b)];
}

std::vector<PlayerEventCandidate> player_event_candidates(const World& w) {
  std::vector<PlayerEventCandidate> cands;
  const Team* ut = w.user_team();
  for (size_t i = 0; ut && i < w.players.size() && i < w.dev.size(); ++i) {
    const Player& p = w.players[i];
    const auto& d = w.dev[i];
    if (!(p.team0 == ut->handle || d.state == 3) || !p.post_draw || (p.w13c & 0x30) || (p.w13c >> 26 & 1) || p.age >= 45) continue;
    const auto m = w.squad_meter.find(uint32_t(i));
    static constexpr int kLen[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};  // contract days are the month's last day (all 16913 contracts of probe 49)
    const uint32_t end = p.contract_year > 0 && p.contract_month >= 1 && p.contract_month <= 12 ? make_date(p.contract_year, p.contract_month, kLen[p.contract_month - 1]) : 0;
    cands.push_back({uint32_t(i), d.state, p.age, int(d.f[0]), p.age_adj, (p.f14a >> 1 & 1) != 0, (p.f14a >> 2 & 1) != 0, m == w.squad_meter.end() ? -1 : m->second, end});
  }
  return cands;
}

ManagerInput manager_input(const World& w, const pes::team::RatingTables& rating) {
  ManagerInput in;
  const Team* ut = w.user_team();
  if (!ut) return in;
  in.matches = w.user_history;
  // BuildLists: slot j of the formation's map (40 bytes) names a squad index, beyond the squad it is a null ref.
  for (size_t j = 0; j < ut->roster.size(); ++j) {
    const size_t idx = j < ut->slots.size() ? ut->slots[j] : 0xFF;
    in.squad_by_slot.push_back(idx < ut->roster.size() ? squad_ref(w, ut->roster[idx]) : 0);
  }
  for (uint32_t member : ut->roster) {
    const uint64_t ref = squad_ref(w, member);
    const size_t i = size_t(ref & 0xFFFF);
    int r = 0;
    if (ref && i < w.dev.size()) {
      std::array<int32_t, pes::team::kGetters> g{};
      std::copy_n(w.dev[i].f.begin(), g.size(), g.begin());
      r = pes::team::position_rating(g, rating, 0xD, 2) & 0xFF;
    }
    in.roster_rating.push_back({uint32_t(i), r});
  }
  return in;
}

bool weekly_due(int day, int days_passed) {
  for (int d = day; d < day + days_passed; ++d) if (d % 7 == 6 || d % 7 == 0) return true;
  return false;
}

int64_t next_stop_day(const World& w, int64_t today) {
  for (int64_t n = today + 1; n <= today + 366; ++n) {
    const uint32_t d = date_from_day_number(n);
    for (const Match& m : w.matches)
      if (m.date == d) return n;
    const int doy = day_of_year(d);
    if (doy >= 0 && size_t(doy) < w.events.size())
      for (uint16_t ty : w.events[size_t(doy)])
        // 0x22 and 0x23 (10 December 2021, a day with no match): the game did not stop there, probe 45 dump 11 -> 12.
        if (ty != 0x22 && ty != 0x23 && ty != 0x24 && ty != 0x25 && ty != 0x28) return n;
  }
  return 0;
}

}  // namespace pes::ml
