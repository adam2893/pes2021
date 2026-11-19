#include "ml/ml_day.h"
#include "ml/squad.h"
#include "transfer/squad_need.h"

#include <algorithm>
#include <array>
#include <climits>
#include <cmath>
#include <map>
#include <set>
#include <cstdint>
#include <tuple>
#include <utility>

#include "competition/continental_draw.h"
#include "competition/group_draw.h"
#include "ml/continental_next.h"
#include "ml/renewal.h"
#include "ml/season_build.h"
#include "competition/knockout_draw.h"
#include "competition/reg106_pick.h"
#include "competition/worldcup_draw.h"
#include "match/match_day.h"
#include "team/condition.h"
#include "team/development.h"
#include "team/injury.h"
#include "team/rating.h"
#include "team/youth_intake.h"
#include "transfer/transfer_model.h"

namespace pes::ml {
namespace {

using pes::competition::Xorshift128;

// Morale lives in PlayerRecord +0x13C bits 18..24; Player::morale is its decoded copy. Every write goes through here so the two agree.
void set_morale(Player& p, int m) { p.morale = m; p.w13c = (p.w13c & ~(0x7Fu << 18)) | uint32_t(m) << 18; }

// Competition id of the user's matches that run neither the month pass nor the boost: probe 40 days 177 (id 108) has
// neither draw block, day 179 (id 103) has both. shortcut: one sample; replace with the game's rule when read.
constexpr int kNoUserPassReg = 108;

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

// Captures the bounds a block draws while forwarding them to a trace the caller may have set.
struct Tap {
  Xorshift128& r;
  std::vector<uint32_t>* prev;
  std::vector<uint32_t> own;
  explicit Tap(Xorshift128& rng) : r(rng), prev(rng.trace) { r.trace = &own; }
  ~Tap() {
    r.trace = prev;
    if (prev) prev->insert(prev->end(), own.begin(), own.end());
  }
};

// An exhibition side (team kind 0x7B: WORLD SELECTION, reg 108's opponent) has no players in a dump taken before its match: its 23-player squad
// appears between days 149 and 165 of the ML year (probe 40: 0 -> 23 on day 163; probes 42 and 47 hold the same 23 at the match and in 2022, 19 of
// them the same). Which players the game puts there is not read. guess: the best-rated club players (rating desc, record index asc), two
// goalkeepers and 21 others; the rest of the game's squad rule (positions, countries, fixed stars) is unknown. The players stay on their clubs.
// A squad is only built when a match is about to be simulated and the side is empty; the count is reported (DayReport::exhibition_squads_filled).
int rating_of(const World& w, uint32_t idx, const MlTables& t);
bool fill_exhibition_squad(World& w, const MlTables& t, Team& tm) {
  if (tm.kind != 0x7B || !tm.roster.empty() || !t.rating.complete()) return false;
  std::vector<std::pair<int, uint32_t>> gks, others;
  std::set<uint32_t> seen;
  for (const Team& c : w.teams) {
    if (!is_club_team(c)) continue;
    for (uint32_t idx : c.roster)
      if (idx < w.players.size() && idx < w.dev.size() && w.dev[idx].present && seen.insert(idx).second)
        (w.players[idx].gk ? gks : others).push_back({-rating_of(w, idx, t), idx});
  }
  std::sort(gks.begin(), gks.end());
  std::sort(others.begin(), others.end());
  for (size_t k = 0; k < gks.size() && k < 2; ++k) tm.roster.push_back(gks[k].second);
  for (size_t k = 0; k < others.size() && tm.roster.size() < 23; ++k) tm.roster.push_back(others[k].second);
  return !tm.roster.empty();
}

pes::match::SimTeam sim_team(const World& w, const Team& t) {
  pes::match::SimTeam s;
  for (uint32_t idx : t.roster) {
    pes::match::SimPlayer sp;
    std::copy_n(w.dev[idx].f.begin(), pes::team::kGetters, sp.g.begin());
    sp.cond = w.players[idx].cond;
    sp.stamina = w.players[idx].stamina;
    sp.available = w.players[idx].days_out == 0;
    sp.post_draw = w.players[idx].post_draw;
    s.roster.push_back(sp);
  }
  s.pos = t.pos;
  std::copy_n(t.slots.begin(), 11, s.slots.begin());
  s.cpu = !t.user;
  s.post_count = t.roster.size();
  return s;
}

size_t slot_of(const Team& t, size_t k) {  // first formation slot holding roster index k (40 = none)
  for (size_t s = 0; s < t.slots.size(); ++s) if (t.slots[s] == k) return s;
  return t.slots.size();
}

std::vector<pes::team::RollTeam> roll_teams(const World& w) {
  std::vector<pes::team::RollTeam> out;
  for (const Team& t : w.teams) {
    pes::team::RollTeam rt;
    rt.skipped = t.roll_skipped;
    rt.user_club = t.user;
    for (size_t k = 0; k < t.roster.size(); ++k) {
      const Player& p = w.players[t.roster[k]];
      rt.roster.push_back({t.roster[k], p.age, slot_of(t, k) < 11, p.days_out == 0});
    }
    out.push_back(std::move(rt));
  }
  return out;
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

namespace {
// National players: 60 + recovery for the days since the latest duty day (the international calendar) up to `day`
// (strictly before it when `strict`, as the pass for that date reads them). No duty day yet: unchanged. Applying it
// non-strictly before the day's matches breaks 14 exact probe 40 national matches: today's duty lands after them.
void set_duty_stamina(World& w, const MlTables& t, int day, bool strict = false) {
  int duty = -1;
  for (int d : t.duty_days) if ((strict ? d < day : d <= day) && d > duty) duty = d;
  if (duty < 0) return;
  std::vector<uint8_t> user_player(w.players.size(), 0);
  for (const Team& tm : w.teams)
    if (tm.user)
      for (uint32_t idx : tm.roster) user_player[idx] = 1;
  for (const Team& tm : w.teams)
    if (tm.national && !tm.user)
      for (uint32_t idx : tm.roster) {
        // Only inside the duty window: once 60 + recovery reaches 100 the player keeps his own stamina (probe 40 days
        // 151 to 180: ten user-club internationals at 85 to 87, rolled by the fatigue roll, untouched by duty day 94).
        // shortcut: the window from EditData +0x1789474 is not read; "below 100" stands in for it.
        Player& p = w.players[idx];
        const int v = 60 + (std::max(p.field27, 60) / 15 + 1) * (day - duty);
        if (v < 100) p.stamina = v;
        else if (!user_player[idx]) p.stamina = 100;  // others only lose stamina on duty, so they are back at 100
      }
}
}  // namespace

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

// Winner of a decided tie from its last leg: aggregate with the first-leg goals (rules.first_*), then away goals
// when the rules use them, then penalties.
static uint32_t tie_winner(const Match& m) {
  const auto& g = m.goals;
  const int ah = g.home + g.et_home + m.rules.first_home, aa = g.away + g.et_away + m.rules.first_away;
  bool home_wins;
  if (ah != aa) home_wins = ah > aa;
  else if (m.rules.away_goals && m.rules.first_home != g.away) home_wins = m.rules.first_home > g.away;
  else home_wins = g.pen_home > g.pen_away;
  return home_wins ? m.home : m.away;
}

std::vector<pes::competition::StandingRow> reg_table(const World& w, int reg) {
  std::vector<pes::competition::PlayedMatch> pm;
  for (const Match& m : w.matches)
    if (m.reg == reg && (m.played || m.recorded) && m.home != pes::competition::kInvalidTeamHandle &&
        m.away != pes::competition::kInvalidTeamHandle)
      pm.push_back({m.home, m.away, m.goals.home, m.goals.away});
  const auto it = w.reg_words.find(reg);
  return pes::competition::league_table(pm, it != w.reg_words.end() ? pes::competition::tie_break_of_flag(it->second.w30c >> 8 & 0xF) : pes::competition::TieBreak::GoalDifference);
}

// Table of a second-phase league (periods 13 to 15): the game's standings carry the first phase's results (the
// period-12 regulation of the same group, +0x30C bits 7-12), so its matches count too. probable: it is the only
// ordering that gives probe 40's Danish and Belgian play-off entrants (148 row 3, 175 row 0); full carry, not half.
std::vector<pes::competition::StandingRow> carried_table(const World& w, int reg) {
  std::vector<pes::competition::PlayedMatch> pm;
  std::set<uint32_t> own;  // the second phase's clubs; the first phase's whole season counts for them, the others' rows are dropped
  auto add = [&](int id, bool carry) {
    for (const Match& m : w.matches)
      if (m.reg == id && (m.played || m.recorded) && m.home != pes::competition::kInvalidTeamHandle &&
          m.away != pes::competition::kInvalidTeamHandle) {
        pm.push_back({m.home, m.away, m.goals.home, m.goals.away});
        if (!carry) { own.insert(m.home); own.insert(m.away); }
      }
  };
  add(reg, false);
  const auto it = w.reg_words.find(reg);
  if (it == w.reg_words.end()) return pes::competition::league_table(pm, false);
  const uint32_t period = it->second.w308 >> 23 & 0x3F, group = it->second.w30c >> 7 & 0x3F;
  if (period >= 13 && period <= 15)
    for (const auto& [id, rv] : w.reg_words)
      if (id != reg && (rv.w308 >> 23 & 0x3F) == 12 && (rv.w30c >> 7 & 0x3F) == group) add(id, true);
  auto table = pes::competition::league_table(pm, (it->second.w30c >> 8 & 0xF) == 2);
  table.erase(std::remove_if(table.begin(), table.end(), [&](const auto& r) { return !own.count(r.team); }), table.end());
  return table;
}

// Competition_Playoff_BuildItaly (0x141347590), see the header.
std::vector<uint32_t> italy_playoff_entrants(const std::vector<PlayoffRow>& rows) {
  constexpr uint32_t kInv = pes::competition::kInvalidTeamHandle;
  size_t first = rows.size(), skipped = 0;
  for (size_t i = 0; i < rows.size() && first == rows.size(); ++i) {
    if (rows[i].team == kInv || rows[i].has_parent) continue;
    if (skipped > 1) first = i;
    else ++skipped;
  }
  if (first == rows.size()) return {};  // shortcut: the game then reads rows past the first; unreachable with 3+ eligible clubs
  const int top = rows[first].points;
  size_t count = 1;
  for (size_t j = first + 1; j < rows.size() && count <= 5; ++j) {
    if (j == first + 1 && rows[j].points + 10 <= top) return {};  // a gap of 10 points to the next club: no playoff
    if (rows[j].points + 14 < top) break;
    ++count;
  }
  std::vector<uint32_t> e{rows[first].team};
  for (size_t j = first + 1; e.size() < count && j < rows.size(); ++j) e.push_back(rows[j].team);  // no parent filter here
  if (e.size() != count) return {};
  switch (count) {
    case 2: return {e[1], e[0]};
    case 3: return {e[2], e[1], e[0]};
    case 4: return {e[2], e[1], e[3], e[0]};
    case 5: return {e[0], e[3], e[4], e[2], e[1]};
    case 6: return {e[0], e[3], e[4], e[2], e[5], e[1]};
  }
  return {};
}

uint32_t league_champion(const World& w, int reg) {
  const auto t = reg_table(w, reg);
  return t.empty() ? pes::competition::kInvalidTeamHandle : t.front().team;
}

std::vector<uint32_t> pot1_cup_champions(const World& w) {
  using namespace pes::competition;
  auto country_of = [&](const World::RegWords& rv) { return int(rv.w30c >> 7 & 0x3F); };
  std::vector<uint32_t> out;
  for (int32_t nation : kChampionCountryOrder) {
    uint32_t champ = kInvalidTeamHandle;
    const int idx = country_index(nation);
    for (const auto& [id, count] : w.regs) {
      const auto rv = w.reg_words.find(id);
      const auto list = w.reg_teams.find(id);
      if (idx < 0 || rv == w.reg_words.end() || list == w.reg_teams.end() || (rv->second.w308 >> 23 & 0x3F) != 3 ||
          country_of(rv->second) != idx)
        continue;
      const auto& l = list->second;
      size_t at = 0;
      if ((rv->second.w300 & 0xE0000000u) == 0x40000000u && (rv->second.w308 & 0x7F0000u) > 0x1FFFFu && l.size() >= 2 &&
          ((l[0] & 0x3FFF) != 0 || (l[1] & 0x3FFF) != 0))
        at = 1;
      if (l.size() <= at) continue;
      for (const auto& [lid, lc] : w.regs) {  // the first league regulation of the country decides membership
        const auto lv = w.reg_words.find(lid);
        const uint32_t period = lv == w.reg_words.end() ? 99 : lv->second.w308 >> 23 & 0x3F;
        if (period >= 16 || !(0xF9C2u >> period & 1) || country_of(lv->second) != idx) continue;
        const auto teams = w.reg_teams.find(lid);
        if (teams != w.reg_teams.end() && std::find(teams->second.begin(), teams->second.end(), l[at]) != teams->second.end())
          champ = l[at];
        break;
      }
      if (champ != kInvalidTeamHandle) break;
    }
    out.push_back(champ);
  }
  return out;
}

static const Match* cup_final(const World& w, int reg) {
  const Match* last = nullptr;
  for (const Match& m : w.matches)
    if (m.reg == reg && (m.played || m.recorded) && m.home != pes::competition::kInvalidTeamHandle &&
        m.away != pes::competition::kInvalidTeamHandle && (!last || m.record > last->record))
      last = &m;
  return last;
}

uint32_t cup_runner_up(const World& w, int reg) {
  const Match* last = cup_final(w, reg);
  if (!last) return pes::competition::kInvalidTeamHandle;
  return cup_winner(w, reg) == last->home ? last->away : last->home;
}

uint32_t cup_winner(const World& w, int reg) {
  const Match* last = cup_final(w, reg);
  if (!last) return pes::competition::kInvalidTeamHandle;
  if (last->rules.leg == 1) return tie_winner(*last);  // a two-legged final (Copa do Brasil, AFC): aggregate, away goals, penalties
  const auto& g = last->goals;
  const int th = g.home + g.et_home, ta = g.away + g.et_away;
  return (th != ta ? th > ta : g.pen_home > g.pen_away) ? last->home : last->away;
}

// Group table of one child regulation, best first. UEFA tie-break: head-to-head first (the game's group tables;
// season 1: 2 of 20 groups need it to match the drawer's input, EL groups 3 and 6); the other groups go by goal difference.
static std::vector<uint32_t> group_order(const World& w, int id, bool& complete) {
  std::vector<pes::competition::PlayedMatch> pm;
  size_t all = 0;
  for (const Match& m : w.matches)
    if (m.reg == id) {
      ++all;
      if (m.played || m.recorded) pm.push_back({m.home, m.away, m.goals.home, m.goals.away});
    }
  complete = all > 0 && pm.size() == all;
  std::vector<uint32_t> out;
  // Head-to-head first only in the UEFA groups (kinds 2 and 3). The Libertadores group 6 of probe 39 (1388080 above
  // 3f1020c, who won both direct matches, on goal difference) rules it out for base 9; base 15 has no deciding group.
  const bool h2h = (id & 0x3FF) == 3 || (id & 0x3FF) == 5 || (id & 0x3FF) == 34;  // 34: World Cup groups (probe 47, group 4: 15 above 10 on head-to-head)
  for (const auto& r : pes::competition::league_table(pm, h2h)) out.push_back(r.team);
  return out;
}

void file_match(const World& w, const MlTables& t, Match& m, Xorshift128& rng) {
  using namespace pes::competition;
  const auto it = w.reg_words.find(m.reg);
  const World::RegWords rw = it != w.reg_words.end() ? it->second : World::RegWords{};
  const Slot s = pick_match_slot(t.kickoff, m.reg, rw.type, m.round, rng);
  m.hour = s.hour;
  m.minute = s.minute;
  m.night = s.night;
  VenueReg vr;
  vr.found = it != w.reg_words.end();
  vr.type = rw.type;
  vr.kind = rw.kind;
  vr.parent = rw.w76;
  vr.resolved_id = vr.found && rw.w76 != -1 ? rw.w76 : m.reg;  // FUN_141512d00
  if (const auto rk = w.reg_words.find(vr.resolved_id); rk != w.reg_words.end()) vr.resolved_kind = rk->second.kind;
  if (!venue_needed(vr, m.round, m.rules.leg)) return;
  auto stadium_of = [&](uint32_t h) {
    const Team* tm = h == kInvalidTeamHandle ? nullptr : w.team_of(h);
    return tm ? tm->stadium : -1;
  };
  m.venue = pick_venue(w.venue, t.venue_fixed, vr, m.reg, m.round, m.home, m.away, stadium_of(m.home), stadium_of(m.away), rng);
}

// Association key (Competition_Team_AssociationKey 0x141558B00, probable): the first league-type regulation that lists
// the club gives +0x30C >> 7 & 0x3F, mapped to a country by the 25-pair table; else the club's own country.
int32_t association_key(const World& w, uint32_t h) {
  const Team* tm = w.team_of(h);
  for (const auto& [id, n] : w.regs) {
    const auto rw = w.reg_words.find(id);
    const auto lt = w.reg_teams.find(id);
    if (rw == w.reg_words.end() || lt == w.reg_teams.end()) continue;
    const uint32_t period = rw->second.w308 >> 23 & 0x3F;
    if (period < 16 && (0xF9C2u >> period & 1) && std::find(lt->second.begin(), lt->second.end(), h) != lt->second.end())
      return pes::competition::continental_association(int32_t(rw->second.w30c >> 7 & 0x3F), tm ? tm->country : 0);
  }
  return tm ? tm->country : 0;
}

// FUN_14158eb80 (Libertadores round draw, read; fidelity probable): shuffle, bucket the clubs by association key in
// first-seen order, then write the even-sized buckets before the odd-sized ones. Consecutive pairs of the result are
// the ties, so same-association clubs meet whenever the bucket sizes allow it.
static void libertadores_pairing(const World& w, std::vector<uint32_t>& teams, pes::competition::Xorshift128& rng) {
  pes::competition::shuffle_teams(teams, rng);
  std::vector<std::pair<int32_t, std::vector<uint32_t>>> buckets;
  for (uint32_t h : teams) {
    const int32_t k = association_key(w, h);
    auto it = std::find_if(buckets.begin(), buckets.end(), [&](const auto& b) { return b.first == k; });
    if (it == buckets.end()) it = buckets.insert(buckets.end(), {k, {}});
    it->second.push_back(h);
  }
  std::vector<uint32_t> out;
  for (int parity : {0, 1})
    for (const auto& b : buckets)
      if (int(b.second.size() & 1) == parity) out.insert(out.end(), b.second.begin(), b.second.end());
  teams = out;
}

// FUN_141343110 (read): the next round's ties, in order. True when two ties between different associations share one,
// which is the only case where the game redraws the round (FUN_14158EB80).
static bool libertadores_needs_redraw(const World& w, const std::vector<uint32_t>& teams) {
  std::vector<int32_t> seen;
  for (size_t i = 0; i + 1 < teams.size() && i / 2 < 16; i += 2) {
    const int32_t a = association_key(w, teams[i]), b = association_key(w, teams[i + 1]);
    if (a == b) continue;
    if (std::find(seen.begin(), seen.end(), a) != seen.end() || std::find(seen.begin(), seen.end(), b) != seen.end()) return true;
    seen.push_back(a);
    seen.push_back(b);
  }
  return false;
}

bool create_continental_knockout(World& w, const MlTables& t, int ko, std::vector<uint32_t>* created) {
  using pes::competition::KnockoutTeam;
  constexpr uint32_t kInv = pes::competition::kInvalidTeamHandle;
  if ((ko != 4 && ko != 6 && ko != 10 && ko != 16) || t.cl_ko_dates.size() != 7 || t.el_ko_dates.size() != 9 ||
      t.lib_ko_dates.size() != 10 || t.afc_ko_dates.size() != 8)
    return false;
  for (const Match& m : w.matches) if (m.reg == ko) return false;
  const auto rw = w.reg_words.find(ko);
  const uint32_t w304 = rw != w.reg_words.end() ? rw->second.w304 : 0;
  std::vector<uint32_t> pairs;
  if (ko == 10 || ko == 16) {
    // Competition_Season_ProgressionSwitch cases 9 and 0xF -> FUN_141346180 (the top (+0x304 >> 20 & 0xF) = 2 of every
    // group child, in table order) -> DrawByRegulation(10 / 0x10) -> FUN_14155D040 / FUN_14155C7F0.
    const int base = ko == 10 ? 9 : 15;
    std::vector<std::vector<uint32_t>> grp;
    for (int k = 1; k <= 8; ++k) {
      bool done = false;
      auto tab = group_order(w, (k << 10) | base, done);
      if (!done || tab.size() != 4) return false;
      grp.push_back(std::move(tab));
    }
    if (ko == 16) {
      // FUN_14155C7F0: slot s takes the club at (group, place) of this fixed table.
      static const int kSlots[16][2] = {{1, 2}, {3, 1}, {2, 2}, {4, 1}, {4, 2}, {2, 1}, {3, 2}, {1, 1},
                                        {6, 2}, {8, 1}, {7, 2}, {5, 1}, {5, 2}, {7, 1}, {8, 2}, {6, 1}};
      for (const auto& s : kSlots) pairs.push_back(grp[size_t(s[0] - 1)][size_t(s[1] - 1)]);
    } else {
      // FUN_14155D040: the 16 qualifiers in the order of reg 9's whole-competition table, split into winners and
      // runners-up (best first), then the fixed order below.
      std::vector<pes::competition::PlayedMatch> pm;
      for (const Match& m : w.matches)
        if (m.reg >= 1024 && (m.reg & 0x3FF) == 9) pm.push_back({m.home, m.away, m.goals.home, m.goals.away});
      std::vector<uint32_t> win, run;
      for (const auto& row : pes::competition::league_table(pm, false))
        for (const auto& g : grp) {
          if (g[0] == row.team) win.push_back(row.team);
          if (g[1] == row.team) run.push_back(row.team);
        }
      if (win.size() != 8 || run.size() != 8) return false;
      for (auto [wi, ri] : {std::pair<int, int>{0, 7}, {7, 0}, {3, 4}, {4, 3}, {1, 6}, {6, 1}, {2, 5}, {5, 2}}) {
        pairs.push_back(win[size_t(wi)]);
        pairs.push_back(run[size_t(ri)]);
      }
    }
  } else {
    // Competition_Season_ProgressionSwitch case 3 / 5 then DrawByRegulation(4 / 6) -> 0x14155CE60 (KnockoutDraw_Setup,
    // KnockoutDraw_Pair): input = per group the winner then the runner-up, then (EL) the 8 CL third-placed clubs in group order.
    std::vector<uint32_t> in;
    for (auto [base, groups, take] : {std::tuple<int, int, int>{ko == 4 ? 3 : 5, ko == 4 ? 8 : 12, 2}, {3, 8, 3}}) {
      if (take == 3 && ko != 6) break;
      for (int k = 1; k <= groups; ++k) {
        bool done = false;
        const auto tab = group_order(w, (k << 10) | base, done);
        if (!done || tab.size() != 4) return false;
        if (take == 2) { in.push_back(tab[0]); in.push_back(tab[1]); }
        else in.push_back(tab[2]);
      }
    }
    auto key_of = [&](uint32_t h) {
      const Team* tm = w.team_of(h);
      KnockoutTeam k{h, 0xFFFFFFFFu, uint16_t(tm ? tm->country : 0xFFFF), 0xFFFF};
      for (const auto& lk : w.league_keys)
        if (std::find(lk.teams.begin(), lk.teams.end(), h) != lk.teams.end()) { k.league = uint16_t(lk.key); k.country = 0xFFFF; break; }
      return k;
    };
    std::vector<KnockoutTeam> keyed, a, b;
    for (uint32_t h : in) keyed.push_back(key_of(h));
    pes::competition::knockout_lists(keyed, ko == 4 ? 8 : 12, a, b);
    const auto p = pes::competition::pair_knockout(a, b);
    if (!p) return false;
    pairs = *p;
  }
  std::vector<pes::competition::RoundDate> dates;
  if (ko == 10) dates = pes::competition::apply_date_mode(t.lib_ko_dates, rw != w.reg_words.end() ? rw->second.w300 >> 29 : 2);
  else if (ko == 16) dates = t.afc_ko_dates;  // date case 4, id 0x10: no mode filter (FUN_1415805B0)
  else {
    pes::competition::DateCaseData dc;
    dc.rows[2] = t.cl_ko_dates;
    dc.rows[3] = t.el_ko_dates;
    dates = pes::competition::fixture_dates(1, uint32_t(ko), {}, dc).value_or(std::vector<pes::competition::RoundDate>{});
  }
  // shortcut: only the final is one leg where the date list says so (CL, EL and Libertadores: round 0x35 only; the AFC
  // final has two legs); the leg rule IsSingleLegRound is not evaluated from the regulation row.
  const auto km = pes::competition::knockout_matches(pairs, {}, [&](uint32_t round) { return round == 0x35 && ko != 16; });
  std::set<uint32_t> used;
  for (const Match& m : w.matches) used.insert(m.record);
  uint32_t next_rec = 0;
  for (const auto& lm : km) {
    while (used.count(next_rec)) ++next_rec;
    used.insert(next_rec);
    Match m;
    m.record = next_rec;
    m.reg = ko;
    m.round = int(lm.round);
    for (const auto& d : dates)
      if (uint32_t(d.round) == lm.round && uint32_t(d.flags) == lm.kind) {
        m.date = date_from_day_number(day_number(make_date(w.year + (w.day >= 180 && d.day < 180), 1, 1)) + d.day);
        break;
      }
    m.home = lm.slot14 == pes::competition::kBye ? kInv : lm.slot14;
    m.away = lm.slot18 == pes::competition::kBye ? kInv : lm.slot18;
    m.rules.leg = int(lm.kind);
    m.rules.penalties = lm.kind != 0 && (w304 >> 3 & 1);
    m.rules.extra_time = lm.kind != 0 && (w304 >> 4 & 1);
    m.rules.away_goals = lm.kind == 1 && (w304 >> 5 & 1);
    w.matches.push_back(m);
    if (created) created->push_back(m.record);
    const int doy = day_of_year(m.date);
    // The day tables of probe 38 are in ascending record order (133 of 135 days; the two others are a swapped
    // pair of reg 1 finals and the event rows), so the record goes in at its sorted place, not at the end (the group stages' days happen to be last).
    if (has_date(m.date) && doy >= 0 && size_t(doy) < w.day_matches.size()) {
      auto& day = w.day_matches[size_t(doy)];
      day.insert(std::upper_bound(day.begin(), day.end(), int(m.record)), int(m.record));
    }
  }
  std::sort(w.matches.begin(), w.matches.end(), [](const Match& x, const Match& y) { return x.record < y.record; });
  w.reg_teams[ko] = pairs;
  return true;
}

// ---- Next season's continental competitions (regs 1, 8, 9, 15 and their children): record helpers.

// Removes the match records of `regs` (the game reuses the slots of the previous season's records, as it does for the
// ICC) from the match table and the day table.
static void drop_regs(World& w, const std::vector<int>& regs, int before_year = 0) {
  std::set<int> gone;
  for (const Match& m : w.matches)  // before_year: only records dated earlier (the model files next year's 31 December builds before the year turn)
    if (std::find(regs.begin(), regs.end(), m.reg) != regs.end() && (!before_year || int(m.date & 0xFFFF) < before_year)) gone.insert(int(m.record));
  if (gone.empty()) return;
  for (auto& day : w.day_matches) day.erase(std::remove_if(day.begin(), day.end(), [&](int r) { return gone.count(r) != 0; }), day.end());
  w.matches.erase(std::remove_if(w.matches.begin(), w.matches.end(), [&](const Match& m) { return gone.count(int(m.record)) != 0; }), w.matches.end());
}

// Date of a table row: days below 180 fall in the calendar year after a season start (as the CL group stage).
static uint32_t table_date(const World& w, int day) {
  return date_from_day_number(day_number(make_date(w.year + (w.day >= 180 && day < 180), 1, 1)) + day);
}

// Adds `m` at the lowest free record index and into the day table; returns the index.
namespace { int rating_of(const World& w, uint32_t idx, const MlTables& t); }

static uint32_t add_record(World& w, Match m) {
  std::set<uint32_t> used;
  for (const Match& x : w.matches) used.insert(x.record);
  uint32_t rec = 0;
  while (used.count(rec)) ++rec;
  m.record = rec;
  const int doy = day_of_year(m.date);
  if (has_date(m.date) && doy >= 0 && size_t(doy) < w.day_matches.size()) {
    auto& day = w.day_matches[size_t(doy)];
    day.insert(std::upper_bound(day.begin(), day.end(), int(rec)), int(rec));
  }
  w.matches.insert(std::upper_bound(w.matches.begin(), w.matches.end(), rec, [](uint32_t r, const Match& x) { return r < x.record; }), m);
  return rec;
}

static void set_rules(const World& w, Match& m, int leg) {
  const auto rw = w.reg_words.find(m.reg);
  const uint32_t w304 = rw != w.reg_words.end() ? rw->second.w304 : 0;
  m.rules.leg = leg;
  m.rules.penalties = leg != 0 && (w304 >> 3 & 1);
  m.rules.extra_time = leg != 0 && (w304 >> 4 & 1);
  m.rules.away_goals = leg == 1 && (w304 >> 5 & 1);
}

// The groups of a continental group stage: child regulation (k << 10) | base holds order[4(k-1) .. 4k-1]; 12 matches
// each (group_stage_matches) on the rounds of `dates`. Returns the new record indices.
std::vector<uint32_t> make_group_stage(World& w, int base, const std::vector<uint32_t>& order,
                                              const std::vector<pes::competition::RoundDate>& dates) {
  std::vector<int> ids;
  const int groups = int(order.size() / 4);
  for (int k = 1; k <= groups; ++k) ids.push_back((k << 10) | base);
  drop_regs(w, ids);
  std::vector<uint32_t> recs;
  for (int k = 1; k <= groups; ++k) {
    const int id = (k << 10) | base;
    const std::vector<uint32_t> grp(order.begin() + 4 * (k - 1), order.begin() + 4 * k);
    w.reg_teams[id] = grp;
    for (const auto& lm : pes::competition::group_stage_matches(grp, base == 9 ? 1 : base == 15 ? 2 : 0)) {
      Match m;
      m.reg = id;
      m.round = int(lm.round);
      for (const auto& d : dates)
        if (d.round == m.round && d.flags == 2) { m.date = table_date(w, d.day); break; }
      m.home = lm.slot14;
      m.away = lm.slot18;
      set_rules(w, m, 2);
      recs.push_back(add_record(w, m));
    }
  }
  return recs;
}

// The Libertadores playoff: child regulation (k << 10) | 8 holds the pair order[2(k-1)], order[2k-1]; first leg at the
// first club, return leg at the second (round 0x35, dates of the two playoff rows).
std::vector<uint32_t> make_playoff(World& w, const std::vector<uint32_t>& order,
                                          const std::vector<pes::competition::RoundDate>& dates) {
  std::vector<int> ids;
  for (int k = 1; k <= int(order.size() / 2); ++k) ids.push_back((k << 10) | 8);
  drop_regs(w, ids);
  std::vector<uint32_t> recs;
  for (int k = 1; k <= int(order.size() / 2); ++k) {
    const int id = (k << 10) | 8;
    const uint32_t a = order[size_t(2 * k - 2)], b = order[size_t(2 * k - 1)];
    w.reg_teams[id] = {a, b};
    for (int leg : {0, 1}) {
      Match m;
      m.reg = id;
      m.round = 0x35;
      for (const auto& d : dates) if (d.flags == leg) m.date = table_date(w, d.day);
      m.home = leg ? b : a;
      m.away = leg ? a : b;
      set_rules(w, m, leg);
      recs.push_back(add_record(w, m));
    }
  }
  return recs;
}

bool create_italy_playoff(World& w, const MlTables& t, std::vector<uint32_t>& recs) {
  constexpr uint32_t kInv = pes::competition::kInvalidTeamHandle;
  const auto rw = w.reg_words.find(85);
  if (rw == w.reg_words.end()) return false;
  bool any = false, all = true, today_last = false;
  for (const Match& m : w.matches) {
    if (m.reg == 85) return false;
    if (m.reg != 82) continue;
    any = true;
    all = all && (m.played || m.recorded);
    today_last = today_last || (m.played && m.date == w.date);
  }
  if (!any || !all || !today_last) return false;
  std::vector<PlayoffRow> rows;
  for (const auto& row : reg_table(w, 82)) {
    const Team* tm = w.team_of(row.team);
    rows.push_back({row.team, row.points, tm && tm->parent != kInv});
  }
  const auto e = italy_playoff_entrants(rows);
  if (e.empty()) return false;
  w.reg_teams[85] = e;
  // The bracket (BuildKnockout over the entrants in the order above): HasByeAfter's table for the count gives the byes
  // (top seeds), rounds are 0x2E / 0x34 / 0x35 by bracket size, and IsSingleLegRound (type 3, mode 3: round 0x2E single
  // for more than 4 entrants) the legs. Dates are date case 30 by (round, leg tag). The 0x36 third-place match needs
  // regulation +0x304 bit 9, which reg 85 does not have, so it is not built. probable: no capture has an Italy playoff.
  const auto bye = t.bye_tables.find(uint32_t(e.size()));
  if (t.italy_dates.size() != 7 || bye == t.bye_tables.end()) return true;
  const uint32_t mode = rw->second.w300 >> 29;
  const auto km = pes::competition::knockout_matches(e, bye->second, [&](uint32_t round) {
    return pes::competition::knockout_single_leg(uint32_t(rw->second.type), mode, uint32_t(e.size()), round);
  });
  for (const auto& lm : km) {
    Match m;
    m.reg = 85;
    m.round = int(lm.round);
    for (const auto& d : t.italy_dates)
      if (uint32_t(d.round) == lm.round && uint32_t(d.flags) == lm.kind) { m.date = table_date(w, d.day); break; }
    m.home = lm.slot14 == pes::competition::kBye ? kInv : lm.slot14;
    m.away = lm.slot18 == pes::competition::kBye ? kInv : lm.slot18;
    set_rules(w, m, int(lm.kind));
    recs.push_back(add_record(w, m));
  }
  return true;
}

// The 1 January step's contract, retirement-flag and transfer pass (defined with the season switch below).
void run_winter_switch(World& w, const MlTables& t, Xorshift128& rng, int new_year);
// The season development again on 1 January, after the ageing (defined next to run_winter_switch).
void winter_development(World& w, const MlTables& t, Xorshift128& rng);

void run_day(World& w, const MlTables& t, Xorshift128& rng, DayReport* report, const MlOptions& opt) {
  DayReport local;
  DayReport& R = report ? *report : local;
  R = {};
  R.day_before = w.day;
  R.date_before = w.date;
  auto block = [&](Block k, uint32_t item, auto&& body) {
    if (opt.on_block) opt.on_block(k, item, rng);
    BlockReport b;
    b.kind = k;
    b.item = item;
    {
      Tap tap(rng);
      body();
      b.bounds = tap.own;
    }
    b.draws = uint32_t(b.bounds.size());
    R.blocks.push_back(std::move(b));
  };
  auto present = [&](Block k, bool dflt) { return opt.present ? opt.present(k) : dflt; };
  // Files the new records (indices, ascending) in one Filing block: Competition_Calendar_FileMatchOnDay's draws.
  auto file_records = [&](int item, const std::vector<uint32_t>& recs) {
    block(Block::Filing, uint32_t(item), [&] {
      for (uint32_t r : recs)
        for (auto it = w.matches.rbegin(); it != w.matches.rend(); ++it)
          if (it->record == r) { file_match(w, t, *it, rng); break; }
    });
  };

  // National duty stamina as at the start of the day: the latest duty day strictly before today (the dumps show this
  // value at MatchSim_RunDay entry; the duty of today lands after today's matches).
  set_duty_stamina(w, t, w.day, /*strict=*/true);

  // +0x13C >> 6 & 0xFFF rises by one per step for every player who played (flag +0xC bit 22) in a match dated in the step,
  // capped at 3000: probe 44, 1,737 of 1,738 players on one step, the other at the cap (confirmed, 7 steps). Code not found.
  // shortcut: players who came on as substitutes are not tracked, so only starters rise.
  auto bump_f13c = [&](uint32_t idx) {
    Player& p = w.players[idx];
    if (p.f13c < 3000) { ++p.f13c; p.w13c = (p.w13c & ~(0xFFFu << 6)) | p.f13c << 6; }
  };

  // 1. CPU matches dated today.
  bool club_match = false, user_match_today = false;
  for (Match& m : w.matches) {
    if (m.played || m.date != w.date) continue;
    const Team *h = w.team_of(m.home), *a = w.team_of(m.away);
    if (!h || !a) continue;
    if ((h->user || a->user) && m.reg != kNoUserPassReg) user_match_today = true;
    // After the user's match (0x1412FD680, sim thread) the CPU opponent's stamina is back at 100: probe 44 days 214,
    // 216 and 219, every opponent player below 100 the day before is at 100 the day after.
    // shortcut: the interim post-match write (record 850: 32) is not modelled.
    auto user_match_done = [&] {
      for (const Team* tm : {h, a})
        if (!tm->user)
          for (uint32_t idx : tm->roster) w.players[idx].stamina = 100;
    };
    if ((h->user || a->user) && !opt.sim_user_matches) {
      R.user_matches_skipped.push_back(m.record);
      // shortcut: the CPU side's stored starters (slots 0..10) stand for its played entries; subs are not known.
      for (const Team* tm : {h, a})
        if (!tm->user)
          for (size_t k = 0; k < 11; ++k)
            if (tm->slots[k] < tm->roster.size()) w.players[tm->roster[tm->slots[k]]].last_played = m.date;
      user_match_done();
      // The XI that played: the loaded lineup of a recorded match, else the stored starters.
      auto xi_of = [&](const Team* tm, size_t side) {
        std::vector<uint32_t> xi = m.lineup[side];
        for (size_t k = 0; xi.empty() && k < 11; ++k)
          if (tm->slots[k] < tm->roster.size()) xi.push_back(tm->roster[tm->slots[k]]);
        return xi;
      };
      // The user's side loses stamina as in the simulated branch below (probe 44 days 1 -> 2: 11 of 11 user starters
      // dropped 19 to 21 in the step of a user match the model skipped). f13c rises for everybody who played.
      for (size_t side = 0; side < 2; ++side) {
        const Team* tm = side == 0 ? h : a;
        const auto xi = xi_of(tm, side);
        for (uint32_t idx : xi) {
          bump_f13c(idx);
          if (tm->user) w.players[idx].stamina = pes::team::post_match_stamina(w.players[idx].stamina, 90, w.players[idx].gk);
        }
        // MatchSim_PostMatchDraw (0x141508690, read) for the user squad after its match: r = Below(99); a player who played gets
        // morale + 1 when r < 20; every other squad player gets - 1 when r <= 14 (the importance >= 101 branch; r <= 29 below it).
        // Probes 43 to 45: 56 user matches, no morale change on 1,634 player-steps without a match, 18 of 286 players who played
        // +1 (the rest sit at the cap 100), 64 of 628 players left out -1 (many sit at 0). shortcut: draws in roster order (the
        // game's are per engine slot, both sides); the opponent's squad is not touched; only the user's players are rolled.
        if (opt.user_match_morale && tm->user) {
          auto set_m = [](Player& p, int v) { p.morale = v; p.w13c = (p.w13c & ~(0x7Fu << 18)) | uint32_t(v) << 18; };
          block(Block::UserMatchMorale, m.record, [&] {
            for (uint32_t idx : tm->roster) {
              Player& p = w.players[idx];
              const uint32_t r = rng.below(99);
              if (std::find(xi.begin(), xi.end(), idx) != xi.end()) { if (r < 20) set_m(p, std::min(100, p.morale + 1)); }
              else if (r <= 14) set_m(p, std::max(0, p.morale - 1));
            }
          });
          // Winning a final lifts the whole squad (cap 100): the Club World Cup final +3 (probe 45 day 14), the UEFA Super Cup
          // final +1 (probe 44 day 10); a lost Super Cup final and a drawn reg 86 final changed nothing. guess: two observations;
          // other finals are not covered.
          static constexpr std::pair<int, int> kFinalBonus[] = {{1, 3}, {7, 1}};
          if (m.round == 0x35 && tie_winner(m) == tm->handle)
            for (const auto& [reg, bonus] : kFinalBonus)
              if (m.reg == reg) for (uint32_t idx : tm->roster) set_m(w.players[idx], std::min(100, w.players[idx].morale + bonus));
        }
      }
      continue;
    }
    for (const Team* side : {h, a})  // an exhibition side without a squad (see fill_exhibition_squad)
      if (side->kind == 0x7B && side->roster.empty() && fill_exhibition_squad(w, t, *w.team_of(side->handle))) ++R.exhibition_squads_filled;
    block(Block::Match, m.record, [&] {
      const auto out = pes::match::sim_cpu_match(sim_team(w, *h), sim_team(w, *a), m.rules, t.rating, rng);
      m.home_goals = out.goals.home;
      m.away_goals = out.goals.away;
      m.goals = out.goals;
      for (int k : out.xi_home) m.lineup[0].push_back(h->roster[size_t(k)]);
      for (int k : out.xi_away) m.lineup[1].push_back(a->roster[size_t(k)]);
      // shortcut: the final XI stands for the entries flagged as played; players substituted off are not tracked.
      for (const auto& side : m.lineup)
        for (uint32_t idx : side) { w.players[idx].last_played = m.date; bump_f13c(idx); }
      // Team_AutoSelectLineup writes the CPU side's starters into its formation slot map (slots 0..10), which later
      // readers of the day (the weekly roll's XI flag) see.
      for (auto [tm, st] : {std::pair<Team*, const std::array<int, 11>*>{w.team_of(m.home), &out.start_home},
                            std::pair<Team*, const std::array<int, 11>*>{w.team_of(m.away), &out.start_away}})
        if (tm && !tm->user) set_starters(*tm, *st);
    });
    if (h->user || a->user) user_match_done();
    // Player_PostMatchStaminaLoss: only the user club loses stamina, before the day's fatigue roll (probe 40 days 149
    // and 177: the roll counts the XI). shortcut: the stored XI plays 90 minutes and nobody else plays.
    for (const Team* tm : {h, a})
      if (tm->user)
        for (size_t k = 0; k < 11; ++k)
          if (tm->slots[k] < tm->roster.size()) {
            Player& p = w.players[tm->roster[tm->slots[k]]];
            p.stamina = pes::team::post_match_stamina(p.stamina, 90, p.gk);
          }

    m.played = true;
    ++R.matches_played;
    // A first leg feeds its return leg (the next match record) with the first-leg goals.
    if (m.rules.leg == 0)
      for (Match& n : w.matches)
        if (n.record == m.record + 1 && n.rules.leg == 1 && n.home == m.away && n.away == m.home) {
          n.rules.first_home = m.goals.away + m.goals.et_away;
          n.rules.first_away = m.goals.home + m.goals.et_home;
        }
    club_match = club_match || (!h->user && !a->user && h->kind != 0);
  }

  // The next stop day (matches or calendar events).
  const int64_t today = day_number(w.date);
  int64_t next = next_stop_day(w, today);
  bool found = next > 0;
  uint32_t next_date = found ? date_from_day_number(next) : 0;
  if (opt.stop_date && day_number(opt.stop_date) > today) { next = day_number(opt.stop_date); next_date = opt.stop_date; found = true; }
  const int days = found ? int(next - today) : 1;
  R.days_passed = days;
  R.advanced = found;

  // 2. Weekly young-player roll.
  if (weekly_due(w.day, days))
    block(Block::Weekly, 0, [&] { R.weekly_hits = pes::team::weekly_young_roll(roll_teams(w), t.roll, rng).size(); });

  // 3. Unmodelled draw.
  // 0x1412DF260 (user club, from ML_UserClub_WeeklyStep): N x Below(100) adding up to 40 points to a user-club
  // counter; N was 1 on every logged stop (probe 38 5 of 5, probe 39 5 of 5, probe 40 19 of 19). shortcut: one draw,
  // effect not modelled; upgrade when N or the counter matters.
  block(Block::Unmodelled, 0, [&] { rng.below(100); });

  // 4. Daily development sample.
  block(Block::DevSample, 0, [&] {
    for (const auto& s : pes::team::daily_dev_sample(w.dev, t.dev, t.rating, rng)) {
      w.dev[s.index].progress = s.progress;
      R.dev_stepped += s.stepped;
    }
  });

  // One Below(1000) at 0x140F1DDD9 (ScoutComponent code, by address) after the development sample: one per stop in
  // every logged stop (probe 38 5 of 5, probe 40 19 of 19). shortcut: draw only, effect not read.
  block(Block::Scout, 0, [&] { rng.below(1000); });

  // 5. Post-match morale pass (0x141321110, ML_PostMatch_MoralePass; formerly misnamed ML_UserTeam_MonthPass): today's matches in the day table's
  // order; each side that is a club and not the user club, its final XI in slot order: Below(100) < 20 -> morale +1
  // (entries flagged as played; every CPU lineup entry is). probe 38/40: draw counts equal the log in 22 of 22 spans.
  {
    std::vector<uint32_t> movers;
    const size_t today_doy = size_t(w.day);
    std::vector<const Match*> order;
    if (today_doy < w.day_matches.size())
      for (int rec : w.day_matches[today_doy])
        for (const Match& m : w.matches)
          if (int(m.record) == rec && m.played && m.date == w.date) order.push_back(&m);
    for (const Match* m : order)
      for (int side = 0; side < 2; ++side) {
        const Team* tm = w.team_of(side == 0 ? m->home : m->away);
        if (!tm || tm->user || tm->non_club) continue;
        for (uint32_t idx : m->lineup[side]) movers.push_back(idx);
      }
    if (present(Block::MonthPass, !movers.empty())) block(Block::MonthPass, 0, [&] {
      for (uint32_t idx : movers)
        if (rng.below(100) < 20) { Player& p = w.players[idx]; if (p.morale < 100) set_morale(p, p.morale + 1); ++R.morale_up; }
    });
  }

  // In-season knockout draw (the continental quarter-finals in probe 38 days 75 and 76): when a competition's
  // two-legged round finished today (its second legs, rules.leg 1, all played) and the round after it has empty
  // match records, the winners in match-record order go through Random_ShuffleTeams and fill the empty records in
  // pairs (first leg: earlier pick at home; return leg reversed). probe 38: 4 of 4 ties for both draws
  // (cupdraw38.py). The semi-final -> final draw (two winners, one single-leg record) uses the same shuffle: probable, no
  // capture logs it (the final's home side is the earlier pick). shortcut: the season-end draws are not read.
  {
    std::map<int, std::vector<Match*>> by_reg;
    for (Match& m : w.matches) by_reg[m.reg].push_back(&m);
    for (auto& [reg, ms] : by_reg) {
      // shortcut: only regs 4 and 6 (CL, EL) draw their next round this way in the probes; regs 84 and 126 finish
      // two-legged rounds with empty later records and do not draw (fixed brackets). Read the per-regulation rule
      // (Competition_Season_DrawByRegulation and the bracket code) before widening this.
      // Regs 10 and 16 (ML_CompetitionFinishCheck 0x141348470, read; no draw capture): see the two cases below.
      if (reg != 4 && reg != 6 && reg != 10 && reg != 16) continue;
      std::vector<Match*> today_second;
      for (Match* m : ms) if (m->played && m->date == w.date && m->rules.leg == 1) today_second.push_back(m);
      if (today_second.empty()) continue;
      // EL round of 32 -> round of 16 is the fixed bracket below (probe 40: 8 of 8 ties in order).
      if (reg == 6 && today_second.back()->round == 0x2E) continue;
      // AFC: only the round of 16 -> quarter-final step draws; the later rounds are the fixed bracket.
      if (reg == 16 && today_second.back()->round != 0x2E) continue;
      std::vector<Match*> empty;
      for (Match* m : ms)
        if (m->record > today_second.back()->record && m->home == pes::competition::kInvalidTeamHandle &&
            m->away == pes::competition::kInvalidTeamHandle && (empty.empty() || m->round == empty.front()->round))
          empty.push_back(m);
      // The next round holds one record per tie (single leg) or two; the final's draw pairs the two semi-final winners.
      const size_t ties = today_second.size() / 2;
      if (ties == 0 || (empty.size() != ties && empty.size() != 2 * ties)) continue;
      const bool two_legs = empty.size() == 2 * ties;
      std::vector<uint32_t> winners;
      for (Match* m : today_second) winners.push_back(tie_winner(*m));
      if (reg == 16) {
        // FUN_141348470 branch 0x10: the 8 winners in tie order split into halves (ties 0..3, ties 4..7), each shuffled.
        block(Block::KnockoutDraw, uint32_t(reg), [&] {
          std::vector<uint32_t> a(winners.begin(), winners.begin() + long(winners.size() / 2)), b(winners.begin() + long(winners.size() / 2), winners.end());
          pes::competition::shuffle_teams(a, rng);
          pes::competition::shuffle_teams(b, rng);
          winners = a;
          winners.insert(winners.end(), b.begin(), b.end());
        });
      } else if (reg == 10) {
        // Libertadores: rounds 0x2E and 0x33 are redrawn (FUN_14158eb80) only when libertadores_needs_redraw; the
        // semi-finals -> final step (FUN_1413480C0) puts the club of association 0x7C first when the other is not.
        if (winners.size() == 2) {
          if (association_key(w, winners[0]) != 0x7C && association_key(w, winners[1]) == 0x7C) std::swap(winners[0], winners[1]);
        } else if (libertadores_needs_redraw(w, winners)) {
          block(Block::KnockoutDraw, uint32_t(reg), [&] { libertadores_pairing(w, winners, rng); });
        }
      } else {
        block(Block::KnockoutDraw, uint32_t(reg), [&] { pes::competition::shuffle_teams(winners, rng); });
      }
      for (size_t k = 0; k + 1 < winners.size(); k += 2) {
        const size_t i = two_legs ? k : k / 2;
        empty[i]->home = winners[k]; empty[i]->away = winners[k + 1];
        if (two_legs) { empty[i + 1]->home = winners[k + 1]; empty[i + 1]->away = winners[k]; }
      }
      ++R.ko_draws;
    }
  }

  // Promotion playoffs of the England and Spain second divisions (Competition_Season_ProgressionSwitch cases 0x4F and
  // 0x50 -> FUN_141347160). On the day the league's last match is played: its final table, clubs with a parent club
  // (team +0x628) skipped, the first 2 skipped (promoted), the next 4 (regulation +0x30C & 0x7F) enter as
  // [6th, 3rd, 5th, 4th]; ties (6th v 3rd, 5th v 4th) first legs at the lower-placed club. Records take the lowest
  // free indices; dates come from date case 29 after the regulation's mode filter (+0x300 >> 29); the final's sides
  // stay empty. Each filed record goes through file_match (the slot draw, Below(2) as the kick-off lists of rounds
  // 0x2E and 0x35 are empty for these regulations, then the single-leg final's venue draw). probe 40 day 161: records
  // 10316-10326, dates, sides and the 12 draws.
  // shortcut: the period-12 split leagues (FUN_141343D70, regs 151 and 159 on probe 40
  // day 149) are not ported.
  for (auto [league, po] : {std::pair<int, int>{79, 83}, std::pair<int, int>{80, 84}}) {
    const auto rw = w.reg_words.find(po);
    if (rw == w.reg_words.end() || t.playoff_dates.size() != 4) continue;
    bool any = false, all = true, today_last = false, exists = false;
    for (const Match& m : w.matches) {
      if (m.reg == po) exists = true;
      if (m.reg != league) continue;
      any = true;
      all = all && (m.played || m.recorded);
      today_last = today_last || (m.played && m.date == w.date);
    }
    if (exists || !any || !all || !today_last) continue;
    std::vector<uint32_t> e;
    for (const auto& row : reg_table(w, league)) {
      const Team* tm = w.team_of(row.team);
      if (tm && tm->parent != pes::competition::kInvalidTeamHandle) continue;
      e.push_back(row.team);
    }
    const size_t n = rw->second.w30c & 0x7F;
    if (n != 4 || e.size() < 2 + n) continue;
    const std::array<uint32_t, 4> s{e[2 + 3], e[2], e[2 + 2], e[2 + 1]};
    const auto dates = pes::competition::apply_date_mode(t.playoff_dates, rw->second.w300 >> 29);
    auto date_of = [&](int round, int flags) {
      for (const auto& d : dates)
        if (d.round == round && d.flags == flags)  // days below 180 fall in the calendar year after a season start
          return date_from_day_number(day_number(make_date(w.year + (w.day >= 180 && d.day < 180), 1, 1)) + d.day);
      return 0u;
    };
    std::set<uint32_t> used;
    for (const Match& m : w.matches) used.insert(m.record);
    uint32_t next_rec = 0;
    std::vector<Match> made;
    auto add = [&](int round, int leg, uint32_t home, uint32_t away) {
      while (used.count(next_rec)) ++next_rec;
      Match m;
      m.record = next_rec;
      used.insert(next_rec);
      m.reg = po;
      m.round = round;
      m.date = date_of(round, leg);
      m.home = home;
      m.away = away;
      m.rules.leg = leg;
      m.rules.penalties = leg != 0 && (rw->second.w304 >> 3 & 1);
      m.rules.extra_time = leg != 0 && (rw->second.w304 >> 4 & 1);
      m.rules.away_goals = leg == 1 && (rw->second.w304 >> 5 & 1);
      made.push_back(m);
    };
    for (size_t k = 0; k < 4; k += 2) {
      add(0x2E, 0, s[k], s[k + 1]);
      add(0x2E, 1, s[k + 1], s[k]);
    }
    const bool single_final = date_of(0x35, 2) != 0u;
    if (single_final) add(0x35, 2, pes::competition::kInvalidTeamHandle, pes::competition::kInvalidTeamHandle);
    else {
      add(0x35, 0, pes::competition::kInvalidTeamHandle, pes::competition::kInvalidTeamHandle);
      add(0x35, 1, pes::competition::kInvalidTeamHandle, pes::competition::kInvalidTeamHandle);
    }
    block(Block::Filing, uint32_t(po), [&] { for (Match& m : made) file_match(w, t, m, rng); });
    for (Match& m : made) {
      w.matches.push_back(m);
      const int doy = day_of_year(m.date);
      if (doy >= 0 && size_t(doy) < w.day_matches.size()) w.day_matches[size_t(doy)].push_back(int(m.record));
    }
    std::sort(w.matches.begin(), w.matches.end(), [](const Match& a, const Match& b) { return a.record < b.record; });
    ++R.playoffs_created;
  }

  // The Chilean league playoffs (regs 160 and 161 after the two parts 168 and 169 of reg 119): probe 45 / 47 / 49. When the part's last match is played the playoff is
  // filed from the top 8 of its table (create_table_playoff); probable, three captures (probe 45 dump 20: regs 160 and 161 of 2021; probe 47 dump 1: reg 160 of 2022),
  // the creation day is inferred from the dates (reg 168 ends 2 May, reg 160 starts 13 May; reg 169 ends 7 November, reg 161 starts 18 November).
  for (auto [league, po] : {std::pair<int, int>{168, 160}, std::pair<int, int>{169, 161}}) {
    bool any = false, all = true, today_last = false;
    for (const Match& m : w.matches) {
      if (m.reg != league) continue;
      any = true;
      all = all && (m.played || m.recorded);
      today_last = today_last || (m.played && m.date == w.date);
    }
    if (!any || !all || !today_last) continue;
    bool made = false;
    block(Block::Filing, uint32_t(po), [&] { made = create_table_playoff(w, t, league, po, rng); });
    R.playoffs_created += made;
  }

  // Italy's second division (case 0x52 -> Competition_Playoff_BuildItaly -> reg 85): see create_italy_playoff. probe 40:
  // reg 82's table has an 11 point gap between 3rd (70) and 4th (59), so the game files nothing (no reg 85 record in
  // any dump).
  {
    std::vector<uint32_t> recs;
    if (create_italy_playoff(w, t, recs)) {
      ++R.italy_playoff_entrants;
      if (!recs.empty()) file_records(85, recs);
    }
  }

  // European play-offs (period-23 regulations; 151 Denmark, 159 Belgium on probe 40): ProgressionSwitch case 4 (reg 4
  // finished, i.e. the Champions League final is played today) runs FUN_141346880 for every period-23 regulation
  // (FUN_1414CCF70). Each takes the clubs of its qualification slots (the table above, entries in order, a club once,
  // rows of finished leagues only) and files them when two or more. probe 40 day 149 (30 May 2021): 151 = records
  // 10313/10314 (17 and 24 June, two legs), 159 = record 10315 (21 June, single leg: the date case's mode filter),
  // home side = the first slot's club; each record is filed with file_match.
  // shortcut: a club that already holds a European place (set from FUN_141352fc0) is replaced in the game by the next
  // club of the period-11 table; not ported (no probe has it). Only a 2-club bracket.
  {
    bool any = false, all = true, today_last = false;
    for (const Match& m : w.matches)
      if (m.reg == 4) {
        any = true;
        all = all && (m.played || m.recorded);
        today_last = today_last || (m.played && m.date == w.date);
      }
    if (any && all && today_last)
      for (const auto& [reg, row_n] : w.regs) {
        const auto rw = w.reg_words.find(reg);
        const auto dt = t.euro_playoff_dates.find(reg);
        if (rw == w.reg_words.end() || dt == t.euro_playoff_dates.end() || (rw->second.w308 >> 23 & 0x3F) != 23 ||
            (rw->second.w304 >> 8 & 1))
          continue;
        bool exists = false;
        for (const Match& m : w.matches) exists = exists || m.reg == reg;
        if (exists) continue;
        std::vector<uint32_t> e;
        for (const auto& q : t.qual_slots) {
          if (q.target != reg || q.pos < 13) continue;
          bool src_any = false, src_done = true;
          for (const Match& m : w.matches)
            if (m.reg == q.reg) { src_any = true; src_done = src_done && (m.played || m.recorded); }
          if (!src_any || !src_done) continue;
          const auto tab = carried_table(w, q.reg);
          if (size_t(q.pos - 13) >= tab.size()) continue;
          const uint32_t h = tab[size_t(q.pos - 13)].team;
          if (std::find(e.begin(), e.end(), h) == e.end()) e.push_back(h);
        }
        if (e.size() != 2) continue;
        const auto dates = pes::competition::apply_date_mode(dt->second, rw->second.w300 >> 29);
        std::set<uint32_t> used;
        for (const Match& m : w.matches) used.insert(m.record);
        uint32_t next_rec = 0;
        std::vector<Match> made;
        for (const auto& d : dates) {
          while (used.count(next_rec)) ++next_rec;
          used.insert(next_rec);
          Match m;
          m.record = next_rec;
          m.reg = reg;
          m.round = d.round;
          m.date = date_from_day_number(day_number(make_date(w.year + (w.day >= 180 && d.day < 180), 1, 1)) + d.day);
          m.rules.leg = d.flags;
          m.home = d.flags == 1 ? e[1] : e[0];
          m.away = d.flags == 1 ? e[0] : e[1];
          m.rules.penalties = d.flags != 0 && (rw->second.w304 >> 3 & 1);
          m.rules.extra_time = d.flags != 0 && (rw->second.w304 >> 4 & 1);
          m.rules.away_goals = d.flags == 1 && (rw->second.w304 >> 5 & 1);
          made.push_back(m);
        }
        block(Block::Filing, uint32_t(reg), [&] { for (Match& m : made) file_match(w, t, m, rng); });
        for (const Match& m : made) {
          w.matches.push_back(m);
          const int doy = day_of_year(m.date);
          if (doy >= 0 && size_t(doy) < w.day_matches.size()) {
            auto& day = w.day_matches[size_t(doy)];
            day.insert(std::upper_bound(day.begin(), day.end(), int(m.record)), int(m.record));
          }
        }
        std::sort(w.matches.begin(), w.matches.end(), [](const Match& a, const Match& b) { return a.record < b.record; });
        ++R.euro_playoffs_created;
      }
  }

  // CL and EL group stages (Competition_Season_BuildEntrantLists3And5, read from probe 43 dumps 25 and 26). On the day the
  // last reg 2 return legs are played: reg 3's entrants = its live list + the 8 reg 2 winners (tie order), reg 5's = its
  // list + the 8 reg 2 losers (first-leg order = reg 2 list order); each goes through the group draw and the result is
  // the regulation's list, group k = entries 4(k-1)..4k-1 = child regulation (k << 10) | reg. The group matches
  // (12 per group, tag 2, pattern group_stage_matches) take the lowest free records, CL first; rounds 0..5 on date case 1's days (EL a day later, which
  // fixture_dates applies). probe 43 day 237: 32 + 48 entrants and records 6740..6979 equal the next dump
  // (ml_continental_test). Draw: pot 1 of reg 3 = pot1_priority(reg 7's first club, the super cup champions, ...), the rest of the ported draw.
  // The records are filed with file_match (kick-off slot only: group matches need no venue). shortcut: a draw the game would restore (draw_groups nullopt) keeps the input
  // order; the reg 7 holder is taken from the loaded list (a missing list gives no holder).
  {
    constexpr uint32_t kInv = pes::competition::kInvalidTeamHandle;
    auto base_of = [](const Match& m) { return m.reg >= 1024 ? m.reg & 0x3FF : -1; };
    std::vector<const Match*> ties;
    bool done = true, today_last = false, groups_exist = false;
    for (const Match& m : w.matches) {
      if (base_of(m) == 3 || base_of(m) == 5) groups_exist = true;
      if (base_of(m) != 2) continue;
      ties.push_back(&m);
      done = done && (m.played || m.recorded);
      today_last = today_last || (m.played && m.date == w.date);
    }
    if (!ties.empty() && done && today_last && !groups_exist && t.group_dates.size() == 6) {
      std::vector<uint32_t> winners, out_losers;  // tie order; the losers in first-leg order (= reg 2 list order)
      for (const Match* m : ties)
        if (m->rules.leg != 0) winners.push_back(tie_winner(*m));
      for (const Match* m : ties)
        if (m->rules.leg == 0)
          for (uint32_t h : {m->home, m->away})
            if (std::find(winners.begin(), winners.end(), h) == winners.end()) out_losers.push_back(h);
      auto rank_of = [&](uint32_t h) {
        const auto it = std::find(w.club_ranking.begin(), w.club_ranking.end(), h);
        return it == w.club_ranking.end() ? 0xFFFFFFFFu : uint32_t(it - w.club_ranking.begin()) + 1;
      };
      auto draw_team = [&](uint32_t h) {
        pes::competition::GroupDrawTeam g{h, rank_of(h), -1, -1, -1};
        const Team* tm = w.team_of(h);
        g.nation = tm ? tm->country : -1;
        for (const auto& lk : w.league_keys)
          if (std::find(lk.teams.begin(), lk.teams.end(), h) != lk.teams.end()) { g.league = lk.key; return g; }
        g.country = g.nation;
        return g;
      };
      const auto dates_for = [&](int id) {
        pes::competition::DateCaseData dc;
        dc.rows[1] = t.group_dates;
        return pes::competition::fixture_dates(1, uint32_t(id), {}, dc).value_or(std::vector<pes::competition::RoundDate>{});
      };
      std::set<uint32_t> used;
      for (const Match& m : w.matches) used.insert(m.record);
      uint32_t next_rec = 0;
      for (auto [base, groups, extra] : {std::tuple<int, int, const std::vector<uint32_t>*>{3, 8, &winners},
                                         std::tuple<int, int, const std::vector<uint32_t>*>{5, 12, &out_losers}}) {
        std::vector<uint32_t> entrants = w.reg_teams[base];
        entrants.insert(entrants.end(), extra->begin(), extra->end());
        if (entrants.size() != size_t(4 * groups)) continue;
        std::vector<uint32_t> order;
        if (const auto f = opt.forced_group_order.find(base); f != opt.forced_group_order.end()) order = f->second;
        else {
          std::vector<pes::competition::GroupDrawTeam> in;
          for (uint32_t h : entrants) in.push_back(draw_team(h));
          std::vector<uint32_t> pri;
          if (base == 3) {
            const auto h7 = w.reg_teams.find(7);
            pri = pes::competition::pot1_priority(h7 != w.reg_teams.end() && !h7->second.empty() ? h7->second[0] : kInv, in, 8,
                                                  pot1_cup_champions(w));
          }
          block(Block::KnockoutDraw, uint32_t(base), [&] {
            if (auto d = pes::competition::draw_groups(in, unsigned(groups), pri, rng)) order = *d;
          });
          if (order.empty()) order = entrants;
        }
        if (order.size() != entrants.size()) continue;
        w.reg_teams[base] = order;
        std::vector<uint32_t> group_recs;
        for (int k = 1; k <= groups; ++k) {
          const int id = (k << 10) | base;
          const std::vector<uint32_t> grp(order.begin() + 4 * (k - 1), order.begin() + 4 * k);
          w.reg_teams[id] = grp;
          const auto rw = w.reg_words.find(id);
          const uint32_t w304 = rw != w.reg_words.end() ? rw->second.w304 : 0;
          const auto dates = dates_for(base);  // case 1 knows ids 3 and 5 only (5 = EL, a day later; probe 43: all 12 EL groups)
          for (const auto& lm : pes::competition::group_stage_matches(grp)) {
            while (used.count(next_rec)) ++next_rec;
            Match m;
            m.record = next_rec;
            used.insert(next_rec);
            m.reg = id;
            m.round = int(lm.round);
            for (const auto& d : dates) if (d.round == m.round && d.flags == 2) {
              m.date = date_from_day_number(day_number(make_date(w.year + (w.day >= 180 && d.day < 180), 1, 1)) + d.day);
              break;
            }
            m.home = lm.slot14;
            m.away = lm.slot18;
            m.rules.leg = 2;
            m.rules.penalties = w304 >> 3 & 1;
            m.rules.extra_time = w304 >> 4 & 1;
            w.matches.push_back(m);
            group_recs.push_back(m.record);
            const int doy = day_of_year(m.date);
            if (m.date && doy >= 0 && size_t(doy) < w.day_matches.size()) w.day_matches[size_t(doy)].push_back(int(m.record));
          }
        }
        file_records(base, group_recs);
        ++R.group_stages_created;
      }
      std::sort(w.matches.begin(), w.matches.end(), [](const Match& a, const Match& b) { return a.record < b.record; });
    }
  }

  // CL / EL knockout stages (Competition_Season_ProgressionSwitch cases 3 and 5 -> DrawByRegulation 4 / 6): on the day
  // the last group match is played, CL first (its groups end a day before the EL's; the EL needs the CL thirds).
  // probe 38 dump 1: the pairing list, 29 + 61 records, dates and round codes equal the game's (ml_knockouts_test).
  // shortcut: the creation day (the last group match's) is assumed from the groups' own trigger.
  for (int ko : {4, 6, 10, 16}) {
    const int base = ko == 4 ? 3 : ko == 6 ? 5 : ko == 10 ? 9 : 15;
    bool any = false, done = true, today_last = false;
    for (const Match& m : w.matches)
      if (m.reg >= 1024 && (m.reg & 0x3FF) == base) {
        any = true;
        done = done && (m.played || m.recorded);
        today_last = today_last || (m.played && m.date == w.date);
      }
    std::vector<uint32_t> recs;
    if (any && done && today_last && create_continental_knockout(w, t, ko, &recs)) {
      file_records(ko, recs);
      ++R.knockouts_created;
    }
  }

  // World Cup knockout (reg 35, probe 47 dump 20 -> 21, 9 -> 10 July 2022): on the day the last group match of the eight children of
  // reg 34 is played, the 16 qualifiers (top 2 of each group) go to DrawByRegulation(35) and are stored as reg 35's entrants in the
  // order 1A 2B 1C 2D 1E 2F 1G 2H 1B 2A 1D 2C 1F 2E 1H 2G (all 16 slots equal the stored SE list on probe 47). The records are the single-leg
  // bracket: 8 ties of round 0x2E (12 July), 4 of 0x33 (15 July), 2 of 0x34 (19 July), the final 0x35 and the third place 0x36 (23 July),
  // dates from the rows at 0x14298E2B0 (the flag 1 row of each round). probable (one capture; the draw reads the slot table of the group
  // places, no randomness seen: SE list = fixed permutation of the DR input).
  if (t.wc_ko_dates.size() == 10 && w.reg_words.count(35)) {
    bool any = false, done = true, today_last = false, exists = false;
    for (const Match& m : w.matches) {
      if (m.reg == 35) exists = true;
      if (m.reg >= 1024 && (m.reg & 0x3FF) == 34) {
        any = true;
        done = done && (m.played || m.recorded);
        today_last = today_last || (m.played && m.date == w.date);
      }
    }
    if (any && done && today_last && !exists) {
      static constexpr int kSlot[16][2] = {{1, 1}, {2, 2}, {3, 1}, {4, 2}, {5, 1}, {6, 2}, {7, 1}, {8, 2}, {2, 1}, {1, 2}, {4, 1}, {3, 2}, {6, 1}, {5, 2}, {8, 1}, {7, 2}};
      std::vector<uint32_t> pairs;
      bool ok = true;
      for (const auto& sl : kSlot) {
        bool gdone = false;
        const auto tab = group_order(w, (sl[0] << 10) | 34, gdone);
        if (!gdone || tab.size() < 2) { ok = false; break; }
        pairs.push_back(tab[size_t(sl[1] - 1)]);
      }
      if (ok) {
        const auto dates = pes::competition::apply_date_mode(t.wc_ko_dates, 0);
        auto km = pes::competition::knockout_matches(pairs, {}, [](uint32_t) { return true; });
        if (std::none_of(km.begin(), km.end(), [](const auto& x) { return x.round == 0x36; })) {
          pes::competition::KnockoutMatch third;
          third.round = 0x36; third.kind = 2; third.slot14 = third.slot18 = pes::competition::kBye;
          km.push_back(third);
        }
        std::vector<uint32_t> recs;
        for (const auto& lm : km) {
          Match m;
          m.reg = 35;
          m.round = int(lm.round);
          for (const auto& d : dates)
            if (uint32_t(d.round) == lm.round && uint32_t(d.flags) == lm.kind) { m.date = table_date(w, d.day); break; }
          m.home = lm.slot14 == pes::competition::kBye ? pes::competition::kInvalidTeamHandle : lm.slot14;
          m.away = lm.slot18 == pes::competition::kBye ? pes::competition::kInvalidTeamHandle : lm.slot18;
          m.rules.leg = 2;
          recs.push_back(add_record(w, m));
        }
        w.reg_teams[35] = pairs;
        file_records(35, recs);
        ++R.knockouts_created;
      }
    }
  }

  // Next season's Libertadores and AFC Champions League, and this season's Club World Cup (probe 45, season 2).
  //  * Calendar event 0x3A (5 December): reg 15's entrants (next_afc), dealt by halves and stored (DrawByRegulation +
  //    StoreEntrants; the live list stays this season's).
  //  * Event 0x39 (12 December): reg 9's 28 clubs stored as built, reg 8's 8 clubs dealt into 4 groups of 2 and stored.
  //  * 31 December (BuildSeason, FillEntrantLists): the stored reg 8 and reg 15 lists are dealt again, then every stored
  //    list becomes the live list; the four playoff ties (children of reg 8, round 0x35, two legs) and the eight AFC
  //    groups are filed with the exe date tables.
  //  * The day the last reg 8 tie is played (February): the 28 stored clubs and the four tie winners (tie order) go
  //    through the pot placement and the eight Libertadores groups are filed.
  //  * 28 November onward until the first match: the Club World Cup (reg 1): the CL winner (the stored reg 1 head),
  //    the AFC winner, the Libertadores winner and entry key 75's club; two semi-finals, then the final and the third
  //    place from their winners and losers.
  // probe 45: lists equal the game's (ml_continental_next); the 31 December deal of reg 8 and the February placement
  // reproduce the log at a generator position (ml_continental_next); reg 15's second deal does not (fidelity probable).
  // shortcuts: the creation days are the calendar events / dates seen, not the game's scheduler; the draw positions in
  // the step are not those of the game (the step's own draws are mostly unmodelled); the Sudamericana holder and other
  // holder rules are not ported.
  {
    auto assoc_of = [&](uint32_t h) { return association_key(w, h); };
    auto event_today = [&](uint16_t ty) {
      if (size_t(w.day) < w.events.size()) for (uint16_t e : w.events[size_t(w.day)]) if (e == ty) return true;
      return false;
    };
    const int month = int(w.date >> 16 & 0xFF), dom = int(w.date >> 24);
    if (event_today(0x3A) && !w.next_entrants.count(15)) {
      auto list = next_afc(w, t);
      if (list.size() == 32) {
        block(Block::KnockoutDraw, 15, [&] { list = pes::competition::deal_halves(list, 4, assoc_of, rng); });
        w.next_entrants[15] = list;
        ++R.next_lists_built;
      }
    }
    if (event_today(0x39) && !w.next_entrants.count(8)) {
      auto nl = next_libertadores(w, t);
      if (nl.groups.size() == 28 && nl.playoff.size() == 8) {
        block(Block::KnockoutDraw, 8, [&] { nl.playoff = pes::competition::deal_by_association(nl.playoff, 4, assoc_of, rng); });
        w.next_entrants[8] = nl.playoff;
        w.next_entrants[9] = nl.groups;
        ++R.next_lists_built;
      }
    }
    // 31 December: the build.
    if (month == 12 && dom == 31 && t.afc_group_dates.size() == 6 && t.lib_playoff_dates.size() == 2) {
      if (!w.next_entrants.count(15)) { auto l = next_afc(w, t); if (l.size() == 32) w.next_entrants[15] = l; }
      if (!w.next_entrants.count(8)) {
        auto nl = next_libertadores(w, t);
        if (nl.groups.size() == 28 && nl.playoff.size() == 8) { w.next_entrants[8] = nl.playoff; w.next_entrants[9] = nl.groups; }
      }
      if (w.next_entrants.count(8) && w.next_entrants.count(15) && w.next_entrants.count(9)) {
        block(Block::KnockoutDraw, 8, [&] { w.next_entrants[8] = pes::competition::deal_by_association(w.next_entrants[8], 4, assoc_of, rng); });
        block(Block::KnockoutDraw, 15, [&] { w.next_entrants[15] = pes::competition::deal_halves(w.next_entrants[15], 4, assoc_of, rng); });
        for (int reg : {8, 9, 15}) w.reg_teams[reg] = w.next_entrants[reg];
        file_records(8, make_playoff(w, w.next_entrants[8], t.lib_playoff_dates));
        file_records(15, make_group_stage(w, 15, w.next_entrants[15], t.afc_group_dates));
        // The stored lists are the next season's and have just become the live ones (FillEntrantLists copies them over, probe 45); the game stores
        // new ones on 5 and 12 December. Keeping them made every later year reuse the 2021 lists (inferred: the clear is how this model renews the
        // 5 / 12 December stores; whether the game empties its store on the copy is not read).
        for (int reg : {8, 9, 15}) w.next_entrants.erase(reg);
        ++R.continental_builds;
      }
    }
    // February: the playoff is over, the Libertadores groups are drawn.
    if (t.lib_group_dates.size() == 6 && w.reg_teams.count(9) && w.reg_teams[9].size() == 28 && w.reg_teams.count(1032)) {
      bool all = true, today_last = false, any = false, groups_exist = false;
      for (const Match& m : w.matches) {
        if (m.reg >= 1024 && (m.reg & 0x3FF) == 9 && has_date(m.date) && day_number(m.date) >= day_number(w.date)) groups_exist = true;
        if (m.reg >= 1024 && (m.reg & 0x3FF) == 8 && has_date(m.date) && day_number(m.date) >= day_number(make_date(w.year, 1, 1))) {
          any = true;
          all = all && (m.played || m.recorded);
          today_last = today_last || (m.played && m.date == w.date);
        }
      }
      if (any && all && today_last && !groups_exist) {
        std::vector<uint32_t> in = w.reg_teams[9], winners;
        for (int k = 1; k <= 4; ++k) {
          const Match* last = nullptr;
          for (const Match& m : w.matches) if (m.reg == ((k << 10) | 8) && (!last || m.record > last->record)) last = &m;
          if (!last) { winners.clear(); break; }
          winners.push_back(tie_winner(*last));
        }
        if (winners.size() == 4) {
          auto rank_of = [&](uint32_t h) {
            const auto it = std::find(w.club_ranking.begin(), w.club_ranking.end(), h);
            return it == w.club_ranking.end() ? 0xFFFFFFFFu : uint32_t(it - w.club_ranking.begin()) + 1;
          };
          // The pot order: clubs not from the playoff by club rank, then the playoff winners by club rank.
          std::vector<uint32_t> sorted = in;
          pes::competition::sort_by_club_rank(sorted, rank_of);
          pes::competition::sort_by_club_rank(winners, rank_of);
          sorted.insert(sorted.end(), winners.begin(), winners.end());
          std::vector<uint32_t> order;
          block(Block::KnockoutDraw, 9, [&] { order = pes::competition::place_by_association(sorted, 8, assoc_of, rng); });
          if (order.size() == 32) {
            w.reg_teams[9] = order;
            file_records(9, make_group_stage(w, 9, order, t.lib_group_dates));
            ++R.continental_builds;
          }
        }
      }
    }
    // Club World Cup: created on the first step from 28 November while the stage does not exist yet.
    if (t.cwc_dates.size() == 6 && w.reg_words.count(1) && ((month == 11 && dom >= 28) || (month == 12 && dom < 16))) {
      bool exists = false;
      for (const Match& m : w.matches) exists = exists || (m.reg == 1 && (m.date & 0xFFFF) == uint32_t(w.year) && (m.date >> 16 & 0xFF) >= 11);
      const auto head = w.reg_teams.find(1);
      const auto k75 = w.entry_keys.find(75);
      if (!exists && head != w.reg_teams.end() && !head->second.empty() && k75 != w.entry_keys.end() && !k75->second.empty()) {
        uint32_t ofc = pes::competition::kInvalidTeamHandle;
        for (const Team& tm : w.teams) if ((tm.handle >> 14) == k75->second[0]) ofc = tm.handle;
        const uint32_t afc = cup_winner(w, 16), lib = cup_winner(w, 10), cl = head->second[0];
        constexpr uint32_t kInv = pes::competition::kInvalidTeamHandle;
        if (afc != kInv && lib != kInv && ofc != kInv) {
          const std::vector<uint32_t> e{cl, afc, lib, ofc};
          drop_regs(w, {1});
          w.reg_teams[1] = e;
          std::vector<uint32_t> recs;
          const struct { int round; uint32_t h, a; } rows[4] = {{0x2E, e[0], e[1]}, {0x2E, e[2], e[3]}, {0x35, kInv, kInv}, {0x36, kInv, kInv}};
          for (const auto& r : rows) {
            Match m;
            m.reg = 1;
            m.round = r.round;
            for (const auto& d : t.cwc_dates) if (d.round == r.round && d.flags == 1) m.date = table_date(w, d.day);
            m.home = r.h;
            m.away = r.a;
            set_rules(w, m, 2);
            recs.push_back(add_record(w, m));
          }
          file_records(1, recs);
          ++R.cwc_created;
        }
      }
    }
    // Club World Cup final and third place: filled from the semi-finals once both are played.
    {
      std::vector<Match*> semis, fin;
      for (Match& m : w.matches) if (m.reg == 1) (m.round == 0x2E ? semis : fin).push_back(&m);
      if (semis.size() == 2 && fin.size() == 2 && semis[0]->played && semis[1]->played &&
          fin[0]->home == pes::competition::kInvalidTeamHandle) {
        uint32_t win[2], lose[2];
        for (int i = 0; i < 2; ++i) {
          win[i] = tie_winner(*semis[size_t(i)]);
          lose[i] = win[i] == semis[size_t(i)]->home ? semis[size_t(i)]->away : semis[size_t(i)]->home;
        }
        std::sort(fin.begin(), fin.end(), [](const Match* a, const Match* b) { return a->round < b->round; });
        fin[0]->home = win[0]; fin[0]->away = win[1];  // round 0x35 the final, 0x36 the third place
        fin[1]->home = lose[0]; fin[1]->away = lose[1];
      }
    }
  }

  // Playoff finals (regs 83, 84): when both ties are decided, the winners fill the final; the better-placed club
  // (the source league's table) hosts the last leg, so the single-leg final's home side and the two-leg final's second leg.
  // probe 40: 83 (3rd v 5th, single) and 84 (5th v 3rd first leg). probable (two finals).
  for (auto [league, po] : {std::pair<int, int>{79, 83}, std::pair<int, int>{80, 84}}) {
    std::vector<Match*> second, fin;
    for (Match& m : w.matches)
      if (m.reg == po) (m.home == pes::competition::kInvalidTeamHandle ? fin : second).push_back(&m);
    std::vector<Match*> legs1;
    for (Match* m : second) if (m->rules.leg == 1) legs1.push_back(m);
    if (fin.empty() || legs1.size() != 2 || !legs1[0]->played || !legs1[1]->played) continue;
    std::vector<uint32_t> win;
    for (Match* m : legs1) win.push_back(tie_winner(*m));
    std::vector<uint32_t> order;  // the source league's final table, best first
    for (const auto& row : reg_table(w, league)) order.push_back(row.team);
    auto rank = [&](uint32_t h) { return std::find(order.begin(), order.end(), h) - order.begin(); };
    const uint32_t better = rank(win[0]) <= rank(win[1]) ? win[0] : win[1], worse = better == win[0] ? win[1] : win[0];
    std::sort(fin.begin(), fin.end(), [](const Match* a, const Match* b) { return a->record < b->record; });
    if (fin.size() == 1) { fin[0]->home = better; fin[0]->away = worse; }
    else { fin[0]->home = worse; fin[0]->away = better; fin[1]->home = better; fin[1]->away = worse; }
  }

  // Fixed knockout brackets (every cup round except the CL/EL draws of regs 4 and 6 (the EL round of 32 is fixed) and the
  // playoff finals of 83 and 84): when every tie of a round is decided, its winners in tie order fill the next round's empty sides in slot
  // order (first legs and single legs; a return leg mirrors its first leg). probe 40 end of season 1: 17 cups with a
  // bye round fill in order, and every later round puts the winner of tie j at slot j (Competition_Knockout_LinkRounds
  // links entry i to i >> 1). confirmed for the slots of season 1's finished cups; the game's own fill code is not read.
  {
    std::map<int, std::map<int, std::vector<Match*>>> ko;  // reg -> round code -> records in record order
    for (Match& m : w.matches)
      if (m.round >= 0x2E && m.reg != 4 && m.reg != 83 && m.reg != 84) ko[m.reg][m.round].push_back(&m);
    auto ties = [](const std::vector<Match*>& ms) {  // first record of each tie and its deciding record
      std::vector<std::pair<Match*, Match*>> t;
      for (size_t k = 0; k < ms.size(); ++k)
        if (ms[k]->rules.leg == 0 && k + 1 < ms.size() && ms[k + 1]->rules.leg == 1) { t.push_back({ms[k], ms[k + 1]}); ++k; }
        else t.push_back({ms[k], ms[k]});
      return t;
    };
    // The third-place match (round 0x36, regulations with +0x304 bit 9: the World Cup, reg 35) takes the two semi-final losers in tie order, not the
    // final's winner: probe 49, reg 35 records 6752 / 6753 (round 0x34) and 6755 (0x36: the home side of the first semi-final against the home side of the
    // second, both losers) of the 2022 tournament. confirmed on that one tournament; the Club World Cup fills the same way (above).
    for (auto& [reg, rounds] : ko) {
      const auto third = rounds.find(0x36), final_round = rounds.find(0x35);
      if (third == rounds.end() || final_round == rounds.begin() || final_round == rounds.end() || third->second.empty()) continue;
      const auto semi = ties(std::prev(final_round)->second);
      Match* tm = third->second[0];
      if (semi.size() != 2 || tm->home != pes::competition::kInvalidTeamHandle) continue;
      bool decided = true;
      for (const auto& [f, l] : semi)
        decided = decided && (l->played || l->recorded) && l->home != pes::competition::kInvalidTeamHandle && l->away != pes::competition::kInvalidTeamHandle;
      if (!decided) continue;
      uint32_t lose[2];
      for (int i = 0; i < 2; ++i) {
        const Match& l = *semi[size_t(i)].second;
        lose[i] = tie_winner(l) == l.home ? l.away : l.home;
      }
      tm->home = lose[0];
      tm->away = lose[1];
      ++R.bracket_fills;
    }
    for (auto& [reg, rounds] : ko)
      for (auto it = rounds.begin(); it != rounds.end() && std::next(it) != rounds.end(); ++it) {
        if (std::next(it)->first == 0x36) continue;  // the third place is filled above, from the semi-finals
        if (reg == 6 && it->first != 0x2E) continue;  // the EL's later rounds are drawn above
        if (reg == 10 || (reg == 16 && it->first == 0x2E)) continue;  // drawn above
        const auto cur = ties(it->second), nxt = ties(std::next(it)->second);
        bool decided = !cur.empty();
        for (const auto& [f, l] : cur)
          decided = decided && (l->played || l->recorded) && l->home != pes::competition::kInvalidTeamHandle &&
                    l->away != pes::competition::kInvalidTeamHandle;
        if (!decided) continue;
        std::vector<uint32_t*> empty;
        for (const auto& [f, l] : nxt)
          for (uint32_t* side : {&f->home, &f->away})
            if (*side == pes::competition::kInvalidTeamHandle) empty.push_back(side);
        if (empty.empty()) continue;
        for (size_t k = 0; k < cur.size() && k < empty.size(); ++k) *empty[k] = tie_winner(*cur[k].second);
        for (const auto& [f, l] : nxt)
          if (l != f) { l->home = f->away; l->away = f->home; }
        ++R.bracket_fills;
      }
  }

  // Season-end draw on the day of calendar event 0x38 (probe 40 day 174): one Random_ShuffleTeams over 16 clubs
  // right after the morale pass, the season chain's reg 2 shuffle. shortcut: the list is not known here, so only
  // the draws are reproduced (Below(n), ..., Below(1) with n = reg 2's row +0x30A); upgrade with the season chain.
  {
    bool ev38 = false;
    if (size_t(w.day) < w.events.size()) for (uint16_t ty : w.events[size_t(w.day)]) ev38 = ev38 || ty == 0x38;
    if (ev38 && w.reg2_teams > 0)
      block(Block::KnockoutDraw, 2, [&] {
        std::vector<uint32_t> placeholder(size_t(w.reg2_teams));
        for (size_t i = 0; i < placeholder.size(); ++i) placeholder[i] = uint32_t(i);
        pes::competition::shuffle_teams(placeholder, rng);
      });
  }

  // Season build's International Champions Cup entrants on the day of calendar event 0x32 (probe 40 day 175,
  // ICC_SelectEntrants 0x141358BD0 read 2026-11-07; checked end to end by icc40.py): fixed picks (reg 4 winner, the
  // user club when it is the reg 4 or reg 10 winner, champions of regs 0x11, 0x13, 0x14, 0x12 outside the reg 4
  // winner's association, the first kind-0x45 club of the ranking table), then the champions of regs 0x15, 0x16,
  // 0x74, 0x76, 0x75, 0x73, 0x1E, 0x85, 0x8D, 0x32 (invalid when the league has no played record, still counted)
  // go through Random_ShuffleTeams and fill, from the back, up to the reg 105 + reg 107 team count; the list is then
  // dealt (ContinentalGroups_DealByAssociation, 2 groups): reg 107 = group 0, reg 105 = group 1.
  // shortcut: association = the league regulation the club has match records in (the game keys it differently);
  // the user-qualification branch for a league champion with regulation +0x304 bits 30-31 == 01 is not ported (its
  // exact meaning is not read). The lists go to World::reg_teams; the groups' fixtures are filed after the transfer
  // area (see below).
  bool icc_new = false;
  {
    bool ev32 = false;
    if (size_t(w.day) < w.events.size()) for (uint16_t ty : w.events[size_t(w.day)]) ev32 = ev32 || ty == 0x32;
    if (ev32) {
      constexpr uint32_t kInv = pes::competition::kInvalidTeamHandle;
      static const int kFixedLeagues[] = {0x11, 0x13, 0x14, 0x12};
      static const int kCand[] = {0x15, 0x16, 0x74, 0x76, 0x75, 0x73, 0x1E, 0x85, 0x8D, 0x32};
      auto has_reg = [&](int id) { for (auto [rid, n] : w.regs) if (rid == id) return true; return false; };
      int n105 = 0, n107 = 0;
      for (auto [id, n] : w.regs) { if (id == 105) n105 = n; if (id == 107) n107 = n; }
      std::vector<int> league_regs(std::begin(kFixedLeagues), std::end(kFixedLeagues));
      for (int c : kCand) league_regs.push_back(c);
      std::map<uint32_t, int> league_of;  // club -> first league regulation it has a record in
      for (int r : league_regs)
        for (const Match& m : w.matches)
          if (m.reg == r) for (uint32_t h : {m.home, m.away}) if (h != kInv) league_of.emplace(h, r);
      auto assoc = [&](uint32_t h) -> int32_t {
        auto it = league_of.find(h);
        return it != league_of.end() ? it->second : int32_t(0x10000 + (h & 0x3FFF));
      };
      const uint32_t cl_winner = cup_winner(w, 4);
      const bool cl_known = cl_winner != kInv;
      std::vector<uint32_t> out;
      auto taken = [&](uint32_t h) { return std::find(out.begin(), out.end(), h) != out.end(); };
      auto add_fixed = [&](uint32_t h) {
        if (h == kInv || taken(h) || (cl_known && h != cl_winner && assoc(h) == assoc(cl_winner))) return;
        out.push_back(h);
      };
      if (cl_known) out.push_back(cl_winner);
      if (const Team* u = w.user_team()) if ((u->handle == cl_winner || u->handle == cup_winner(w, 10)) && !taken(u->handle)) out.push_back(u->handle);
      for (int r : kFixedLeagues) add_fixed(league_champion(w, r));
      for (uint32_t h : w.club_ranking) {
        const Team* t = w.team_of(h);
        if (t && t->kind == 0x45 && !taken(h) && !(cl_known && assoc(h) == assoc(cl_winner))) { out.push_back(h); break; }
      }
      std::vector<uint32_t> cands;
      for (int r : kCand) {
        if (!has_reg(r)) continue;
        const uint32_t h = league_champion(w, r);
        if (h != kInv && (taken(h) || std::find(cands.begin(), cands.end(), h) != cands.end() ||
                          (cl_known && assoc(h) == assoc(cl_winner))))
          continue;
        cands.push_back(h);
      }
      const size_t target = size_t(n105 + n107);
      if (!cands.empty() && target > 0)
        block(Block::KnockoutDraw, 105, [&] {
          pes::competition::shuffle_teams(cands, rng);
          for (size_t i = cands.size(); i-- > 0 && out.size() < target;)
            if (cands[i] != kInv) out.push_back(cands[i]);
          const auto dealt = pes::competition::deal_by_association(out, 2, assoc, rng);
          const size_t half = (dealt.size() + 1) / 2;
          // stored reversed (FINDINGS 2026-11-06: reg 107 = group 0 reversed, reg 105 = group 1 reversed; the fixtures of
          // probe 40 day 175 confirm the order)
          w.reg_teams[107].assign(dealt.rbegin() + long(dealt.size() - half), dealt.rend());
          w.reg_teams[105].assign(dealt.rbegin(), dealt.rbegin() + long(dealt.size() - half));
        });
      icc_new = !cands.empty() && target > 0;
    }
  }

  // 6. Injury countdown.
  for (Player& p : w.players) p.days_out = pes::team::injury_countdown(p.days_out, days);
  // Player_InjuryCountdown's fatigue roll: every club side (team +0x420 & 0x1C000000 clear), every available player
  // below 100 stamina, Below(100) < int(((100 - st) * ((2 - res) * 0.15 + 0.33) + 0.7 - injured * 0.2) * days * 0.01)
  // in float32 -> out for Below(13) + 7 days. probe 38/39/40: roll counts equal the log in 25 of 30 spans.
  {
    // The injured count runs over all teams in order (the decompile never resets it per team): each team adds its
    // injured players before its rolls, each hit adds one.
    std::vector<std::pair<uint32_t, int>> roll;  // player, team-start marker (-1 = not first) and its injured count
    std::vector<size_t> team_start;
    for (const Team& tm : w.teams) {
      if (tm.non_club) continue;
      int injured = 0;
      for (uint32_t idx : tm.roster) injured += w.players[idx].days_out != 0;
      bool first = true;
      for (uint32_t idx : tm.roster)
        if (w.players[idx].days_out == 0 && w.players[idx].stamina < 100) { roll.push_back({idx, first ? injured : -1}); first = false; }
      if (first && injured) roll.push_back({UINT32_MAX, injured});  // a team that only adds to the count
    }
    bool any = false;
    for (auto& r : roll) any = any || r.first != UINT32_MAX;
    if (present(Block::Injury, any)) block(Block::Injury, 0, [&] {
      int total = 0;
      for (auto [idx, add] : roll) {
        if (add > 0) total += add;
        if (idx == UINT32_MAX) continue;
        Player& p = w.players[idx];
        const float f = ((float(100 - p.stamina) * ((2.0f - float(p.injury_res)) * 0.15f + 0.33f) + 0.7f) -
                         float(total) * 0.2f) * float(days) * 0.01f;
        if (int(rng.below(100)) < int(f)) { p.days_out = int(rng.below(13)) + 7; ++R.injuries; ++total; }
      }
    });
  }

  if (found) {
    // 7. Condition pass: user-club stamina recovers first, then the teams of the next date, match-record order.
    for (const Team& tm : w.teams)
      if (tm.user)
        for (uint32_t idx : tm.roster)
          w.players[idx].stamina = pes::team::recover_stamina(w.players[idx].stamina, w.players[idx].field27, days);
    // NationalTeam_DutyStamina: national-team players are at 60 on each duty date (the international calendar's
    // round days) and recover from there; at the pass for date D the duty date is the latest one before D.
    // probe 40: 2346 of 2346 national players in every dump fit. shortcut: ignores the window start
    // (EditData +0x1789474) and the exclusion of the user's match squads; upgrade when a capture needs them.
    set_duty_stamina(w, t, day_of_year(next_date), /*strict=*/true);
    std::vector<uint32_t> handles;
    const Match* user_match = nullptr;
    const Team* ut = w.user_team();
    for (const Match& m : w.matches) {
      if (m.date != next_date) continue;
      handles.push_back(m.home);
      handles.push_back(m.away);
      if (!user_match && ut && (m.home == ut->handle || m.away == ut->handle)) user_match = &m;
    }
    if (!handles.empty()) block(Block::Condition, 0, [&] {
      for (uint32_t h : handles) {
        Team* tm = w.team_of(h);
        if (!tm) continue;
        std::vector<pes::team::ConditionInput> in;
        for (uint32_t idx : tm->roster) in.push_back({w.players[idx].stamina, w.players[idx].field28});
        const auto levels = pes::team::update_team_condition(in, rng);
        for (size_t k = 0; k < levels.size(); ++k) w.players[tm->roster[k]].cond = levels[k];
        ++R.cond_teams;
        R.cond_players += levels.size();
      }
    });

    // ML_UserClub_DailyUpdate (0x14133092E), after the condition pass: the CPU opponent of the user's match on the
    // pass date gets stamina = clamp(field 0x27 - 10 + 3 * days since the player's last played match, 0, 100); a
    // player with no played match keeps his stamina. probe 44 day 218: 35 of 35 opponent players.
    // shortcut: the gate byte EditData +0x1787A4E (also gating the duty stamina) is taken as set.
    if (user_match) {
      const uint32_t opp = user_match->home == ut->handle ? user_match->away : user_match->home;
      if (const Team* o = w.team_of(opp); o && !o->user)
        for (uint32_t idx : o->roster) {
          Player& p = w.players[idx];
          if (!p.last_played || day_number(p.last_played) >= day_number(next_date)) continue;
          const int64_t v = p.field27 - 10 + 3 * (day_number(next_date) - day_number(p.last_played));
          p.stamina = int(v < 0 ? 0 : v > 100 ? 100 : v);
        }
    }

    // 8. Condition boost for the user club on its match day.
    if (user_match && user_match->reg != kNoUserPassReg && present(Block::Boost, true)) {
      Team* u = w.team_of(ut->handle);
      const uint32_t opp = user_match->home == u->handle ? user_match->away : user_match->home;
      R.boost_derby = pes::competition::rival_eligible(t.rivals, u->handle, opp);
      std::vector<pes::team::BoostPlayer> squad;
      for (size_t k = 0; k < u->roster.size(); ++k) {
        const auto& d = w.dev[u->roster[k]];
        const bool known = d.phase > 0 && d.phase < 23;
        pes::team::BoostPlayer b;
        b.phase_class = known ? t.boost.cls[size_t(d.phase)] : 0;
        b.devcat6 = d.phase >= 0 && d.phase < 23 && t.dev.phase_category[size_t(d.phase)] == 6;
        if (known)
          for (int tr : t.boost.traits[size_t(d.phase)]) { b.trait10 |= tr == 10; b.trait14 |= tr == 14; }
        b.bucket = d.bucket;
        b.in_xi = slot_of(*u, k) < 11;
        b.level = w.players[u->roster[k]].cond;
        squad.push_back(b);
      }
      block(Block::Boost, 0, [&] { R.boost_raises = pes::team::apply_condition_boost(squad, R.boost_derby, rng); });
      for (size_t k = 0; k < squad.size(); ++k) w.players[u->roster[k]].cond = squad[k].level;
    }
    // 0x14154F670 (from 0x1415251E0): one unconditional Below(100) when the pass date holds the user club's match,
    // any competition (probe 38 days 74, 76, 83; probe 40 days 176, 178). shortcut: draw only, the rest not read.
    if (user_match) block(Block::UserMatchRoll, 0, [&] { rng.below(100); });
  }

  // 8b. The step into a new calendar year: every player record in use gets age + 1 and +0x13C bits 4 and 5 cleared,
  // before the player-event roll (probe 45 dump 20 -> edit45_se8, 1 January: 17,289 of 17,289 records in use,
  // 0 of 7,712 unused; bits cleared on 1,983 of 1,983). Code not found. probable.
  if (((found ? next_date : date_from_day_number_impl(today + 1)) & 0xFFFF) != (w.date & 0xFFFF)) {
    // Contracts, the retirement flag and the winter moves see the ages before the ageing.
    block(Block::WinterSwitch, 0, [&] { run_winter_switch(w, t, rng, int((found ? next_date : date_from_day_number_impl(today + 1)) & 0xFFFF)); });
    for (size_t i = 0; i < w.players.size() && i < w.dev.size(); ++i)
      if (w.dev[i].present) { ++w.players[i].age; w.players[i].w13c &= ~0x30u; }
    block(Block::WinterDevelopment, 0, [&] { winter_development(w, t, rng); });
    // The season events due on day 0 (include table keys 1, 2 and 4: calendar-year leagues, the Libertadores and AFC
    // families) rebuild their regulations: ResetRegulation (0x141363040, from FillEntrantLists) frees every match record
    // of each. probe 45 dump 20 -> edit45_se8: all 3,194 records of the 45 listed regulations that hold records are gone,
    // none of the 2021-22 regulations (key 0, 3, 5 ...) lose one. edit45_se8 is a snapshot in the middle of the step; the
    // SetEntrants log of the same step and the dump of 21 February 2022 hold the new lists and records (the build below).
    const int new_year = int((found ? next_date : date_from_day_number_impl(today + 1)) & 0xFFFF);
    if (!t.year_turn_regs.empty()) {
      // The continental families' old-year records go here (the 31 December builds of regs 8 / 15, dated in the new year, stay); the build frees the
      // other regulations itself, after it has read their final tables.
      std::vector<int> continental;
      for (int r : t.year_turn_regs) if ((r & 0x3FF) == 8 || (r & 0x3FF) == 9 || (r & 0x3FF) == 15) continental.push_back(r);
      drop_regs(w, continental, new_year);
      block(Block::Filing, 0, [&] {
        const auto keys = season_team_keys(w, t);
        run_year_build(w, t, new_year, rng, &keys);
      });
    }
  }

  // 9. The daily player-event roll (PlayerEvent_DailyStep_ML). Roll date = the step's end date. Without hooks the
  // block draws nothing (the pending-event list and manager lists it needs are not in EditData).
  if (present(Block::Transfer, true))
    block(Block::Transfer, 0, [&] {
      const Team* ut = w.user_team();
      if (!opt.player_events || !ut) return;
      PlayerEventDay pd;
      pd.today = next_date;
      pd.event_date = w.event_first;
      if (const int d = day_of_year(next_date); d >= 0 && d < int(w.events.size()))
        for (uint16_t ty : w.events[size_t(d)]) pd.today_has_event_5_or_8 = pd.today_has_event_5_or_8 || ty == 5 || ty == 8;
      if (const int d = day_of_year(next_date) - 1; d >= 0 && d < int(w.events.size()))
        for (uint16_t ty : w.events[size_t(d)]) pd.yesterday_has_event_5_or_8 = pd.yesterday_has_event_5_or_8 || ty == 5 || ty == 8;
      R.player_events = roll_player_events(player_event_candidates(w), t.pe, pd, *opt.player_events, [&](uint32_t n) { return rng.below(n); });
    });

  // The ICC groups' fixtures (regs 105 and 107, 4 clubs, one round robin on date case 34), filed right after the
  // transfer area on the day of event 0x32 (probe 40 day 175: records 6011-6022, 3 draws each). Same builder as the
  // setup-time leagues (league_round_table / league_matches), lowest free record indices.
  if (icc_new && t.icc_dates.size() == 3) {
    // The previous season's fixtures of both regulations are replaced: their record slots are free again (probe 40:
    // the dump before holds 2020 records 6011-6022, the dump after the new ones in the same slots).
    for (const Match& m : w.matches)
      if (m.reg == 105 || m.reg == 107)
        for (auto& day : w.day_matches) day.erase(std::remove(day.begin(), day.end(), int(m.record)), day.end());
    w.matches.erase(std::remove_if(w.matches.begin(), w.matches.end(), [](const Match& m) { return m.reg == 105 || m.reg == 107; }), w.matches.end());
    std::set<uint32_t> used;
    for (const Match& m : w.matches) used.insert(m.record);
    uint32_t next_rec = 0;
    std::vector<uint32_t> recs;
    for (int id : {105, 107}) {
      const auto rw = w.reg_words.find(id);
      const auto tl = w.reg_teams.find(id);
      if (rw == w.reg_words.end() || tl == w.reg_teams.end() || tl->second.size() < 2) continue;
      const auto table = pes::competition::league_round_table(uint32_t(tl->second.size()), rw->second.w308 >> 29, false);
      for (const auto& lm : pes::competition::league_matches(table, tl->second)) {
        while (used.count(next_rec)) ++next_rec;
        used.insert(next_rec);
        Match m;
        m.record = next_rec;
        m.reg = id;
        m.round = int(lm.round);
        if (const int day = pes::competition::match_day(t.icc_dates, lm.round); day >= 0)
          m.date = date_from_day_number(day_number(make_date(w.year + (w.day >= 180 && day < 180), 1, 1)) + day);
        m.home = lm.slot14;
        m.away = lm.slot18;
        m.rules.leg = 2;
        w.matches.push_back(m);
        recs.push_back(m.record);
        const int doy = day_of_year(m.date);
        if (has_date(m.date) && doy >= 0 && size_t(doy) < w.day_matches.size()) {
          auto& day = w.day_matches[size_t(doy)];
          day.insert(std::upper_bound(day.begin(), day.end(), int(m.record)), int(m.record));
        }
      }
    }
    std::sort(w.matches.begin(), w.matches.end(), [](const Match& a, const Match& b) { return a.record < b.record; });
    if (!recs.empty()) file_records(105, recs);
  }

  // Reg 106 (4 clubs, one round robin; 6 records): season event 7 (day 360 = 27 December) runs FUN_141357AD0 (0x141357AD0,
  // read) for it: ResetRegulation frees its records and FillEntrantLists files the next edition's fixtures, so the lowest-free
  // allocation lands in the same slots. Probe 45 dump 16 -> 17: records 7011 to 7016 were the 2 / 5 / 8 January 2021 matches
  // (played) and are now unplayed 2 / 5 / 8 January 2022 matches in the same slots, same regulation words, list rewritten.
  // The date rows are the three at 0x14298E788. probable (slots, dates, rounds). The new club list is picked by pick_reg106
  // (FUN_1413598c0 on the event type 0x34 day, 26 December; 0x141357AD0 only stores it): probe 45 gives the game's four clubs
  // in order. shortcut: the pick uses the state at the step start, the game's runs on 26 December.
  if (t.xmas_dates.size() == 3 && w.reg_words.count(106) && w.reg_teams.count(106) && w.reg_teams[106].size() == 4) {
    const uint32_t nd = found ? next_date : date_from_day_number_impl(today + 1);
    const int64_t d27 = day_number(make_date(int(nd & 0xFFFF), 12, 27));
    if (day_number(w.date) < d27 && day_number(nd) >= d27) {
      drop_regs(w, {106});
      {
        // The new club list: FUN_1413598c0 at the event type 0x34 day (26 December), see pick_reg106.
        pes::competition::Reg106Input in;
        if (const Team* u = w.user_team()) in.user = u->handle;
        const Match* final10 = nullptr;
        for (const Match& m : w.matches) if (m.reg == 10 && (!final10 || m.round > final10->round)) final10 = &m;
        if (final10 && (final10->played || final10->recorded)) in.cup_winner = tie_winner(*final10);
        for (int lg : {29, 67, 161, 120, 162, 167, 52}) {
          const auto tb = reg_table(w, lg);
          in.champions.push_back(tb.empty() ? pes::competition::kInvalidTeamHandle : tb[0].team);
        }
        in.association = [&](uint32_t h) { const Team* tm = w.team_of(h); return tm ? int32_t(tm->country) : -1; };
        in.rank = [&](uint32_t h) {
          const auto it = std::find_if(w.club_ranking.begin(), w.club_ranking.end(), [&](uint32_t x) { return x >> 14 == h >> 14; });
          return uint32_t(it - w.club_ranking.begin());
        };
        const auto picked = pes::competition::pick_reg106(in);
        if (picked.size() == 4) w.reg_teams[106] = picked;
      }
      std::vector<uint32_t> recs;
      const auto table = pes::competition::league_round_table(4, w.reg_words[106].w308 >> 29, false);
      for (const auto& lm : pes::competition::league_matches(table, w.reg_teams[106])) {
        Match m;
        m.reg = 106;
        m.round = int(lm.round);
        for (const auto& d : t.xmas_dates) if (d.round == m.round) m.date = date_from_day_number(day_number(make_date(int(nd & 0xFFFF) + 1, 1, 1)) + d.day);
        m.home = lm.slot14;
        m.away = lm.slot18;
        m.rules.leg = 2;
        recs.push_back(add_record(w, m));
      }
      file_records(106, recs);
    }
  }

  // Reg 108 (one match, round 53, 27 June; season event 8, day 114 = 25 April): step 8 of RunMLSteps = FUN_141361880 (0x141361880,
  // read) runs when calendar event type 0x36 is on the day. In the Master League mode (0x13) it needs the winner X of the Club
  // World Cup final (reg 1, round 53: FUN_14151B3E0 case "cup") to be the user's club; FUN_141361970 (read) then stores
  // [X, the club with team id 5129 (0x5024000)] as reg 108's entrants and FillEntrantLists files the match: the old record is
  // freed, the new one takes the lowest free slot. Probe 42 dump 3 -> 4 (18 March -> 27 June 2021): list [103, 5129], record
  // 10239 (slots 10209 to 10238 were taken by regs 135 and 136 on 12 April), round 53, 27 June, leg 2. probable.
  // shortcut: the mode-0x14 branch (any X) and a cup final that is not recorded are not modelled.
  if (t.reg108_dates.size() == 1 && w.reg_words.count(108)) {
    const uint32_t nd = found ? next_date : date_from_day_number_impl(today + 1);
    const int ny = int(nd & 0xFFFF);
    const int64_t d114 = day_number(make_date(ny, 1, 1)) + 114;
    const int doy = 114;
    if (day_number(w.date) < d114 && day_number(nd) >= d114 && size_t(doy) < w.events.size() &&
        std::find(w.events[size_t(doy)].begin(), w.events[size_t(doy)].end(), uint16_t(54)) != w.events[size_t(doy)].end()) {
      uint32_t x = pes::competition::kInvalidTeamHandle, other = pes::competition::kInvalidTeamHandle;
      for (const Match& m : w.matches) if (m.reg == 1 && m.round == 53 && (m.played || m.recorded)) x = tie_winner(m);
      for (const Team& tm : w.teams) if ((tm.handle >> 14) == 5129) other = tm.handle;
      const Team* xt = x != pes::competition::kInvalidTeamHandle ? w.team_of(x) : nullptr;
      if (xt && xt->user && other != pes::competition::kInvalidTeamHandle) {
        drop_regs(w, {108});
        w.reg_teams[108] = {x, other};
        Match m;
        m.reg = 108;
        m.round = t.reg108_dates[0].round;
        m.date = date_from_day_number(day_number(make_date(ny, 1, 1)) + t.reg108_dates[0].day);
        m.home = x;
        m.away = other;
        m.rules.leg = 2;
        const uint32_t rec = add_record(w, m);
        file_records(108, {rec});
      }
    }
  }

  // World Cup qualifiers (regs 36 to 40, include key 11, event day 216 of 2020, 2024, 2028 ...): the entrants are picked by national ranking from the
  // entry keys, drawn into groups and filed (build_wc_qualifiers, season_build.h). The step before 2021 is not in any capture; the build is checked
  // against the 2021 lists and records of probe 38 (ml_wc_qual).
  if (t.date_cases.count(12) && t.include_regs.count(11)) {
    const uint32_t nd = found ? next_date : date_from_day_number_impl(today + 1);
    const int ny = int(nd & 0xFFFF);
    const int64_t d5 = day_number(make_date(ny, 8, 5));
    if ((ny & 3) == 0 && day_number(w.date) < d5 && day_number(nd) >= d5 && w.reg_words.count(36))
      block(Block::Filing, 36, [&] { build_wc_qualifiers(w, t, ny, rng); });
  }

  // World Cup group stage (reg 34, children (k << 10) | 34): season event 10 (day 216 = 5 August, year low bits 1: 2021, 2025 ...)
  // runs FUN_14135D830 (0x14135D830, read): the first N of every child group of regs 36 to 40 (N = child +0x304 bits 20-23)
  // goes to DrawByRegulation(0x22) = Competition_WorldCup_Draw 0x14155B160 (ported: pes::competition::draw_world_cup) and
  // is stored as reg 34's entrants. Probe 43 dump 3 -> 4 (4 -> 5 August 2021): the 32 entrants equal the top N of the
  // qualifier tables in 32 of 32, the 8 groups hold 4, and 48 records (6 per group, three league rounds on the dates of
  // 0x14298E288, in 2022) fill the lowest free slots. probable (set and records); the pots and the one-per-pot group shape equal
  // probes 43 and 44; the shuffled order is random in both (own generator copy).
  if (t.wc_dates.size() == 3) {
    const uint32_t nd = found ? next_date : date_from_day_number_impl(today + 1);
    const int ny = int(nd & 0xFFFF);
    const int64_t d5 = day_number(make_date(ny, 8, 5));
    const bool wc_day = (ny & 3) == 1 && day_number(w.date) < d5 && day_number(nd) >= d5 && w.reg_words.count(34);
    // The previous tournament's records and lists go first: FillEntrantLists runs ResetRegulation on every regulation of include key 10 (regs 34, its
    // eight children and 35; probable, the same mechanism as the 1 January purge; no capture has an earlier tournament on 5 August, probe 43/44 had none).
    if (wc_day) free_include_key(w, t, 10);
    bool done = false;
    for (const Match& m : w.matches) done = done || m.reg == 34 || (m.reg >= 1024 && (m.reg & 0x3FF) == 34);
    if (wc_day && !done) {
      std::vector<uint32_t> in;
      for (int parent = 36; parent <= 40; ++parent)
        for (const auto& [id, rw] : w.reg_words) {
          if (rw.w76 != parent) continue;
          const auto table = reg_table(w, id);
          for (size_t k = 0; k < table.size() && k < (rw.w304 >> 20 & 0xF); ++k) in.push_back(table[k].team);
        }
      if (in.size() == 32) {
        // Own copy of the generator: the game's draws here are not modelled in the stream, and the free-run tests are sensitive to it.
        Xorshift128 wc_rng = rng;
        if (opt.world_cup_state) wc_rng.s = *opt.world_cup_state;
        block(Block::KnockoutDraw, 34, [&] {
          // Competition_WorldCup_Draw: confederation lists = the child groups of regs 36, 39, 40, 37, 38.
          std::array<std::vector<uint32_t>, 5> confed;
          static constexpr int kParents[5] = {36, 39, 40, 37, 38};
          for (size_t c = 0; c < 5; ++c)
            for (const auto& [id, rw] : w.reg_words)
              if (rw.w76 == kParents[c])
                if (const auto lt = w.reg_teams.find(id); lt != w.reg_teams.end()) confed[c].insert(confed[c].end(), lt->second.begin(), lt->second.end());
          const auto key = [&](uint32_t h) -> uint32_t {
            for (const auto& [th, r] : w.nation_ranking) if (th == h) return r;
            return 0xFFFFFFFFu;
          };
          in = pes::competition::draw_world_cup(in, confed, key, wc_rng);
        });
        w.reg_teams[34] = in;
        std::vector<uint32_t> recs;
        // Group pattern (slots of the group list), measured on the 8 groups of probe 43 dump 4; not the league builder's.
        static constexpr int kPattern[3][2][2] = {{{0, 1}, {2, 3}}, {{0, 2}, {3, 1}}, {{3, 0}, {1, 2}}};
        for (int k = 1; k <= 8; ++k) {
          const int id = (k << 10) | 34;
          const std::vector<uint32_t> grp(in.begin() + 4 * (k - 1), in.begin() + 4 * k);
          w.reg_teams[id] = grp;
          for (int round = 0; round < 3; ++round)
            for (const auto& pr : kPattern[round]) {
              Match m;
              m.reg = id;
              m.round = round;
              for (const auto& d : t.wc_dates) if (d.round == round) m.date = date_from_day_number(day_number(make_date(ny + 1, 1, 1)) + d.day);
              m.home = grp[size_t(pr[0])];
              m.away = grp[size_t(pr[1])];
              m.rules.leg = 2;
              recs.push_back(add_record(w, m));
            }
        }
        block(Block::Filing, 34, [&] {
          for (uint32_t r : recs)
            for (auto it = w.matches.rbegin(); it != w.matches.rend(); ++it)
              if (it->record == r) { file_match(w, t, *it, wc_rng); break; }
        });
      }
    }
  }

  // The user club's per-match income, owner reward and stage prizes (ML_Finance_DailyUpdate runs with the date the step
  // starts from: the 27 June owner reward of probe 40 appears in the 26 -> 27 June step, event 0x20 on day 176).
  if (w.finance.loaded) settle_user_finance(w, t, w.day);
  const uint32_t old_month = w.date >> 16 & 0xFF;
  const uint32_t old_date = w.date;
  w.date = found ? next_date : date_from_day_number_impl(today + 1);
  // The winter window: 2 to 31 January, one day at a time over the days this step passes (probe 51: deals every day from 1 to 31 January, none after; the day-1 step is
  // run_winter_switch). The step that ends in January never skips a day of the window.
  for (int64_t d = day_number(old_date) + 1; d <= day_number(w.date); ++d) {
    const uint32_t dd = date_from_day_number(d);
    if ((dd >> 16 & 0xFF) == 1 && (dd >> 24) >= 2) block(Block::WinterWindow, dd >> 24, [&] { run_winter_window_day(w, t, int(dd >> 24), rng); });
  }
  // Monthly settlement (ML_Finance_DailyUpdate -> 0x14133C7E0) when the step reaches a new month: item 5 gains the
  // user squad's Finance monthly income (0x14153A010), every pending item goes to its budget and is reset, the
  // transfer budget is snapshotted and the wage headroom stored. probe 40/42/43: transfer budget exact on 3 of 3
  // replayed month starts. shortcut: item 0's scaling (FUN_14153BFF0, read: 1 + 0.1 x lineup appearances of trait-9 players
  // this month; ported below, unverified), the pending expense (+0x16EF2B4, always 0 in 117 dumps; ported, unverified) and the
  // wages of loanees and pending signings in the headroom are not modelled; prize money is credit_user_result.
  // Contract expiry: on 1 September every club player whose contract ends in August of this year leaves his club
  // (probe 43: 151 of 151 still unrenewed on 30 August are clubless on 1 September, contract 0xFFFF); assumed the
  // same on 1 February for January contracts (no winter capture).
  if ((w.date >> 16 & 0xFF) != old_month && ((w.date >> 16 & 0xFF) == 9 || (w.date >> 16 & 0xFF) == 2)) {
    const int month = (w.date >> 16 & 0xFF) == 9 ? 8 : 1;
    for (Team& tm : w.teams) {
      if (tm.kind == 0 || tm.non_club) continue;
      const std::vector<uint32_t> before = tm.roster;
      for (uint32_t idx : before) {
        Player& p = w.players[idx];
        if (p.contract_year == w.year && p.contract_month == month) { p.contract_year = 0; p.contract_month = 0; ++R.contracts_released; roster_remove(w, tm, idx); }
      }
    }
  }
  // User squad morale at the month turn (probe 43 1 September, probe 45 1 December and 1 January; the code was not found, so a
  // fit of 100 player-steps): a player with no appearance in the user's matches of the month ends loses min(morale, 6 up to age
  // 25, 7 above) (all 55 zero-appearance cases but 4 at 8), one who played every match gains 3, and the rest by share of the
  // matches played. guess for the shares (16 cases, spread +-2): >= 0.9 +3, >= 0.7 +1, >= 0.5 -1, >= 0.15 -2, else -4.
  if (opt.user_match_morale && (w.date >> 16 & 0xFF) != old_month)
    if (const Team* u = w.user_team()) {
      int nm = 0;
      std::map<uint32_t, int> apps;
      for (const Match& m : w.matches) {
        if (!has_date(m.date) || (m.date >> 16 & 0xFF) != old_month || (m.date & 0xFFFF) != (old_date & 0xFFFF) || !(m.played || m.recorded)) continue;
        const int side = m.home == u->handle ? 0 : m.away == u->handle ? 1 : -1;
        if (side < 0) continue;
        ++nm;
        for (uint32_t idx : m.lineup[side]) ++apps[idx];
      }
      if (nm > 0)
        for (uint32_t idx : u->roster) {
          Player& p = w.players[idx];
          const int a = apps.count(idx) ? apps[idx] : 0;
          const double share = double(a) / nm;
          int d = a == 0 ? -std::min(p.morale, p.age <= 25 ? 6 : 7) : share >= 0.9 ? 3 : share >= 0.7 ? 1 : share >= 0.5 ? -1 : share >= 0.15 ? -2 : -4;
          p.morale = std::clamp(p.morale + d, 0, 100);
          p.w13c = (p.w13c & ~(0x7Fu << 18)) | uint32_t(p.morale) << 18;
        }
    }
  w.finance.month_settled = false;
  if (w.finance.loaded && (w.date >> 16 & 0xFF) != old_month && t.finance.complete())
    if (const Team* u = w.user_team()) {
      auto& f = w.finance;
      int64_t sum = 0, wages = 0;
      for (uint32_t idx : u->roster) {
        sum += player_monthly_income(t.finance, w.dev[idx].phase, w.dev[idx].bucket, w.players[idx].f13c, w.players[idx].wage);
        wages += w.players[idx].wage;
      }
      f.month_settled = true;
      f.month_income = sum;
      f.month_wages = wages;
      f.items[5] = finance_clamp(int64_t(f.items[5]) + finance_clamp(sum));
      // Finance_GateScale (0x14153BFF0, read in part): item 0 x (1 + 0.1 x appearances of the squad's trait-9 players in the
      // user's matches of the month that ends). The dumps' squads hold no trait-9 player, so the factor was always 1.
      // shortcut: the appearance count is the number of (match, played XI player) pairs; its exact rule is unverified.
      if (f.items[0] != 0 && t.boost.complete()) {
        int n = 0;
        for (const Match& m : w.matches) {
          if (!(m.home == u->handle || m.away == u->handle) || !has_date(m.date)) continue;
          if ((m.date >> 16 & 0xFF) != old_month || (m.date & 0xFFFF) != (old_date & 0xFFFF)) continue;
          for (const auto& side : m.lineup)
            for (uint32_t idx : side) {
              const int ph = w.dev[idx].phase;
              if (ph <= 0 || ph >= 23 || !std::count(u->roster.begin(), u->roster.end(), idx)) continue;
              for (int tr : t.boost.traits[size_t(ph)]) if (tr == 9) { ++n; break; }
            }
        }
        if (n) f.items[0] = finance_clamp(int64_t(float(f.items[0]) * (1.0f + 0.1f * float(n))));
      }
      for (size_t i = 0; i < 6; ++i) {
        if (!f.items[i]) continue;
        int32_t& b = f.dest[i] == 0 ? f.transfer : f.wage;
        b = int32_t(std::clamp<int64_t>(int64_t(b) + finance_clamp(f.items[i]), INT32_MIN, INT32_MAX));
        f.items[i] = 0;
      }
      // Pending expense (transfer fees paid out): taken from the budget in expense_dest, then the month's slot is cleared by
      // Finance_MonthRollover (0x14133C3D0, schedule 1 of the row at 0x142989D88).
      if (f.expense != 0 && (f.expense_dest == 0 || f.expense_dest == 1)) {
        int32_t& b = f.expense_dest == 0 ? f.transfer : f.wage;
        b = int32_t(std::clamp<int64_t>(int64_t(b) - finance_clamp(f.expense), INT32_MIN, INT32_MAX));
      }
      f.expense = 0;
      f.transfer_snapshot = f.transfer;
      f.headroom = int32_t(std::clamp<int64_t>(int64_t(f.wage) - wages, INT32_MIN, INT32_MAX));
    }
  // Item 1 accrues once per step, after the settlement, from the squad and popularity counter as they stand at the end
  // of the step (probe 42/43/44: 86 of 86 non-month-turn steps exact; 1 Sep shows 152 left after 4805 was paid;
  // FUN_14133D5A0 from ML_DayStep_Outer). shortcut: the 2.0 / 0.5 term of the star player or named side is taken as 1.0.
  // The popularity counter is recomputed from the squad's +0x13C factors every step (ML_DayStep_Outer 0x141300D72).
  if (w.finance.loaded)
    if (const Team* u = w.user_team()) {
      std::vector<uint32_t> fs;
      for (uint32_t idx : u->roster) fs.push_back(w.players[idx].f13c);
      w.finance.fans = fan_counter(w.finance.has_rank, w.finance.rank_byte, std::move(fs));
    }
  if (w.finance.loaded)
    if (const Team* u = w.user_team()) {
      int64_t total = 0;
      for (uint32_t idx : u->roster) total += player_step_income(w.finance.fans, w.players[idx].f13c, w.finance.level);
      const int32_t add = step_income_to_item(int32_t(total));
      w.finance.step_add = add > 0 ? add : 0;
      if (add > 0) w.finance.items[1] = int32_t(std::clamp<int64_t>(int64_t(w.finance.items[1]) + add, INT32_MIN, INT32_MAX));
    }
  w.day = day_of_year(w.date);
  w.year = int(w.date & 0xFFFF);
  R.day_after = w.day;
  R.date_after = w.date;
}

namespace {

constexpr int kAbilityIds[pes::team::kDevAbilities] = {0xE, 0xF, 0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18, 0x19, 0x1A,
                                                       0x1B, 0x1C, 0x1D, 0x1E, 0x1F, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27};

pes::team::DevPlayer to_dev(const World& w, uint32_t idx) {
  pes::team::DevPlayer d;
  d.age = w.players[idx].age;
  d.regpos = w.dev[idx].f[0];
  for (size_t i = 0; i < d.ability.size(); ++i) d.ability[i] = w.dev[idx].f[size_t(kAbilityIds[i])];
  return d;
}
void from_dev(World& w, uint32_t idx, const pes::team::DevPlayer& d) {
  w.dev[idx].f[0] = d.regpos;
  for (size_t i = 0; i < d.ability.size(); ++i) w.dev[idx].f[size_t(kAbilityIds[i])] = d.ability[i];
}
int rating_of(const World& w, uint32_t idx, const MlTables& t) {
  std::array<int32_t, pes::team::kGetters> g;
  std::copy_n(w.dev[idx].f.begin(), g.size(), g.begin());
  return pes::team::player_rating(g, t.rating);
}

// Club view for the transfer model: the sides that play as clubs (is_club_team: not national or special sides, not the exhibition sides, whose
// squads are club players on loan to them), ratings from the squad's player ratings.
pes::transfer::World transfer_world(const World& w, const MlTables& t) {
  pes::transfer::World tw;
  tw.use_budgets = w.cpu_club_budgets;
  tw.next_player_id = uint32_t(w.players.size());
  // The season starts in July: a date from June on belongs to the year's season (the 1 July switch and the preseason), earlier months to the previous year's.
  tw.season_year = int(w.date >> 16 & 0xFF) >= 6 ? int(w.date & 0xFFFF) : int(w.date & 0xFFFF) - 1;
  std::vector<uint8_t> rostered(w.players.size(), 0);
  // Players on loan, counted once each at the club that owns them (Club::loaned_out): held by a club, with a loan end, owned by another club.
  std::vector<int> loaned_out(w.teams.size(), 0);
  for (size_t i = 0; i < w.teams.size(); ++i) {
    if (!is_club_team(w.teams[i])) continue;
    for (uint32_t idx : w.teams[i].roster) {
      if (rostered[idx]) continue;
      rostered[idx] = 1;
      const Player& p = w.players[idx];
      const size_t owner = p.loan_owner & 0x3FFF;
      if (p.loan_end && owner < w.teams.size() && owner != i && w.teams[owner].handle == p.loan_owner && is_club_team(w.teams[owner])) ++loaned_out[owner];
    }
  }
  std::fill(rostered.begin(), rostered.end(), 0);
  for (size_t i = 0; i < w.teams.size(); ++i) {
    const Team& tm = w.teams[i];
    if (!is_club_team(tm)) continue;
    for (uint32_t idx : tm.roster) rostered[idx] = 1;
    if (tm.roster.empty() || tm.user) continue;  // the user's club buys and sells by the user's decisions
    pes::transfer::Club c;
    c.id = uint32_t(i);
    c.tier = tm.tier;
    c.budget = tm.cpu_budget;
    c.loaned_out = loaned_out[i];
    std::vector<uint8_t> r;
    for (uint32_t idx : tm.roster) {
      const int v = rating_of(w, idx, t);
      r.push_back(uint8_t(v));
      c.squad.push_back({idx, v, w.players[idx].age, int(w.players[idx].f14a & 6), w.players[idx].contract_year, int(pes::transfer::pos_group(w.dev[idx].f[0])), w.players[idx].loan_end != 0, w.players[idx].wage});
    }
    c.rating = pes::team::team_rating(r);
    tw.clubs.push_back(std::move(c));
  }
  // The free pool: records in use that no club holds, other than the youth pool (state 3), the players the game retires at the next switch
  // (flag bit 26; state 4 is what a flagged player was left as) and a loaned player's record.
  for (size_t idx = 0; idx < w.players.size(); ++idx) {
    const Player& p = w.players[idx];
    const int state = int(p.w13c & 0xF);
    if (rostered[idx] || !w.dev[idx].present || state == 3 || state == 4 || (p.w13c >> 26 & 1) || p.loan_end) continue;
    tw.pool.push_back({uint32_t(idx), rating_of(w, uint32_t(idx), t), p.age, 0, 0, int(pes::transfer::pos_group(w.dev[idx].f[0]))});
  }
  return tw;
}

// mark: summer-window deals set +0x13C bits 4 and 5 on the mover (probe 43: 41 of 41, 34 of 34, 51 of 51 movers; probe 47 preseason: 22 of 22, 28 of 28,
// 40 of 40, 36 of 36). The 1 January moves do not (probe 45: 27 of 509 movers).
int32_t wage_rule(const World& w, uint32_t idx, int rating, int32_t team);
// The month a contract signed at club `team` ends in: 1 (31 January) when most of its players' contracts do, else 8 (31 August). The game's calendar is the club's league's; this is the
// proxy the switch's regens already use (515 of 515 on probe 48). Dumps: of the movers of the July and August 2021 windows 147 of 487 permanent (30 percent), 75 of 238 loans and 64 of 159 free
// signings (40 percent) hold a month-1 contract; the regens placed on 1 January 2023 406 of 435, on 1 July 2022 30 of 496; club players with a month-1 contract 6,356 (June 2021), 6,319 (July 2022), 6,442 (Jan 2023).
int club_contract_month(const World& w, uint32_t team) {
  size_t winter = 0, total = 0;
  for (uint32_t o : w.teams[team].roster) {
    const Player& q = w.players[o];
    if (!q.contract_year) continue;
    ++total;
    winter += q.contract_month == 1;
  }
  return total && 2 * winter > total ? 1 : 8;
}
// The model's budgets live in the world between calls (transfer_world rebuilds the model's view each time).
void store_budgets(World& w, const pes::transfer::World& tw) {
  for (const auto& c : tw.clubs) w.teams[c.id].cpu_budget = c.budget;
}
size_t apply_deals(World& w, const MlTables& t, const std::vector<pes::transfer::Deal>& deals, bool mark = true) {
  for (const auto& d : deals) {
    if (d.from >= 0) {
      roster_remove(w, w.teams[size_t(d.from)], d.player);
    }
    roster_add(w, w.teams[d.to], d.player);
    Player& pl = w.players[d.player];
    if (d.kind == pes::transfer::DealKind::Free) {  // a free agent signs: placed (state 0)
      pl.w13c &= ~0xFu;
      w.dev[d.player].state = 0;
    }
    // A permanent move or a free signing sets the wage by the wage rule at the new club; a loan keeps it (probe 42, 8 July to 8 August 2021: 457 of 487
    // permanent movers hold the rule's value at the new club and the other 30 held it already, 0 of 238 loanees changed; free signings 148 of 159 changed to it
    // and the rest held it; probe 51, 2 to 29 January 2023: 186 of 214 and 71 of 72 equal it, 0 of 181 loanees changed).
    if ((d.kind == pes::transfer::DealKind::Free || d.kind == pes::transfer::DealKind::Perm) && t.rating.complete())
      pl.wage = wage_rule(w, d.player, rating_of(w, d.player, t), int32_t(d.to));
    if (mark) pl.w13c |= 0x30u;
    pl.f14a &= ~6u;  // a deal ends the listing (probe 42: 24 of 24 listed movers)
    if (d.kind != pes::transfer::DealKind::Loan && d.contract_end_year) {
      pl.contract_year = d.contract_end_year;
      pl.contract_month = club_contract_month(w, d.to);  // ours (proxy): a month-8 contract for everybody let the winter population die out, and with it the winter retirements
    }
    // A loan (probe 42 and 43: +0x16C set and +0x14A bit 0 set on 565 of 565 and 428 of 428 loaned players, none on others; the owner in +0x160 is the
    // club he left, and a player loaned out again keeps his parent (FINDINGS 2026-11-07: 13 of 38); contract and wage stay, FINDINGS 2026-11-07). The end is the last day of
    // the month the model draws (probe 42 / 43 / 45: every loan end is 30 June or 31 December).
    if (d.kind == pes::transfer::DealKind::Loan && d.loan_end_yyyymm > 0) {
      const int ym = d.loan_end_yyyymm % 100;
      pl.loan_end = make_date(d.loan_end_yyyymm / 100, ym, ym == 12 ? 31 : 30);
      if (d.from >= 0 && !(pl.f14a & 1)) pl.loan_owner = w.teams[size_t(d.from)].handle;  // already on loan: the parent stays
      pl.f14a |= 1u;
    } else if (pl.loan_end) {  // bought or signed while on loan: the new club owns him (inferred; the 25 of 38 permanent moves of loaned players)
      pl.loan_end = 0;
      pl.f14a &= ~1u;
    }
  }
  return deals.size();
}

}  // namespace

namespace {
// Date words sort as (year, month, day).
uint32_t date_key(uint32_t d) { return (d & 0xFFFF) << 16 | (d >> 16 & 0xFF) << 8 | d >> 24; }

// Renewal share (percent) of a CPU club player by contract month (summer, winter), years left (0..2), transfer-listed
// (+0x14A bit 1) and age band (<23, 23-26, 27-30, 31+), and the extension weights for +1..+5 years by months, years left
// and age (<27, 27+). Probes 42 and 47 pooled (30 June -> 1 July 2021 and 2022), CPU club players who stayed (ml_consistency PES_DEVFIT=1 prints the counts).
constexpr uint8_t kRenewPct[2][3][2][4] = {
    {{{45, 17, 80, 100}, {25, 25, 46, 69}}, {{91, 95, 96, 97}, {73, 84, 73, 79}}, {{68, 93, 66, 0}, {47, 67, 51, 0}}},
    {{{0, 0, 0, 0}, {0, 0, 0, 0}}, {{91, 50, 36, 37}, {44, 38, 22, 19}}, {{46, 46, 2, 0}, {28, 28, 14, 0}}}};
constexpr uint16_t kRenewExt[2][3][2][5] = {
    {{{0, 75, 14, 0, 1}, {43, 33, 1, 0, 0}}, {{895, 381, 37, 31, 0}, {2093, 13, 7, 14, 0}}, {{1783, 471, 415, 0, 0}, {319, 323, 349, 0, 0}}},
    {{{0, 0, 0, 0, 0}, {0, 0, 0, 0, 0}}, {{0, 142, 99, 0, 1}, {0, 34, 2, 2, 1}}, {{0, 431, 35, 31, 0}, {0, 12, 13, 7, 0}}}};

// The wage rule (finance.h player_value) for record `idx` at club `team` (-1 = none) with the rating given.
int32_t wage_rule(const World& w, uint32_t idx, int rating, int32_t team) {
  WageInput in;
  in.rating = rating;
  in.f13c = w.players[idx].f13c;
  in.f30 = w.dev[idx].f[0x30];
  in.f149 = w.players[idx].f149;
  if (team >= 0) {
    in.team_valid = true;
    const auto it = w.club_rank_byte.find(w.teams[size_t(team)].handle);
    in.rank_byte = it != w.club_rank_byte.end() ? it->second : 0;
    in.tier = w.teams[size_t(team)].tier;
  }
  return player_value(in);
}

// What the 1 July step does to the user's money after the squad has changed (FINDINGS 2026-11-13): the popularity counter, the item-1
// accrual and the month's settlement are redone with the squad the switch leaves (the game books them after the switch: probe 42 and
// 48, the squad income equals the transfer budget's rise exactly), the season figures are reset (Finance_AccrueStepIncome's inline
// block, two Below(21) draws), the per-competition records and the owner objectives are cleared.
void switch_finance(World& w, const MlTables& t, const std::array<int, 2>* draws, Xorshift128 rng) {
  auto& f = w.finance;
  const Team* u = w.user_team();
  if (!f.loaded || !u) return;
  std::vector<uint32_t> fs;
  for (uint32_t idx : u->roster) fs.push_back(w.players[idx].f13c);
  // The step's accrual uses the counter of the step before with the new squad's factors (probe 48: 169 = 179 x 216,549 / 228,736).
  const uint32_t fans_before = f.fans;
  f.fans = fan_counter(f.has_rank, f.rank_byte, std::move(fs));
  int64_t total = 0;
  for (uint32_t idx : u->roster) total += player_step_income(fans_before, w.players[idx].f13c, f.level);
  const int32_t add = std::max<int32_t>(step_income_to_item(int32_t(total)), 0);
  f.items[1] = int32_t(std::clamp<int64_t>(int64_t(f.items[1]) - f.step_add + add, INT32_MIN, INT32_MAX));
  f.step_add = add;
  if (f.month_settled && t.finance.complete()) {
    int64_t sum = 0, wages = 0;
    for (uint32_t idx : u->roster) {
      sum += player_monthly_income(t.finance, w.dev[idx].phase, w.dev[idx].bucket, w.players[idx].f13c, w.players[idx].wage);
      wages += w.players[idx].wage;
    }
    const int64_t delta = finance_clamp(sum) - finance_clamp(f.month_income);
    int32_t& b = f.dest[5] == 0 ? f.transfer : f.wage;
    b = int32_t(std::clamp<int64_t>(int64_t(b) + delta, INT32_MIN, INT32_MAX));
    f.transfer_snapshot = int32_t(std::clamp<int64_t>(int64_t(f.transfer_snapshot) + delta, INT32_MIN, INT32_MAX));
    f.headroom = int32_t(std::clamp<int64_t>(int64_t(f.wage) - wages, INT32_MIN, INT32_MAX));
    f.month_income = sum;
    f.month_wages = wages;
  }
  const int d1 = draws ? (*draws)[0] : int(rng.below(21));
  const int d2 = draws ? (*draws)[1] : int(rng.below(21));
  f.season_a = season_vary(season_a(f.rank_pos), d1);
  f.season_b = season_vary(season_b(f.fans, f.rank_pos), d2);
  f.season_date = w.date;
  f.entries.assign(300, {});
  f.obj_state.fill(0);
}

double gauss12(Xorshift128& rng) { double s = 0; for (int i = 0; i < 12; ++i) s += rng.below(10000) / 10000.0; return s - 6.0; }
// Loan returns (ContractExpiry_HandleEvent, message 0x10C000D; probe 42: 396 of 402 loans ending 2021-06-30 are back at the parent club on 1 July, the other 6 were
// sold on; probe 45: 477 of the 478 loans ending 2021-12-31 are back at the owner on 1 January 2022): a loan whose end has come sends the player to the club in
// +0x160, which then holds the loan club, and the loan end is cleared. A loan whose player no club holds, or whose owner is no club or is the holder (bought
// out), only loses its loan end and flag. probable (read from the dumps, not from code).
size_t return_loans_with(World& w, std::vector<int32_t>& club_of, uint32_t today) {
  size_t returned = 0;
  for (uint32_t idx = 0; idx < w.players.size(); ++idx) {
    Player& p = w.players[idx];
    if (!p.loan_end || date_key(p.loan_end) > date_key(today)) continue;
    const size_t owner = p.loan_owner & 0x3FFF;
    const bool owner_ok = owner < w.teams.size() && w.teams[owner].handle == p.loan_owner && is_club_team(w.teams[owner]);
    if (club_of[idx] < 0 || !owner_ok || int32_t(owner) == club_of[idx]) {
      p.loan_end = 0;
      p.f14a &= ~1u;
      continue;
    }
    for (Team& tm : w.teams) if (is_club_team(tm)) roster_remove(w, tm, idx);  // not the national squads: they keep their 23 records when a record is moved or reset (probes 38 to 49: 2,346 entries in every dump)
    roster_add(w, w.teams[owner], idx);
    p.loan_owner = w.teams[size_t(club_of[idx])].handle;
    p.loan_end = 0;
    p.f14a &= ~7u;  // probe 42: 395 of 402 returned players lose bits 0..2 (on loan, listed); deal movers lose their listing
    club_of[idx] = int32_t(owner);
    ++returned;
  }
  return returned;
}

}  // namespace

// The part of the switch before the build (correction C2, 2026-11-19): the probe 48 draw log has the renewals at draw 636, the CPU agents'
// transfers up to 148,662 and the build from 148,665; the development (161,406) and the retiree reset come after it. The build's cup sort
// reproduces 14 of 14 game lists only with the squads after the step's moves (13 of 14 with the loan returns alone, 10 of 14 with the squads
// before the switch) and the ratings before the development (2 of 14 after it). confirmed (draw log and cup lists).
SwitchReport run_season_switch_pre(World& w, const MlTables& t, Xorshift128& rng) {
  SwitchReport rep;
  const size_t n = w.players.size();
  std::vector<int32_t> club_of(n, -1);
  for (size_t k = 0; k < w.teams.size(); ++k)
    if (is_club_team(w.teams[k])) for (uint32_t idx : w.teams[k].roster) if (club_of[idx] < 0) club_of[idx] = int32_t(k);
  rep.on_loan_before.assign(n, 0);  // +0x14A bit 0 before the returns: no morale step for a player who was on loan
  for (size_t i = 0; i < n; ++i) rep.on_loan_before[i] = w.players[i].f14a & 1;
  // 1. Loan returns (return_loans_with: the 30 June loans come back on 1 July). They come before the renewals (correction C1,
  // 2026-11-19): the renewal prices a returnee at his owner's club. Probe 48 replay: 124 of 124 renewed returnees get the game's wage and
  // the 1,607 logged Below(3) draws all fall on the right players; with the renewals first, 0 of 8 and 1,564 of 1,600. confirmed.
  rep.loans_returned += return_loans_with(w, club_of, w.date);
  // 0. The CPU agents' renewals (ComAgent_RenewContracts, run from ComAgent_DailyWork on the day of event 3), the first draws of the
  // switch: exact rule and order (renewal.h; the club tiers are the one part a capture cannot check). Without the tables the fitted
  // model of step 5 runs instead.
  const bool exact_renew = t.renew.loaded && t.rating.complete() && w.dev.size() == n;
  if (exact_renew) {
    const auto r = renew_contracts(w, t, make_date(int(w.date & 0xFFFF), 7, 1), true, {}, rng);
    rep.renewed += r.renewed;
  }
  // 7. The other switch-day deals (28 club moves and 6 loans, behaviour model), in the place of the game's CPU transfers: after the
  // renewals, before the build.
  auto tw = transfer_world(w, t);
  const auto switch_deals = pes::transfer::run_switch_day(tw, rng);
  store_budgets(w, tw);
  rep.deals = apply_deals(w, t, switch_deals);
  return rep;
}

// The part of the switch after the build. Club membership is read again: the development's user-club skip and the retirees' clubs see the
// squads after the step's moves (season_development_test: the user's players who left before the development are developed).
void run_season_switch_post(World& w, const MlTables& t, Xorshift128& rng, SwitchReport& rep, const std::array<int, 2>* finance_draws) {
  const size_t n = w.players.size();
  auto is_club = [](const Team& tm) { return is_club_team(tm); };
  std::vector<int32_t> club_of(n, -1);
  for (size_t k = 0; k < w.teams.size(); ++k)
    if (is_club(w.teams[k])) for (uint32_t idx : w.teams[k].roster) if (club_of[idx] < 0) club_of[idx] = int32_t(k);
  auto erase_everywhere = [&](uint32_t idx) {
    for (Team& tm : w.teams) if (is_club_team(tm)) roster_remove(w, tm, idx);  // not the national squads: they keep their 23 records when a record is moved or reset (probes 38 to 49: 2,346 entries in every dump)
  };
  std::vector<uint8_t> on_loan = rep.on_loan_before;
  on_loan.resize(n, 0);
  const bool exact_renew = t.renew.loaded && t.rating.complete() && w.dev.size() == n;
  // 2. Retirement. The game decides before the switch and keeps the decision in +0x13C bit 26 (probe 42: all 766 records
  // flagged on 29 June are replaced, 746 by an age-16 player in the same record, and no unflagged one is). Club players
  // with a winter contract (month 1) get the same flag on 30 June for the 1 February window: they do not retire now.
  // Without any flag in the world (synthetic data) the age model decides. confirmed for the set (766 of 766).
  bool flags = false;
  size_t winter_flags = 0;
  for (uint32_t idx = 0; idx < n; ++idx) {
    const Player& p = w.players[idx];
    flags = flags || (w.dev[idx].present && (p.w13c >> 26 & 1));
    winter_flags += w.dev[idx].present && club_of[idx] >= 0 && p.contract_month == 1 && (p.w13c >> 26 & 1);
  }
  const bool after_30_june = winter_flags >= 100;  // probe 42: 1 before the 30 June roll, 562 after it
  std::vector<uint32_t> retirees, left;
  // Without flags the age model decides, weighted by rating (RetireScale: the game's flagged players are the lower-rated of their age; ours, calibrated).
  pes::team::RetireScale age_scale;
  if (!flags && t.rating.complete())
    for (uint32_t idx = 0; idx < n; ++idx) if (w.dev[idx].present && club_of[idx] >= 0 && w.players[idx].age >= 27) age_scale.add(w.players[idx].age, rating_of(w, idx, t));
  for (uint32_t idx = 0; idx < n; ++idx) {
    if (!w.dev[idx].present) continue;
    const Player& p = w.players[idx];
    bool retire = flags ? (p.w13c >> 26 & 1) && (!after_30_june || club_of[idx] < 0 || p.contract_month == 8)
                        : club_of[idx] >= 0 && pes::team::retires(p.age, rng, p.age >= 27 && t.rating.complete() ? age_scale.of(p.age, rating_of(w, idx, t)) : 1.0);
    // Retirement_PostPlayerLeaves (0x140FD0F20, read) also posts the leave message for a record in state 3 (+0x13C & 0xF) of
    // age 20 or more (9 of 9 on probe 42, all unrostered youth without contract): the youth pool's overage players.
    if (!retire && (p.w13c & 0xF) == 3 && p.age >= 20) retire = true;
    // A free record in state 4 is what a flagged club player was left as a year ago (below): probe 47, 6 of 6 (age 34 to 38) are replaced.
    if (!retire && (p.w13c & 0xF) == 4 && club_of[idx] < 0) retire = true;
    // About 3 % of the flagged CPU club players on a summer contract are not replaced: they leave the club as a free record in state 4
    // with the contract cleared and the flag dropped, and retire at the next switch (probe 42: 20 of 628, probe 47: 21 of 668).
    // Not the game's draw; probable.
    if (flags && retire && club_of[idx] >= 0 && !w.teams[size_t(club_of[idx])].user && (p.w13c >> 26 & 1) && p.contract_month == 8 && int(rng.below(1000)) < 32) {
      left.push_back(idx);
      continue;
    }
    if (retire) retirees.push_back(idx);
  }
  std::vector<uint8_t> regen(n, 0);
  for (uint32_t idx : retirees) regen[idx] = 1;
  // 3. Development of every other record in use, and the season's small state changes of a kept player: morale + 1 for CPU club players
  // not on loan (+0x14A bit 0; 14,808 of 14,870; the user club's morale follows its results, non-club players keep theirs), +0x13C bits 4 and
  // 5 cleared (632 of 660 changes). probable.
  // With the exe's tables the game's rule runs (ML_Player_SeasonDevelop, 0x1412DD510, exact per player: season_development_test): every
  // record in use, in record order, except states 5 and 6 and the user club's players and unplaced state-3 records (which the game
  // skips unless they retire), retirees included since the game develops them before it replaces them. Without the tables: the fitted model.
  const bool exact = t.season_dev.complete();
  // The CPU agents re-sign contracts with the rating the abilities had before the season's development (probe 48: 5009 of 5029 wages).
  std::vector<uint8_t> pre_rating(n, 0);
  if (t.rating.complete())
    for (uint32_t idx = 0; idx < n; ++idx) if (w.dev[idx].present && club_of[idx] >= 0) pre_rating[idx] = uint8_t(rating_of(w, idx, t));
  for (uint32_t idx = 0; idx < n; ++idx) {
    if (!w.dev[idx].present) continue;
    const int state = int(w.players[idx].w13c & 0xF);
    if (exact) {
      if (state == 5 || state == 6) continue;
      const bool skip = !regen[idx] && (state == 3 || (club_of[idx] >= 0 && w.teams[size_t(club_of[idx])].user));
      if (!skip) {
        auto d = to_dev(w, idx);
        const Player& pp = w.players[idx];
        pes::team::apply_season_development_exact(d, t.season_dev, pp.age_adj, pp.growth, w.dev[idx].f[0xD] != 0, rng);
        from_dev(w, idx, d);
      }
    }
    if (regen[idx]) continue;
    if (!exact) {
      auto d = to_dev(w, idx);
      pes::team::apply_season_development(d, rng);
      from_dev(w, idx, d);
    }
    ++rep.developed;
    Player& p = w.players[idx];
    if (!on_loan[idx] && club_of[idx] >= 0 && !w.teams[size_t(club_of[idx])].user) set_morale(p, std::min(100, p.morale + 1));
    p.w13c &= ~0x30u;
  }
  for (uint32_t idx : left) {
    Player& p = w.players[idx];
    erase_everywhere(idx);
    club_of[idx] = -1;
    p.contract_year = 0; p.contract_month = 0;
    p.w13c = (p.w13c & ~((1u << 26) | 0xFu)) | 4u;
    w.dev[idx].state = 4;
  }
  // 4. Winter retirement flags for the 1 February window, rolled on 30 June (probe 42: 562 of the 6,251 month-1 club
  // players, from 7 % at 27 to 38 % at 36, none under 26). Rolled here when the world does not hold them yet.
  if (!after_30_june) {
    pes::team::RetireScale winter_scale;  // by rating as the summer flag (see RetireScale)
    auto candidate = [&](uint32_t idx) { return w.dev[idx].present && !regen[idx] && club_of[idx] >= 0 && w.players[idx].contract_month == 1 && w.players[idx].age >= 26; };
    if (t.rating.complete()) for (uint32_t idx = 0; idx < n; ++idx) if (candidate(idx)) winter_scale.add(w.players[idx].age, rating_of(w, idx, t));
    for (uint32_t idx = 0; idx < n; ++idx) {
      Player& p = w.players[idx];
      if (!candidate(idx)) continue;
      const double sc = t.rating.complete() ? winter_scale.of(p.age, rating_of(w, idx, t)) : 1.0;
      if (double(rng.below(1000)) < std::min(450, 35 * (p.age - 25)) * sc) p.w13c |= 1u << 26;
    }
  }
  // 5. Contract renewals of CPU clubs (behaviour model, probe 42: 2,700 of 8,700 summer and 600 of 6,250 winter contracts
  // that were not retiring were extended): see kRenewPct. The user club's contracts are not touched (the user decides).
  if (!exact_renew) for (Team& tm : w.teams) {
    if (!is_club(tm) || tm.user) continue;
    for (uint32_t idx : tm.roster) {
      Player& p = w.players[idx];
      if (regen[idx] || club_of[idx] != int32_t(&tm - w.teams.data()) || p.contract_year == 0) continue;
      const int yl = p.contract_year - w.year, mi = p.contract_month == 8 ? 0 : p.contract_month == 1 ? 1 : -1;
      if (yl < 0 || yl > 2 || mi < 0) continue;
      const int band = p.age < 23 ? 0 : p.age < 27 ? 1 : p.age < 31 ? 2 : 3, young = p.age < 27 ? 0 : 1;
      if (int(rng.below(100)) >= kRenewPct[mi][yl][(p.f14a >> 1) & 1][band]) continue;
      const auto& wt = kRenewExt[mi][yl][young];
      int tot = 0;
      for (int v : wt) tot += v;
      int x = tot ? int(rng.below(uint32_t(tot))) : 0, add = 1;
      for (int j = 0; j < 5; ++j) { if (x < wt[j]) { add = j + 1; break; } x -= wt[j]; }
      p.contract_year += add;
      if (p.wage > 0 && t.rating.complete()) p.wage = wage_rule(w, idx, pre_rating[idx], club_of[idx]);  // the wage rule, probe 48: 5009 of 5029
      ++rep.renewed;
    }
  }
  // 6. Regens. With the exe's tables the game's order runs (YouthManager_PostPlayerLeaves 0x140FABF10, Retirement_YouthPath 0x140FD1A30 and
  // the reset 0x141534CC0, read 2026-11-13 and 2026-11-15; regen_test and youth_intake_test on probes 42, 47 and 48): the user's youth list
  // first (youth_intake.h: 20 picks reset with potential draws, 11 young players released and replaced like retirees), then per retiree in
  // record order one Below(10) for a CPU club's player (8 and 9 send him to the free list, the rest keep him at his club) and the reset's
  // Below(100); then one Below(3) contract draw per player kept at a club (record order), then one Below(2) per free player (state 2 on 0,
  // else 1). The record keeps the retiree's name and is reset to age 16 (regen_reset). Not modelled: the star pick of the intake (a class
  // 6 or 7 retiree), the few kept players the game turns into free ones.
  // Wage and f13c: the game's rule (finance.h player_value, signing_f13c). Without tables: the fitted regen model of probe 42.
  const bool exact_regen = t.regen.complete() && t.season_dev.complete() && t.rating.complete();
  std::vector<uint32_t> kept, freed;
  if (exact_regen) {
    // The user's youth list (YouthManager_PostPlayerLeaves, youth_intake.h; probe 48: the 20 picks, their order and the 11 released
    // equal the game's). The picks are reset first, with a potential-table draw each; the released youth players then retire like
    // the others (their parent club, +0x164, decides whether the Below(10) draw applies); every other retiree follows in record order.
    std::vector<uint32_t> picks;
    {
      const Team* ut = nullptr;
      for (const Team& tm : w.teams) if (tm.user) { ut = &tm; break; }
      if (ut) {
        auto intake_player = [&](uint32_t idx) {
          std::array<int32_t, pes::team::kGetters> g;
          std::copy_n(w.dev[idx].f.begin(), g.size(), g.begin());
          pes::team::IntakePlayer q;
          q.id = idx;
          q.rating = pes::team::position_rating(g, t.rating, 0xD, 2);
          q.cls = std::min(7, w.dev[idx].f[0x30]);
          q.user_loan = w.players[idx].loan_owner == ut->handle;
          q.same_region = w.players[idx].f144 == uint32_t(ut->country);
          q.flag19 = w.players[idx].f148 >> 19 & 1;
          return q;
        };
        std::vector<pes::team::IntakePlayer> youth, retired;
        for (uint32_t idx = 0; idx < n; ++idx)
          if (w.dev[idx].present && (w.players[idx].w13c & 0xF) == 3 && !regen[idx]) youth.push_back(intake_player(idx));
        for (uint32_t idx : retirees) retired.push_back(intake_player(idx));
        std::vector<uint8_t> user_ratings;
        for (uint32_t idx : ut->roster) user_ratings.push_back(uint8_t(rating_of(w, idx, t)));
        const auto in = pes::team::youth_intake(std::move(youth), std::move(retired), pes::team::team_rating(user_ratings), rng);
        picks = in.pick;
        for (uint32_t idx : in.release) {
          retirees.push_back(idx);
          const uint32_t h = w.players[idx].club164;
          if (h != 0xFFFFFFFFu && (h & 0x3FFF) < w.teams.size() && w.teams[h & 0x3FFF].handle == h && is_club(w.teams[h & 0x3FFF])) club_of[idx] = int32_t(h & 0x3FFF);
        }
        std::sort(retirees.begin(), retirees.end());
      }
    }
    std::vector<uint32_t> order = picks;
    for (uint32_t idx : retirees) if (std::find(picks.begin(), picks.end(), idx) == picks.end()) order.push_back(idx);
    const size_t n_youth = picks.size();
    for (size_t k = 0; k < order.size(); ++k) {
      const uint32_t idx = order[k];
      const int32_t from = club_of[idx];
      const bool is_youth = k < n_youth;
      // The game frees a retiree of the user's club or without a club at once; only a CPU club's retiree draws (probe 48: 647 draws).
      const bool stay = !is_youth && from >= 0 && !w.teams[size_t(from)].user && rng.below(10) < 8;
      erase_everywhere(idx);
      std::array<int32_t, pes::team::kGetters> g;
      std::copy_n(w.dev[idx].f.begin(), g.size(), g.begin());
      Player& p = w.players[idx];
      p.growth = pes::team::regen_reset(g, p.age, p.growth, t.season_dev, t.rating, t.regen, w.dev[idx].f[0x30], rng);
      if (is_youth)  // the new youth-list entry's potential table: one Below(10000) per field (the table itself is not kept)
        for ([[maybe_unused]] int id : pes::team::youth_potential_ids(t.season_dev, w.dev[idx].f[0xD] != 0)) rng.below(10000);
      p.age_adj = int(int32_t(p.growth << 4) >> 28);
      for (int id : kAbilityIds) w.dev[idx].f[size_t(id)] = g[size_t(id)];
      p.age = 16;
      p.cond = 2; p.stamina = 100; p.days_out = 0; p.f13c = 0; p.f14a = 0; p.loan_end = 0; p.loan_owner = 0xFFFFFFFFu;
      p.w13c &= ~((1u << 26) | 0x30u | 0xFFFu << 6 | 0xFu);
      set_morale(p, is_youth ? 50 : 40);
      if (is_youth) p.w13c |= 3u;
      w.dev[idx].phase = 0;
      w.dev[idx].progress = 0;
      w.dev[idx].bucket = 0;
      p.contract_year = 0; p.contract_month = 0;
      if (!is_youth) (stay ? kept : freed).push_back(idx);
      club_of[idx] = stay ? from : -1;
      if (stay) {
        roster_add(w, w.teams[size_t(from)], idx);
        p.club164 = w.teams[size_t(from)].handle;  // a reset record belongs to the club that keeps it (probe 42, 30 June -> 1 July: 465 of 465 regens at a club; deals and loan returns leave +0x164 alone: 0 of 487, 0 of 396 changed)
      }
      ++rep.retired;
    }
    std::sort(kept.begin(), kept.end());  // the game files the contracts and the free states in record order
    std::sort(freed.begin(), freed.end());
    for (uint32_t idx : kept) {  // contract: 1..3 years (the table row of age under 24: 1 + Below(3)); a club whose contracts run to 31 January adds a year
      const Team& tm = w.teams[size_t(club_of[idx])];
      int winter = 0, total = 0;  // shortcut: the game asks the club's league calendar; its other players' contract month stands in (515 of 515 on probe 48)
      for (uint32_t o : tm.roster) if (o != idx && w.players[o].contract_year && !std::count(kept.begin(), kept.end(), o)) { ++total; winter += w.players[o].contract_month == 1; }
      const bool jan = total && 2 * winter > total;
      Player& p = w.players[idx];
      p.contract_year = w.year + 1 + int(rng.below(3)) + (jan ? 1 : 0);
      p.contract_month = jan ? 1 : 8;
      ++rep.regens_placed;
    }
    for (uint32_t idx : freed) {
      Player& p = w.players[idx];
      p.w13c |= rng.below(2) == 0 ? 2u : 1u;
    }
    for (uint32_t idx : retirees) {  // FUN_140EEA9C0 and the free-state handlers: f13c and wage from the reset record (probe 48: 803 of 805 wages, 805 of 805 f13c)
      Player& p = w.players[idx];
      const int rating = rating_of(w, idx, t);
      p.f13c = signing_f13c(rating, w.dev[idx].f[0x30]);
      p.w13c = (p.w13c & ~(0xFFFu << 6)) | p.f13c << 6;
      p.wage = wage_rule(w, idx, rating, club_of[idx]);
      w.dev[idx].state = int(p.w13c & 0xF);
    }
  } else {
  std::vector<uint32_t> placed_clubs;
  for (size_t k = 0; k < w.teams.size(); ++k) if (is_club(w.teams[k]) && !w.teams[k].user) placed_clubs.push_back(uint32_t(k));
  for (uint32_t idx : retirees) {
    const int32_t from = club_of[idx];
    erase_everywhere(idx);
    from_dev(w, idx, pes::team::make_regen(rng));
    Player& p = w.players[idx];
    p.age = 16;
    p.cond = 2; p.stamina = 100; p.days_out = 0; p.f13c = 0; p.f14a = 0; p.loan_end = 0; p.loan_owner = 0xFFFFFFFFu;
    p.w13c &= ~((1u << 26) | 0x30u | 0xFFFu << 6 | 0xFu);
    set_morale(p, 40);
    w.dev[idx].phase = 0;
    w.dev[idx].progress = 0;
    p.wage = int32_t(std::lround(std::exp(0.1135 * rating_of(w, idx, t) - 1.355 + 0.625 * gauss12(rng))));
    p.contract_year = 0; p.contract_month = 0;
    int32_t to = -1;
    if (from >= 0) {
      const uint32_t r = rng.below(607);  // 607 replaced club retirees on probe 42 (a further 20 left as free records); probe 47: 492 placed of 649, the same share
      if (r < 423) to = from;
      else if (r < 462 && !placed_clubs.empty()) to = int32_t(placed_clubs[rng.below(uint32_t(placed_clubs.size()))]);
    }
    if (to >= 0) {
      roster_add(w, w.teams[size_t(to)], idx);
      p.club164 = w.teams[size_t(to)].handle;
      const uint32_t x = rng.below(467);
      p.contract_year = w.year + (x < 139 ? 1 : x < 292 ? 2 : 3);
      p.contract_month = 8;
      ++rep.regens_placed;
    } else {  // state of a regen without club: 1 / 2 / 3 in 147 / 114 / 20 of 281 (a placed one has state 0)
      const uint32_t x = rng.below(281);
      p.w13c |= x < 147 ? 1u : x < 261 ? 2u : 3u;
    }
    w.dev[idx].state = int(p.w13c & 0xF);
    ++rep.retired;
  }
  }
  rep.retired_ids = std::move(retirees);
  rep.left_ids = std::move(left);
  // The money of the squad the switch leaves (probes 42 and 48: the squad income equals the transfer budget's rise).
  switch_finance(w, t, finance_draws, rng);  // by value: its two draws leave the other draws of the switch where they were
}

SwitchReport run_season_switch(World& w, const MlTables& t, Xorshift128& rng, const std::array<int, 2>* finance_draws) {
  SwitchReport rep = run_season_switch_pre(w, t, rng);
  run_season_switch_post(w, t, rng, rep, finance_draws);
  return rep;
}

// The step into 1 January (probe 45 dump 20 -> edit45_se8, 17,289 players in use; behaviour model, one capture):
//  - rule (confirmed on 566 of 566): every CPU club player flagged in +0x13C bit 26 (the winter flag rolled on 30 June, month-1
//    contracts) leaves his club with the contract cleared and the flag dropped; no regen, he stays a free record;
//  - the summer retirement flag (bit 26) is rolled again for club players on month-8 contracts and for free players
//    (664 of 9,554 and 145 of about 1,250): permille by age before the ageing, fitted;
//  - CPU contract renewals (month 8 and month 1) by years left, age band and extension, tables fitted to the same step;
//  - 16 permanent moves, 7 loans and 7 free signings (transfer model; the 477 loan returns are the first step), contracts untouched.
// shortcut: draws are not the game's; the user club is never touched; the moved players' contracts are left as they were.
namespace {
constexpr uint8_t kWinterRenewPct[2][3][4] = {{{73, 50, 62, 63}, {35, 35, 4, 0}, {0, 0, 0, 0}}, {{42, 33, 17, 89}, {84, 86, 87, 94}, {84, 91, 53, 0}}};
constexpr uint16_t kWinterRenewExt[2][3][2][5] = {
    {{{0, 200, 126, 5, 2}, {47, 53, 0, 0, 0}}, {{0, 351, 34, 28, 0}, {0, 7, 10, 4, 0}}, {{0, 0, 0, 0, 0}, {0, 0, 0, 0, 0}}},
    {{{0, 22, 8, 0, 1}, {13, 4, 0, 0, 0}}, {{263, 201, 23, 16, 0}, {752, 0, 3, 3, 0}}, {{992, 242, 254, 0, 0}, {102, 115, 105, 0, 0}}}};
// Permille that a player not yet flagged gets the retirement flag, by age 26..40 before the ageing (club month-8, free).
constexpr uint16_t kWinterFlag[2][15] = {{12, 38, 50, 100, 162, 159, 213, 214, 308, 294, 359, 435, 424, 350, 500},
                                         {25, 50, 80, 165, 150, 208, 300, 312, 260, 278, 390, 400, 500, 400, 500}};
}  // namespace

void run_winter_switch(World& w, const MlTables& t, Xorshift128& rng, int new_year) {
  const size_t n = w.players.size();
  auto is_club = [](const Team& tm) { return is_club_team(tm); };
  std::vector<int32_t> club_of(n, -1);
  for (size_t k = 0; k < w.teams.size(); ++k)
    if (is_club(w.teams[k])) for (uint32_t idx : w.teams[k].roster) if (club_of[idx] < 0) club_of[idx] = int32_t(k);
  // 0. The loans that ended on 31 December go back (return_loans_with).
  return_loans_with(w, club_of, make_date(new_year, 1, 1));  // the step may start before 31 December; the loans that end that day are due
  // 1. Flagged club players leave (the user club keeps its players).
  std::vector<uint8_t> left(n, 0);
  for (uint32_t idx = 0; idx < n; ++idx) {
    Player& p = w.players[idx];
    if (!w.dev[idx].present || club_of[idx] < 0 || w.teams[size_t(club_of[idx])].user || !(p.w13c >> 26 & 1)) continue;
    roster_remove(w, w.teams[size_t(club_of[idx])], idx);
    p.contract_year = 0; p.contract_month = 0;
    p.loan_owner = w.teams[size_t(club_of[idx])].handle;  // +0x160 is the previous club after a move (FINDINGS 2026-11-07): where 72 percent of the retirees' regens stay
    p.w13c = (p.w13c & ~((1u << 26) | 0xFu)) | 4u;  // state 4: left a club (Retirement_PostPlayerLeaves, 0x10C0010); probe 45 dump se8, taken half way through the 1 January step, shows 586 of them
    w.dev[idx].state = 4;
    left[idx] = 1;
    club_of[idx] = -1;
  }
  // 2. The summer flag (ages are those before the 1 January ageing; this runs before it). By rating as the others (RetireScale, per row).
  pes::team::RetireScale flag_scale[2];
  auto flag_row = [&](uint32_t idx) {  // -1 = not a candidate
    const Player& p = w.players[idx];
    if (!w.dev[idx].present || left[idx] || (p.w13c >> 26 & 1) || p.age < 26) return -1;
    if (club_of[idx] >= 0 && (w.teams[size_t(club_of[idx])].user || p.contract_month != 8)) return -1;
    if (club_of[idx] < 0 && p.loan_end) return -1;
    return club_of[idx] >= 0 ? 0 : 1;
  };
  if (t.rating.complete()) for (uint32_t idx = 0; idx < n; ++idx) if (const int row = flag_row(idx); row >= 0) flag_scale[row].add(w.players[idx].age, rating_of(w, idx, t));
  for (uint32_t idx = 0; idx < n; ++idx) {
    Player& p = w.players[idx];
    const int row = flag_row(idx);
    if (row < 0) continue;
    const double sc = t.rating.complete() ? flag_scale[row].of(p.age, rating_of(w, idx, t)) : 1.0;
    if (double(rng.below(1000)) < kWinterFlag[row][std::min(p.age, 40) - 26] * sc) p.w13c |= 1u << 26;
  }
  // 3. Renewals of CPU clubs: the game's rule when the tables are there (renewal.h; the world still holds the ages before the ageing).
  const bool exact_renew = t.renew.loaded && t.rating.complete() && w.dev.size() == n;
  if (exact_renew) renew_contracts(w, t, make_date(new_year, 1, 1), false, {}, rng, nullptr, 1);
  else for (size_t k = 0; k < w.teams.size(); ++k) {
    Team& tm = w.teams[k];
    if (!is_club(tm) || tm.user) continue;
    for (uint32_t idx : tm.roster) {
      Player& p = w.players[idx];
      if (club_of[idx] != int32_t(k) || p.contract_year == 0) continue;
      const int yl = p.contract_year - new_year, mi = p.contract_month == 8 ? 0 : p.contract_month == 1 ? 1 : -1;
      if (yl < 0 || yl > 2 || mi < 0) continue;
      const int band = p.age < 23 ? 0 : p.age < 27 ? 1 : p.age < 31 ? 2 : 3, young = p.age < 27 ? 0 : 1;
      if (int(rng.below(100)) >= kWinterRenewPct[mi][yl][band]) continue;
      const auto& wt = kWinterRenewExt[mi][yl][young];
      int tot = 0;
      for (int v : wt) tot += v;
      if (!tot) continue;
      int x = int(rng.below(uint32_t(tot))), add = 1;
      for (int j = 0; j < 5; ++j) { if (x < wt[j]) { add = j + 1; break; } x -= wt[j]; }
      p.contract_year += add;
      if (p.wage > 0 && t.rating.complete()) p.wage = wage_rule(w, idx, rating_of(w, idx, t), int32_t(k));  // same rule as the summer (not checked on a winter capture)
    }
  }
  // 4. Moves: contracts stay as they were.
  auto tw = transfer_world(w, t);
  if (tw.clubs.size() < 2) return;
  const auto deals = pes::transfer::run_winter_day(tw, rng);
  store_budgets(w, tw);
  std::vector<std::pair<uint32_t, std::pair<int, int>>> kept;
  for (const auto& d : deals) if (d.player < n && d.kind != pes::transfer::DealKind::Free) kept.push_back({d.player, {w.players[d.player].contract_year, w.players[d.player].contract_month}});
  apply_deals(w, t, deals, false);
  for (const auto& [idx, c] : kept) { w.players[idx].contract_year = c.first; w.players[idx].contract_month = c.second; }
}

// The 1 January step develops every player a second time with the season development's rule (ML_Player_SeasonDevelop 0x1412DD510), with the
// age after the ageing. Probe 51 dump 1 (19 December 2022) to dump 2 (1 January 2023): in 16,654 of 17,222 present records outside the user club and the
// youth pool every one of the 25 abilities lies in the rule's two outcomes (x / 1000, plus 1 on a draw) with the age column of the age + 1 (14,683 with the
// age before the ageing); 523 of the 568 others are the players flagged for retirement (bit 26) at 19 December, whose abilities fall by about 5 on
// average by a rule not found (the model keeps them: they leave in the same step, state 4 here). The step's draws are not logged, so the order of
// the draws against the step's other blocks is ours (test winter_development; the mean rating change by age equals the summer step's, see
// docs/ml-audit-2026-11-16.md). Skipped as in the summer: states 3 (youth pool), 4, 5 and 6 and the user club's players.
void winter_development(World& w, const MlTables& t, Xorshift128& rng) {
  if (!t.season_dev.complete()) return;  // the fitted model is a per-year share: not applied twice
  const size_t n = w.players.size();
  std::vector<uint8_t> user(n, 0);
  for (const Team& tm : w.teams) if (tm.user && is_club_team(tm)) for (uint32_t idx : tm.roster) if (idx < n) user[idx] = 1;
  for (uint32_t idx = 0; idx < n && idx < w.dev.size(); ++idx) {
    if (!w.dev[idx].present || user[idx]) continue;
    const int state = int(w.players[idx].w13c & 0xF);
    if (state >= 3 && state <= 6) continue;
    auto d = to_dev(w, idx);
    const Player& pp = w.players[idx];
    pes::team::apply_season_development_exact(d, t.season_dev, pp.age_adj, pp.growth, w.dev[idx].f[0xD] != 0, rng);
    from_dev(w, idx, d);
  }
}

// The winter leavers retire and are reset: probe 51 (the 531 messages 0x10C0010 of 31 December 2022 are the flagged players; the dumps of 19 December and 1 January show 546 records
// reset to age 16, 8 free records in state 4 left on 1 January): 384 stay at their club (72 percent), 35 go to another club, 104 stay free (states 1 and 2); probe 45 to 46: 581 reset,
// 474 at a club (82 percent). The model does it on the next day's step (the dump of probe 45 taken half way through the 1 January step still holds the leavers in state 4, and
// ml_consistency compares the model's step with it): the previous club (+0x160, set when he left) keeps him with 72 percent, another club takes him with 7 percent (ours: of three
// random clubs the one with fewest players of his position group, then the smallest squad), the rest stay free. A summer leaver (state 4 from the 1 July switch) is always free.
// The reset keeps the registered position (probe 42, 1 July: 758 of 758; probe 45 to 46: 581 of 581; probe 51: 546 of 546 by age). Returns how many were reset.
size_t winter_retirements(World& w, const MlTables& t, Xorshift128& rng) {
  const size_t n = w.players.size();
  std::vector<uint8_t> rostered(n, 0);
  std::vector<uint32_t> clubs;
  for (size_t k = 0; k < w.teams.size(); ++k) {
    if (!is_club_team(w.teams[k])) continue;
    for (uint32_t idx : w.teams[k].roster) rostered[idx] = 1;
    if (!w.teams[k].user) clubs.push_back(uint32_t(k));
  }
  size_t reset = 0;
  for (uint32_t idx = 0; idx < n; ++idx) {
    Player& p = w.players[idx];
    if (!w.dev[idx].present || rostered[idx] || (p.w13c & 0xF) != 4) continue;
    // The reset keeps the record's registered position (probe 42, 1 July: 758 of 758; probe 45 to 46: 581 of 581), as the switch's regen_reset does; the exact reset when
    // the tables are there, else the fitted regen with the position put back.
    const int regpos = w.dev[idx].f[0];
    uint32_t prev_club = 0xFFFFFFFFu;  // his club when he left (+0x160), if it is a club that plays
    if (const Team* pc = w.team_of(p.loan_owner); pc && is_club_team(*pc) && !pc->user && p.loan_end == 0) prev_club = uint32_t(pc - w.teams.data());
    if (t.regen.complete() && t.season_dev.complete() && t.rating.complete()) {
      std::array<int32_t, pes::team::kGetters> g;
      std::copy_n(w.dev[idx].f.begin(), g.size(), g.begin());
      p.growth = pes::team::regen_reset(g, p.age, p.growth, t.season_dev, t.rating, t.regen, w.dev[idx].f[0x30], rng);
      p.age_adj = int(int32_t(p.growth << 4) >> 28);
      for (int id : kAbilityIds) w.dev[idx].f[size_t(id)] = g[size_t(id)];
    } else {
      from_dev(w, idx, pes::team::make_regen(rng));
      w.dev[idx].f[0] = regpos;
    }
    p.age = 16;
    p.cond = 2; p.stamina = 100; p.days_out = 0; p.f13c = 0; p.f14a = 0; p.loan_end = 0; p.loan_owner = 0xFFFFFFFFu;
    p.w13c &= ~((1u << 26) | 0x30u | 0xFFFu << 6 | 0xFu);
    set_morale(p, 40);
    w.dev[idx].phase = 0; w.dev[idx].progress = 0; w.dev[idx].bucket = 0;
    p.contract_year = 0; p.contract_month = 0;
    uint32_t to = 0xFFFFFFFFu;
    const uint32_t draw = rng.below(1000);
    if (prev_club != 0xFFFFFFFFu && draw < 723) {
      to = prev_club;
    } else if (!clubs.empty() && prev_club != 0xFFFFFFFFu && draw < 723 + 66) {
      const int grp = int(pes::transfer::pos_group(regpos));
      auto have = [&](uint32_t c) { size_t k = 0; for (uint32_t o : w.teams[c].roster) k += int(pes::transfer::pos_group(w.dev[o].f[0])) == grp; return k; };
      to = clubs[rng.below(uint32_t(clubs.size()))];
      for (int k = 0; k < 2; ++k) {
        const uint32_t c = clubs[rng.below(uint32_t(clubs.size()))];
        if (have(c) < have(to) || (have(c) == have(to) && w.teams[c].roster.size() < w.teams[to].roster.size())) to = c;
      }
    }
    if (to != 0xFFFFFFFFu) {
      roster_add(w, w.teams[to], idx);
      p.club164 = w.teams[to].handle;  // as the switch's regens (probe 45 to 46: 411 of 474)
      p.contract_year = w.year + 1 + int(rng.below(3));
      p.contract_month = club_contract_month(w, to);  // probe 51: 406 of the 435 regens placed on 1 January 2023 have a month-1 contract
    } else {
      p.w13c |= rng.below(261) < 147 ? 1u : 2u;  // free regen states 1 and 2 (147 / 114)
    }
    w.dev[idx].state = int(p.w13c & 0xF);
    if (t.rating.complete()) {
      const int rating = rating_of(w, idx, t);
      p.f13c = signing_f13c(rating, w.dev[idx].f[0x30]);
      p.w13c = (p.w13c & ~(0xFFFu << 6)) | p.f13c << 6;
      p.wage = wage_rule(w, idx, rating, to == 0xFFFFFFFFu ? -1 : int32_t(to));
    }
    ++reset;
  }
  return reset;
}

size_t run_winter_window_day(World& w, const MlTables& t, int january_day, Xorshift128& rng) {
  if (january_day == 2) winter_retirements(w, t, rng);
  auto tw = transfer_world(w, t);
  if (tw.clubs.size() < 2) return 0;
  const auto deals = pes::transfer::run_winter_window_day(tw, january_day, rng);
  store_budgets(w, tw);
  std::vector<std::pair<uint32_t, std::pair<int, int>>> kept;  // as the 1 January moves: contracts stay as they were
  for (const auto& d : deals) if (d.kind != pes::transfer::DealKind::Free) kept.push_back({d.player, {w.players[d.player].contract_year, w.players[d.player].contract_month}});
  apply_deals(w, t, deals, false);
  for (const auto& [idx, c] : kept) { w.players[idx].contract_year = c.first; w.players[idx].contract_month = c.second; }
  return deals.size();
}

// The playoff of a two-part league's part (regs 160 / 161 after 168 / 169): the top 8 of the part's table in the order [1, 5, 4, 8, 2, 6, 3, 7] (consecutive pairs are the
// two-legged quarter-finals, the higher seed at home first), filed like the other knockouts (dates by the regulation's date case, the lowest free record indices).
// probe 45 dump 20 (2021: reg 160 records 10240..10253, reg 161 records 6980..6993) and probe 47 dump 1 (2022: reg 160 records 10303..10316): list order = [1,5,4,8,2,6,3,7]
// of the part's table in 3 of 3, pairs, rounds and dates equal (ml_deals_test). probable; the cases with fewer or more than 8 entrants are not ported.
bool create_table_playoff(World& w, const MlTables& t, int league, int po, Xorshift128& rng) {
  const auto rw = w.reg_words.find(po);
  if (rw == w.reg_words.end() || rw->second.type != 3) return false;
  for (const Match& m : w.matches) if (m.reg == po) return false;
  const auto table = reg_table(w, league);
  if ((rw->second.w30c & 0x7F) != 8 || table.size() < 8) return false;
  std::vector<uint32_t> list;
  for (size_t i : {0, 4, 3, 7, 1, 5, 2, 6}) list.push_back(table[i].team);
  size_t undated = 0;
  refile_regulation(w, t, po, list, rng, true, &undated, int(w.date & 0xFFFF));
  return undated == 0;
}

size_t return_due_loans(World& w) {
  std::vector<int32_t> club_of(w.players.size(), -1);
  for (size_t k = 0; k < w.teams.size(); ++k)
    if (is_club_team(w.teams[k])) for (uint32_t idx : w.teams[k].roster) if (club_of[idx] < 0) club_of[idx] = int32_t(k);
  return return_loans_with(w, club_of, w.date);
}

size_t run_preseason_day(World& w, const MlTables& t, int day_index, Xorshift128& rng) {
  auto tw = transfer_world(w, t);
  const auto deals = pes::transfer::run_preseason_day(tw, day_index, rng);
  store_budgets(w, tw);
  // The day's new listings (+0x14A bits 1 and 2) are state of the game world: without this write-back the listed players only ever got sold (the
  // dump's 26 % and 16 % ran out within two windows, which is what made the deals die out in the later seasons). A moved player's flags are cleared by apply_deals.
  for (const auto& c : tw.clubs) for (const auto& p : c.squad) if (p.listed) w.players[p.id].f14a |= uint32_t(p.listed & 6);
  return apply_deals(w, t, deals);
}

}  // namespace pes::ml

namespace pes::ml {

void credit_user_result(World& w, const MlTables& t, int32_t prize, int32_t bonus_amount, int rating) {
  const Team* u = w.user_team();
  if (!w.finance.loaded || !u) return;
  auto& f = w.finance;
  if (rating < 0) {
    std::vector<uint8_t> r;
    for (uint32_t idx : u->roster) r.push_back(uint8_t(rating_of(w, idx, t)));
    rating = pes::team::team_rating(r);
  }
  int64_t add = 0;
  if (prize > 0) add += std::max(0, prize_payout(prize, f.has_rank, f.rank_byte, rating, f.level));
  if (bonus_amount > 0) add += std::max(0, match_bonus(bonus_amount, f.has_rank, f.rank_byte, rating, f.level));
  if (add <= 0) return;
  f.items[2] = int32_t(std::clamp<int64_t>(int64_t(f.items[2]) + add, INT32_MIN, INT32_MAX));
  // Same-day payment of items scheduled 0 (2 and 3): 0x14133C4F0.
  for (size_t i : {size_t(2), size_t(3)}) {
    if (!f.items[i]) continue;
    int32_t& b = f.dest[i] == 0 ? f.transfer : f.wage;
    b = int32_t(std::clamp<int64_t>(int64_t(b) + finance_clamp(f.items[i]), INT32_MIN, INT32_MAX));
    f.items[i] = 0;
  }
}

}  // namespace pes::ml

namespace pes::ml {
namespace {

constexpr uint32_t kInvTeam = pes::competition::kInvalidTeamHandle;

World::Finance::Entry& entry_for(World::Finance& f, int reg) {
  if (f.entries.empty()) f.entries.assign(300, {});
  for (auto& e : f.entries) if (e.reg == reg) return e;
  for (auto& e : f.entries) if (e.reg == -1) { e.reg = reg; return e; }
  return f.entries.back();
}

void pay_same_day(World::Finance& f) {
  for (size_t i : {size_t(2), size_t(3)}) {
    if (!f.items[i]) continue;
    int32_t& b = f.dest[i] == 0 ? f.transfer : f.wage;
    b = int32_t(std::clamp<int64_t>(int64_t(b) + finance_clamp(f.items[i]), INT32_MIN, INT32_MAX));
    f.items[i] = 0;
  }
}

// Winner code of FUN_1414E19B0 from the goal bytes: 1 home, 2 away, 3 draw (penalties decide when either side has some).
int result_code(const Match& m) {
  const auto& g = m.goals;
  const int h = g.home + g.et_home + g.pen_home, a = g.away + g.et_away + g.pen_away;
  const bool pens = g.pen_home != 0 || g.pen_away != 0;
  const int ph = pens ? g.pen_home : h, pa = pens ? g.pen_away : a;
  return ph > pa ? 1 : ph < pa ? 2 : 3;
}

}  // namespace

int user_stage(const World& w, const MlTables& t, int reg) {
  (void)t;
  const Team* u = w.user_team();
  const auto rw_it = w.reg_words.find(reg);
  if (!u || rw_it == w.reg_words.end()) return -1;
  const auto& rw = rw_it->second;
  std::vector<const Match*> recs;
  bool mine = false;
  for (const Match& m : w.matches) {
    if (m.reg != reg) continue;
    if (!(m.played || m.recorded)) return -1;  // not finished (FUN_141546C70)
    recs.push_back(&m);
    mine = mine || m.home == u->handle || m.away == u->handle;
  }
  if (recs.empty() || !mine) return -1;
  if (rw.type == 1) {
    const auto table = reg_table(w, reg);
    for (size_t i = 0; i < table.size(); ++i)
      if (table[i].team == u->handle) return i + 1 < 0x1D ? int(i) + 1 + 12 : 0x2B;
    return -1;
  }
  if (rw.type != 3) return -1;
  // Knockout: the final is the record with round code 0x35 (the highest record otherwise); the third place match is 0x36.
  const Match* fin = nullptr;
  const Match* third = nullptr;
  int first_round = 0x7FFF;
  for (const Match* m : recs) {
    if (m->round == 0x35 || (!fin && m == recs.back())) fin = m;
    if (m->round == 0x36) third = m;
    first_round = std::min(first_round, m->round);
  }
  auto winner_of = [](const Match* m) { const int c = result_code(*m); return c == 1 ? m->home : m->away; };
  auto loser_of = [](const Match* m) { const int c = result_code(*m); return c == 1 ? m->away : m->home; };
  const uint32_t period = rw.w308 >> 23 & 0x3F;
  if (period == 4 || period == 0x17) return winner_of(fin) == u->handle ? 0 : 0xC;
  if (winner_of(fin) == u->handle) return 0;
  if (loser_of(fin) == u->handle) return 1;
  if ((rw.w304 >> 9 & 1) && third) {
    if (winner_of(third) == u->handle) return 2;
    if (loser_of(third) == u->handle) return 3;
  }
  // FUN_141543B90 (read, taken as the regulation's first round code): the stage of a club that went out earlier.
  switch (first_round) {
    case 0x2E: return 8;
    case 0x2F: return (rw.w308 & 0x7F0000) > 0x200000 ? 0x29 : 6;
    case 0x30: return 6;
    case 0x33: return 5;
    case 0x34: case 0x36: return 4;
    default: return 0x2A;
  }
}

void post_transfer_money(World& w, int32_t amount) {
  auto& f = w.finance;
  if (amount > 0) f.items[4] = int32_t(std::clamp<int64_t>(int64_t(f.items[4]) + amount, INT32_MIN, INT32_MAX));
  else f.expense = int32_t(std::clamp<int64_t>(int64_t(f.expense) - amount, INT32_MIN, INT32_MAX));
}

void settle_user_finance(World& w, const MlTables& t, int event_day, int rating) {
  const Team* u = w.user_team();
  if (!w.finance.loaded || !u) return;
  auto& f = w.finance;
  if (f.entries.empty()) f.entries.assign(300, {});
  auto rate = [&] {
    if (rating < 0) {
      std::vector<uint8_t> r;
      for (uint32_t idx : u->roster) r.push_back(uint8_t(rating_of(w, idx, t)));
      rating = pes::team::team_rating(r);
    }
    return rating;
  };
  auto add_item = [&](size_t i, int64_t v) { f.items[i] = int32_t(std::clamp<int64_t>(int64_t(f.items[i]) + v, INT32_MIN, INT32_MAX)); };

  // 1. Finance_UserGateReceipts (0x14133DFC0) for each finished user match not yet booked.
  for (Match& m : w.matches) {
    if (m.fin_done || !(m.played || m.recorded) || !(m.home == u->handle || m.away == u->handle)) continue;
    m.fin_done = true;
    const auto rw_it = w.reg_words.find(m.reg);
    if (rw_it == w.reg_words.end()) continue;
    const auto& rw = rw_it->second;
    entry_for(f, m.reg);  // the record the game opens for the match's regulation
    // FUN_141547350(reg, 1): a child regulation is never league-type; otherwise FUN_1414CF750 (taken as regulation type 1).
    const bool league = rw.w76 == -1 && rw.type == 1;
    const bool home = m.home == u->handle;
    const uint32_t opp = home ? m.away : m.home;
    pes::competition::VenueReg vr;  // Competition_Match_VenueNeeded: a neutral-venue match earns no gate
    vr.found = true; vr.type = rw.type; vr.kind = rw.kind; vr.parent = rw.w76;
    if (home && f.attendance > 0 && !pes::competition::venue_needed(vr, m.round, m.rules.leg)) {
      const int32_t gate = gate_base(f.attendance, league, rw.kind);
      const int outcome = [&] {
        const int c = result_code(m);
        return c == 3 ? 2 : (c == 1) == home ? 0 : 1;
      }();
      const auto ur = w.club_rank_byte.find(u->handle), orr = w.club_rank_byte.find(opp);
      const bool both = ur != w.club_rank_byte.end() && orr != w.club_rank_byte.end();
      const bool derby = pes::competition::rival_eligible(t.rivals, u->handle, opp);
      const int32_t share = gate_receipt(gate, outcome, both, both ? ur->second : 0, both ? orr->second : 0, derby);
      if (share > 0) add_item(0, share);
    }
    // Finance_MatchBonusAmount (0x141567540): no bonus in league-type regulations; the table row {resolved reg, stage} gives
    // the amount. Not ported: the knockout-round fallback for rows with amount 0 or missing (0x2E 200, 0x2F 500, 0x33 1000,
    // 0x34 2000, 0x35 3000): the game paid no bonus for regs 7, 86 and 108 finals, so an exclusion test (FUN_1414CFB20 /
    // CFDA0 / 141548120 / 141510F00, unread) must apply to them first.
    if (league) continue;
    const int reg = rw.w76 != -1 ? rw.w76 : m.reg;
    if (reg == 1) continue;
    const int stage = m.round < 0x2E ? 0x37 : m.round;
    int amount = 0;
    for (const auto& row : t.bonus_table) if (row.reg == reg && row.stage == stage) { amount = row.amount; break; }
    if (amount > 0) {
      const int32_t pay = match_bonus(amount, f.has_rank, f.rank_byte, rate(), f.level);
      if (pay > 0) add_item(2, pay);
    }
  }

  // 2. ML_Finance_DailyGameMode9 (0x14133D270): on a calendar event 0x20 day the owner reward goes to item 3 when every
  // active objective is achieved. Objectives are records 0x37..0x58 with state 1, 2 or 3 and a clear flag byte; the reward
  // key comes from the first two ids (FUN_140FB6C00), the amount from the 12-row table (FUN_140FB62E0). probe 40 26 -> 27
  // June: ids 55 and 87 (state 2) -> key 1 -> 150,000. shortcut: key 5 rows (extra league test) pay nothing; the id set is
  // all of 0x37..0x58 instead of the tier's list (FUN_140EC2F00).
  if (event_day >= 0 && size_t(event_day) < w.events.size() && t.owner_pairs.size() == 17 && t.owner_rewards.size() == 12 &&
      std::count(w.events[size_t(event_day)].begin(), w.events[size_t(event_day)].end(), uint16_t(0x20))) {
    std::vector<int> ids, states;
    for (int id = 0x37; id <= 0x58; ++id)
      if (f.obj_flag[size_t(id)] == 0 && f.obj_state[size_t(id)] >= 1 && f.obj_state[size_t(id)] <= 3) {
        ids.push_back(id);
        states.push_back(f.obj_state[size_t(id)]);
      }
    int agg = 0;
    if (states.size() == 1) agg = states[0];
    else if (states.size() > 1) {
      agg = std::count(states.begin(), states.end(), 2) == long(states.size()) ? 2 : std::count(states.begin(), states.end(), 1) ? 1 : 3;
    }
    int key = 0;
    if (!ids.empty()) {
      const int a = ids[0], b = ids.size() > 1 ? ids[1] : 0;
      for (const auto& row : t.owner_pairs) {
        const bool hit = b == 0 ? row.id1 == a : (row.id1 == a || row.id2 == a) && (row.id1 == b || row.id2 == b);
        if (hit) key = row.key;
      }
    }
    if (agg == 2 && key != 0 && key != 5)
      for (const auto& row : t.owner_rewards)
        if (row.key == key) { add_item(3, row.amount); break; }
  }

  // 3. The prize of every decided competition the user is in (ML_Finance_DailyUpdate's loop over FUN_141522010's list).
  // shortcut: a regulation counts when all its records have results and the user played in it; the game's window (the
  // final round's date since the last run) and the +0x230 filter are not modelled.
  std::set<int> regs;
  for (const Match& m : w.matches)
    if (m.home == u->handle || m.away == u->handle) regs.insert(m.reg);
  for (int reg : regs) {
    auto& en = entry_for(f, reg);
    if (en.done) continue;
    const int stage = user_stage(w, t, reg);
    if (stage < 0) continue;
    const auto& rw = w.reg_words.at(reg);
    const auto* kr = t.kickoff.find(reg);
    const int32_t prize = kr ? prize_for_stage(kr->prizes, rw.type, rw.w304, rw.w308, stage) : 0;
    if (prize != 0) { en.prize += prize; en.stage = stage; }
    en.done = true;
    if (prize > 0) {
      const int32_t pay = prize_payout(prize, f.has_rank, f.rank_byte, rate(), f.level);
      if (pay > 0) add_item(2, pay);
    }
  }
  // 4. Same-day payment of items 2 and 3 (a month turn pays them with the rest in the monthly settlement).
  pay_same_day(f);
}

}  // namespace pes::ml
