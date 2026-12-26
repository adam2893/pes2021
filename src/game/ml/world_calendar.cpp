// Calendar and World queries of the Master League (moved from ml_day.cpp, 2026-11-19, engineering audit step 8 stage 2; no change): the next stop of a day step (next_stop_day), team and user-club lookups,
// block names, the player-event candidates and the manager input. Public API in ml_day.h.
#include <algorithm>
#include <array>
#include <cstdint>
#include <utility>
#include <vector>

#include "ml/ml_day.h"
#include "ml/calendar.h"

namespace pes::ml {

uint64_t squad_ref(const World& w, uint32_t idx) { return idx < w.players.size() ? uint64_t(idx) | uint64_t(w.players[idx].id30) << 16 : 0; }

const Team* World::team_of(uint32_t h) const {
  const size_t i = h & 0x3FFF;
  return h != pes::competition::kInvalidTeamHandle && i < teams.size() && teams[i].handle == h ? &teams[i] : nullptr;
}
Team* World::team_of(uint32_t h) { return const_cast<Team*>(std::as_const(*this).team_of(h)); }
const Team* World::user_team() const {
  for (const Team& t : teams) if (t.user && !t.national) return &t;  // his club; a national team beside it carries the mark too
  return nullptr;
}

uint32_t last_played_match(const World& w, uint32_t idx, uint32_t before) {
  const uint64_t ref = uint64_t(w.players[idx].id30) << 32 | idx;
  uint32_t last = 0;
  for (const Match& m : w.matches) {
    if (!has_date(m.date) || day_number(m.date) >= day_number(before) || (last && day_number(m.date) <= day_number(last))) continue;
    bool in = false;
    for (size_t s = 0; s < 2 && !in; ++s)
      in = m.has_result ? std::any_of(m.result[s].begin(), m.result[s].end(), [&](const Match::ResultEntry& e) { return e.played && e.ref == ref; })
                        : std::find(m.lineup[s].begin(), m.lineup[s].end(), idx) != m.lineup[s].end();
    if (in) last = m.date;
  }
  return last;
}

const char* block_name(Block b) {
  static const char* n[] = {"match", "weekly", "userpoints", "dev", "month", "injury", "condition", "boost", "transfer", "scout", "usermatch", "kodraw", "filing", "usermorale", "winterswitch", "winterdev", "winterwindow", "agents", "coaches"};
  return n[int(b)];
}

std::vector<PlayerEventCandidate> player_event_candidates(const World& w) {
  std::vector<PlayerEventCandidate> cands;
  const Team* ut = w.user_team();
  for (size_t i = 0; ut && i < w.players.size() && i < w.dev.size(); ++i) {
    const Player& p = w.players[i];
    const auto& d = w.dev[i];
    if (!(p.team0 == ut->handle || d.state == 3) || on_loan(p) || (p.w13c & 0x30) || (p.w13c >> 26 & 1) || p.age >= 45) continue;
    const int* m = w.squad_meter.find(uint32_t(i));
    static constexpr int kLen[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};  // contract days are the month's last day (all 16913 contracts of probe 49)
    const uint32_t end = p.contract_year > 0 && p.contract_month >= 1 && p.contract_month <= 12 ? make_date(p.contract_year, p.contract_month, kLen[p.contract_month - 1]) : 0;
    cands.push_back({uint32_t(i), d.state, p.age, int(d.f[0]), p.age_adj, (p.f14a >> 1 & 1) != 0, (p.f14a >> 2 & 1) != 0, m ? *m : -1, end});
  }
  return cands;
}

ManagerInput manager_input(const World& w, const pes::team::RatingTables& rating) {
  ManagerInput in;
  const Team* ut = w.user_team();
  if (!ut) return in;
  // The match table's results of the user club (0x140F64D90).
  for (const Match& m : w.matches) {
    if (!m.has_result || (m.home != ut->handle && m.away != ut->handle)) continue;
    ManagerMatch& mm = in.matches.emplace_back();
    for (size_t s = 0; s < mm.lineup.size(); ++s) {
      const Match::ResultEntry& e = m.result[s / 17][s % 17];
      mm.lineup[s] = {e.ref >> 32 ? (e.ref & 0xFFFF) | (e.ref >> 32) << 16 : 0, e.played ? e.rating : 0};
    }
  }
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

bool day_counts(const World& w, const CompetitionTables& t, uint32_t date, bool today) {
  constexpr uint32_t kNone = pes::competition::kInvalidTeamHandle;
  for (const Match& m : w.matches)
    if ((today ? m.date >> 16 == date >> 16 : m.date == date && !m.played) && m.home != kNone && m.away != kNone) return true;
  return event_day_status(w, date, w.duty_from, w.august_start) != 0 || season_event_day(t, date);
}

int64_t next_stop_day(const World& w, const CompetitionTables& t, int64_t today) {
  if (w.august_start && !is_invalid_date(w.season_start) && today < day_number(w.season_start)) return day_number(w.season_start);
  for (int64_t n = today + 1; n <= today + 366; ++n) {
    const uint32_t d = date_from_day_number(n);
    if (day_counts(w, t, d, false) || std::any_of(w.matches.begin(), w.matches.end(), [&](const Match& m) { return m.date == d; })) return n;
  }
  return 0;
}

void set_date(World& w, uint32_t date) {
  w.date = date;
  w.day = day_of_year(date);
  w.year = int(date & 0xFFFF);
}

OnDate::OnDate(World& w, uint32_t date) : w_(w), date_(w.date), day_(w.day) {
  w.date = date;
  w.day = day_of_year(date);
}
OnDate::~OnDate() {
  w_.date = date_;
  w_.day = day_;
}

}  // namespace pes::ml
