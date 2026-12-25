#include "ml/ml_day.h"
#include "ml/national_squads.h"
#include "ml/club_rank_day.h"
#include "ml/awards.h"
#include "ml/players_of_year.h"
#include "ml/scene_automation.h"
#include "ml/calendar.h"
#include "ml/user_commands.h"
#include "scout/day_calendar.h"
#include "ml/messages.h"
#include "ml/user_dev_pass.h"
#include "ml/user_answer.h"
#include "ml/user_renewal.h"
#include "ml/agent_queue.h"
#include "ml/player_event_pick.h"
#include "ml/player_event_career.h"
#include "ml/user_offer.h"
#include "ml/user_growth.h"
#include "ml/user_training.h"
#include "ml/objectives_cycle.h"
#include "ml/ml_day_internal.h"
#include "ml/squad.h"
#include "ml/career_formations.h"
#include "transfer/squad_need.h"
#include "scout/scout_day.h"
#include "scout/club_pass.h"
#include "scout/player_search.h"
#include "scout/search_layers.h"

#include <algorithm>
#include <array>
#include <climits>
#include <cmath>
#include <map>
#include <set>
#include <stdexcept>
#include <string>
#include <cstdint>
#include <tuple>
#include <utility>

#include "competition/continental_draw.h"
#include "competition/group_draw.h"
#include "ml/continental_next.h"
#include "ml/deadline_day.h"
#include "ml/dev_pass.h"
#include "ml/manager_posts.h"
#include "ml/regulation_queries.h"
#include "ml/renewal.h"
#include "ml/season_build.h"
#include "competition/knockout_draw.h"
#include "competition/reg106_pick.h"
#include "competition/worldcup_draw.h"
#include "ml/standings_world.h"
#include "match/match_day.h"
#include "team/condition.h"
#include "team/development.h"
#include "team/injury.h"
#include "team/rating.h"
#include "team/youth_intake.h"
#include "transfer/transfer_model.h"

namespace pes::ml {

namespace detail {
// FUN_141551080's groups (read 2026-11-28, private-reference/s1b/dec2/0x141551080.c). The match record's regulation (+4 u16; 0xFFFF: every
// group) gives its +0x80 code k, mapped by FUN_141544f50: the first non-zero area (+0x30C bits 7-12) among the regulations of code k (table
// order) selects the first league-type regulation (Competition_LeagueRegulationList, table order) of that area, whose code is used. With no
// such league, codes 0x2E/0x2F take the home side's league regulation's code (Competition_Team_GetLeagueRegulation mode 0) and 0x2D the home
// side's confederation group (0 -> 0x1C, 1 -> 0x1D, 2 and 3 -> 0x1F, 4 -> 0x20, else 1). fidelity: exact against the oracle on every match
// record of probes 38 and 40 (spec_user_match_draws.py). shortcut: Competition_Team_Confederation's nation-table branch (a national side at
// home in a 0x2D competition) is taken as the club rule.
int user_match_pass_ids(const World& w, const Match& m) {
  constexpr int kAll = 0x7F;
  if ((m.reg & 0xFFFF) == 0xFFFF) return 35;
  const auto code = [&](int reg) { const World::RegWords* r = reg_of(w, reg); return r ? r->kind : 0; };
  int k = code(m.reg);
  int area = 0;
  for (const auto& [id, b] : w.regs)
    if (const World::RegWords* r = reg_of(w, id); r && r->kind == k && area == 0) area = area_of(*r);
  bool mapped = false;
  for (const auto& [id, b] : w.regs)
    if (const World::RegWords* r = reg_of(w, id); r && is_league_type(period_of(*r)) && area_of(*r) == area) { k = r->kind; mapped = true; break; }
  if (!mapped) {
    if (k == 0x2E || k == 0x2F) k = code(first_league_regulation(w, m.home));
    else if (k == 0x2D) {
      const int c = confederation_group(w, first_league_regulation(w, m.home));
      k = c == 0 ? 0x1C : c == 1 ? 0x1D : c == 2 || c == 3 ? 0x1F : c == 4 ? 0x20 : 1;
    }
  }
  int g;  // bit i = group Gi
  switch (k) {
    case 1: case 0x1B: case 0x25: g = kAll; break;
    case 0x1F: case 0x23: case 0x29: case 0x2C: g = 0x70; break;
    case 2: case 3: case 4: case 9: case 10: case 0xC: case 0xD: case 0xE: case 0xF: case 0x10: case 0x12: case 0x13: case 0x14: case 0x16:
    case 0x17: case 0x1C: case 0x21: case 0x27: case 0x2A: case 0x31: case 0x38: case 0x39: case 0x3A: case 0x72: case 0x73: case 0x74:
    case 0x80: case 0x81: case 0x89: case 0x8A: g = 0x03; break;
    case 100: g = 0x02; break;
    case 5: case 6: case 7: case 0xB: case 0x11: case 0x1E: case 0x30: case 0x5B: case 0x6F: case 0x70: case 0x71: case 0x75: case 0x76: g = 0x13; break;
    case 0x15: case 0x18: case 0x28: case 0x2B: case 0x65: g = 0x12; break;
    case 0x77: case 0x78: case 0x79: g = 0x10; break;
    case 8: g = 0x61; break;
    case 0x20: case 0x24: g = 0x08; break;
    case 0x22: g = 0x17; break;
    case 0x1D: g = 0x16; break;
    case 0x32: case 0x33: case 0x34: case 0x35: case 0x36: case 0x37: case 0x40: case 0x41: g = 0x20; break;
    case 0x66: case 0x7D: case 0x7E: case 0x7F: case 0x8B: case 0x8C: case 0x8D: g = 0x60; break;
    case 0x7A: case 0x7B: case 0x7C: g = 0x19; break;
    default: g = 0x01;
  }
  int n = 0;
  for (int i = 0; i < 7; ++i) n += g >> i & 1;
  return 5 * n;
}
}  // namespace detail
using detail::day_playoffs;
using detail::DayCtx;
using detail::day_icc_fixtures;
using detail::day_reg106;
using detail::day_reg108;
using detail::day_world_cup;
using detail::day_season_end_draw;
using detail::day_icc_entrants;
using detail::day_brackets;
using detail::day_next_continental;
using detail::day_knockouts;
using detail::day_group_stages;
using detail::day_knockout_draws;
using detail::drop_regs;
using detail::rating_of;
using detail::set_morale;
using detail::tie_winner;
std::optional<uint32_t> detail::station_window_end(const void* w, uint32_t date) { return next_contract_window_end(*static_cast<const World*>(w), date); }

void detail::due_deals(World& w, const MlTables& t, uint32_t date, pes::competition::Xorshift128& rng, DealsReport& r, std::vector<std::string>& issues) {
  const auto shown = std::tuple(w.date, w.day, w.year);
  std::tie(w.date, w.day, w.year) = std::tuple(date, day_of_year(date), int(date & 0xFFFF));
  run_due_user_deals(w, t, date, &r, &issues, &rng);
  std::tie(w.date, w.day, w.year) = shown;
}

void detail::station_day(World& w, DealsReport& r) { station_daily_step(w.deals, w.date, station_window_end, &w, &r); }

namespace {

using pes::competition::Xorshift128;

// The calendar (365-day years) is in world_calendar.cpp; run_day reads it through the public date_from_day_number.
uint32_t date_from_day_number_impl(int64_t z) { return date_from_day_number(z); }

// An exhibition side (team kind 0x7B: WORLD SELECTION, reg 108's opponent) has no players in a dump taken before its match: its 23-player squad
// appears between days 149 and 165 of the ML year (probe 40: 0 -> 23 on day 163; probes 42 and 47 hold the same 23 at the match and in 2022, 19 of
// them the same). Which players the game puts there is not read. guess: the best-rated club players (rating desc, record index asc), two
// goalkeepers and 21 others; the rest of the game's squad rule (positions, countries, fixed stars) is unknown. The players stay on their clubs.
// A squad is only built when a match is about to be simulated and the side is empty; the count is reported (DayReport::exhibition_squads_filled).
bool fill_exhibition_squad(World& w, const MlTables& t, Team& tm) {
  if (tm.kind != 0x7B || !tm.roster.empty() || !t.rating.complete()) return false;
  std::vector<std::pair<int, uint32_t>> gks, others;
  std::set<uint32_t> seen;
  for (const Team& c : w.teams) {
    if (!is_club_team(c)) continue;
    for (uint32_t idx : c.roster)
      if (idx < w.players.size() && idx < w.dev.size() && w.dev[idx].present && seen.insert(idx).second)
        (w.dev[idx].f[0] == 0 ? gks : others).push_back({-rating_of(w, idx, t), idx});
  }
  std::sort(gks.begin(), gks.end());
  std::sort(others.begin(), others.end());
  for (size_t k = 0; k < gks.size() && k < 2; ++k) tm.roster.push_back(gks[k].second);
  for (size_t k = 0; k < others.size() && tm.roster.size() < 23; ++k) tm.roster.push_back(others[k].second);
  return !tm.roster.empty();
}

}  // namespace

pes::match::SimTeam sim_team(const World& w, const Team& t) {
  pes::match::SimTeam s;
  const Team *user = w.user_team(), *nation = w.team_of(w.national_job);
  const auto holds = [](const Team& team, uint32_t idx) { return std::find(team.roster.begin(), team.roster.end(), idx) != team.roster.end(); };
  for (uint32_t idx : t.roster) {
    pes::match::SimPlayer sp;
    sp.user_tied = (user && w.players[idx].team0 == user->handle && holds(*user, idx)) || (nation && holds(*nation, idx));
    std::copy_n(w.dev[idx].f.begin(), pes::team::kGetters, sp.g.begin());
    sp.cond = w.players[idx].cond;
    sp.stamina = w.players[idx].stamina;
    sp.available = w.players[idx].days_out == 0;
    sp.post_draw = !on_loan(w.players[idx]);
    const auto& f = w.dev[idx].f;
    sp.captain_score = pes::match::captain_score(w.players[idx].age, f[0x27], f[0x30], f[0x5C], f[0x5E]);
    s.roster.push_back(sp);
  }
  s.pos = t.pos;
  std::copy_n(t.slots.begin(), 11, s.slots.begin());
  s.cpu = !t.user;
  s.post_count = t.roster.size();
  return s;
}

uint32_t squad_count_with_loans(const World& w, const Team& tm, bool no_loaned_out, bool keep_loaned_in) {
  int32_t n = int32_t(tm.roster.size());
  const Team* user = w.user_team();
  if (user && user->handle == tm.handle) {
    for (const std::vector<uint16_t>& deal : w.deals.queued) {
      const Contract* tc = nullptr;
      const Contract* pc = nullptr;
      for (uint16_t id : deal) {  // the deal's contracts up to the first one that is not agreed (status 4)
        const Contract* c = find_contract(w.deals.station, id);
        if (!c) continue;
        if (c->status != 4) break;
        (c->kind == kContractTeam ? tc : pc) = c;
      }
      if (tc) {
        if (date_before(tc->status_date, w.date)) continue;
        const bool loan = !is_invalid_date(tc->loan_date);
        const int32_t x = int32_t(tc->members.size());
        if (x > 0) {
          n += tc->buyer != tm.handle ? (keep_loaned_in ? x : x - 1) : (no_loaned_out ? -x : 1 - x);
        } else if (tc->buyer == tm.handle) {
          if (!no_loaned_out || !loan) ++n;
        } else if (tc->subject == tm.handle) {
          if (!keep_loaned_in || !loan) --n;
        }
      } else if (pc) {
        if (date_before(pc->status_date, w.date)) continue;
        if (pc->buyer == tm.handle && !no_loaned_out) ++n;
      }
    }
  }
  if (!no_loaned_out)
    for (const Player& x : w.players) n += (x.f14a & 1) && x.loan_owner == tm.handle;
  if (!keep_loaned_in)
    for (uint32_t x : tm.roster) n -= w.players[x].f14a & 1;
  return uint32_t(n);
}

bool remove_and_repair(const World& w, Team& t, uint32_t player, const pes::team::RatingTables& rating) {
  const auto it = std::find(t.roster.begin(), t.roster.end(), player);
  if (it == t.roster.end()) return false;
  const size_t k = size_t(it - t.roster.begin());
  t.roster.erase(it);
  squad_detail::renumber_after_removal(t, k);
  if (t.roster.size() > 10) repair_team_lineup(w, t, rating);
  return true;
}

void add_and_rebuild(const World& w, Team& t, uint32_t player, const pes::team::RatingTables& rating) {
  const auto kept = t.slots;
  // A squad of 40 (+0x424 bits 16-22 >= 0x28) takes no entry: the append and its slot byte are skipped, the lineup step below still runs, and
  // the caller (MLTransfer_Player_AddToTeam) still points the record's slot 0 at the club (disassembly 0x141571F05, read 2026-11-30).
  if (t.roster.size() < 40) roster_add(t, player);
  const Team* m = detail::manager_team(w);
  const bool manager = m && m->handle == t.handle;
  // The game's add writes no slot byte. For the manager's club the kept map goes to the mode 1 repair.
  // shortcut: a CPU club of 10 or fewer players keeps the slot roster_add gives the new player (the game leaves the map as it was);
  // upgrade when a capture shows a club of 10 or fewer gaining a player.
  if (manager) t.slots = kept;
  if (t.roster.size() <= 10) return;
  // Context mode: the manager's club, formation +0x257 (1 when 0); every other team, 3.
  // shortcut: +0x257 is taken as 0 (mode 1): 0 on every team at Run entry and through creation (probes 52, 57, 58, 60); no in-season writer read.
  if (manager) repair_team_lineup(w, t, rating);
  else rebuild_team_lineup(w, t, rating, 0x17);
}

namespace {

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

const Match* detail::last_match_this_year(const World& w, uint32_t club, uint32_t date) {
  for (int day = std::min(day_of_year(date), int(w.day_matches.size())) - 1; day >= 0; --day)
    for (int record : w.day_matches[size_t(day)])
      for (const Match& m : w.matches)
        if (int(m.record) == record && (m.home == club || m.away == club)) return &m;
  return nullptr;
}

// ML_UserClub_ConditionBoost's entry gate (0x14153E4FA..0x14153E543, read 2026-12-04): the user club's next match (ML_UserClub_NextMatch)
// is valid and the regulation row of FUN_141512D00(match reg) (the row's parent +0x76 when set, else the reg itself) has +0x230 == 0.
// Probe 40: reg 108 (the WORLD SELECTION friendly) has +0x230 = 4 (no boost, day 177), reg 103 has 0 (boost, day 179). The post-match
// morale pass needs no such rule: it skips non-club sides (the exhibition side is one).
bool detail::is_rival(const World& w, uint32_t a, uint32_t b) {
  if (a == pes::competition::kInvalidTeamHandle || b == pes::competition::kInvalidTeamHandle) return false;
  const Team* ta = w.team_of(a);
  const Team* tb = w.team_of(b);
  if (!ta || !tb) return false;
  for (size_t k = 0; k < 3; ++k)
    if (ta->search.link_b[k] >> 14 == b >> 14 || tb->search.link_b[k] >> 14 == a >> 14) return true;
  return false;
}

bool detail::boost_regulation_allowed(const World& w, int reg) {
  const auto it = w.reg_words.find(regulation_parent_or_self(w, reg));
  return it == w.reg_words.end() || it->second.w230 == 0;
}

std::pair<int, bool> detail::boost_user_club(World& w, const MlTables& t, uint32_t club, const Match& match, uint32_t date, Xorshift128& rng) {
  Team& u = *w.team_of(club);
  const bool derby = pes::competition::get_relation(t.derbies, match.home, match.away).has_value() || is_rival(w, match.home, match.away);
  const Match* last = last_match_this_year(w, club, date);
  std::vector<pes::team::BoostPlayer> squad;
  for (size_t k = 0; k < u.roster.size(); ++k) {
    const uint32_t idx = u.roster[k];
    const Player& p = w.players[idx];
    const auto& d = w.dev[idx];
    const bool known = d.phase > 0 && d.phase < 23;
    pes::team::BoostPlayer b;
    b.phase_class = known ? t.boost.cls[size_t(d.phase)] : 0;
    b.devcat6 = d.phase >= 0 && d.phase < 23 && t.dev.phase_category[size_t(d.phase)] == 6;
    bool trait6 = false;
    if (known)
      for (int tr : t.boost.traits[size_t(d.phase)]) { b.trait10 |= tr == 10; b.trait14 |= tr == 14; trait6 |= tr == 6; }
    if (trait6 && last && last_played_match(w, idx, date) == last->date)
      for (const auto& side : last->result)
        for (const auto& e : side)
          b.poor_last_match |= e.ref == (uint64_t(p.id30) << 32 | idx) && e.played && e.rating > 0 && e.rating < 60;
    b.bucket = d.bucket;
    b.in_xi = slot_of(u, k) < 11;
    b.rating = rating_of(w, idx, t) & 0xFF;
    b.level = p.cond;
    squad.push_back(b);
  }
  const int raises = pes::team::apply_condition_boost(squad, derby, rng);
  for (size_t k = 0; k < squad.size(); ++k) w.players[u.roster[k]].cond = squad[k].level;
  return {raises, derby};
}

// The window helper 0x141512D70 of NationalTeam_DutyStamina: the international duty days (MlTables::duty_days, the calendar's table order) in
// [w.duty_from, date).
std::optional<detail::DutyDays> detail::international_duty_days(const World& w, const MlTables& t, uint32_t date) {
  if (date_month(date) == 7 && (date_year(date) & 3) != 3) return std::nullopt;  // no duty pass in such Julys
  // Date_DaysBetween(today, stored); an unknown stored date (0) opens the window at the year's first day
  const int day = day_of_year(date), d = w.duty_from ? days_between(date, w.duty_from) : day;
  if (d < 1) return std::nullopt;
  // As read: 364, and the second scan stops at the wrapped start, so the first stop of a year counts every duty day of the year
  int end = day, start = day - d, wrap = 0;
  if (start < 0) { end = 0x16C; start += 0x16C; wrap = start; }
  DutyDays duty;
  for (int e : t.duty_days) if (start <= e && e < end) duty.last = e, ++duty.count;
  if (wrap) for (int e : t.duty_days) if (e >= 0 && e < wrap) duty.last = e, ++duty.count;
  return duty.count ? std::optional(duty) : std::nullopt;
}

namespace {
// The players of the match his national team had on duty day `day` (NationalTeam_DutyMatchOfDay 0x14151E980; competition 56 only): both squads. They
// are treated like the players of any match of his; the duty rules below leave them out.
std::vector<uint8_t> duty_match_players(const World& w, int day) {
  std::vector<uint8_t> in(w.players.size(), 0);
  const uint32_t job = w.national_job;
  if (job == pes::competition::kInvalidTeamHandle || size_t(day) >= w.day_matches.size()) return in;
  for (int record : w.day_matches[size_t(day)])
    for (const Match& m : w.matches) {
      if (int(m.record) != record || (m.home != job && m.away != job) || regulation_parent_or_self(w, m.reg) != 56) continue;
      for (uint32_t h : {m.home, m.away})
        if (const Team* tm = w.team_of(h)) for (uint32_t idx : tm->roster) in[idx] = 1;
      return in;
    }
  return in;
}

// NationalTeam_DutyStamina (0x14132E7D0) for the daily update on `date`. Every player of a national team gets
// min(100, 60 + (max(field 0x27, 60) / 15 + 1) x the days since the latest duty day). Returns
// the players it set: FUN_14132F690's recovery leaves them out. Before 2026-11-29 the port re-applied the latest duty
// day on every pass and stopped at 100 ("below 100"); the window explains the user-club internationals left at 85..87.
// The per-player test (read 2026-12-02) is
// Player_GetTeamSlot(player, 1) != invalid (a national-team slot). guess: every national roster player holds one (not
// checked per dump); the port sets every roster player (2,346 of 2,346 national players fit on probe 40).
std::vector<uint8_t> duty_stamina(World& w, uint32_t date, std::optional<detail::DutyDays> duty) {
  std::vector<uint8_t> set(w.players.size(), 0);
  if (!duty) return set;
  int days = day_of_year(date) - duty->last;
  if (days < 0) days += 0x16C;
  const auto own = duty_match_players(w, duty->last);
  for (const Team& tm : w.teams)
    if (tm.national)
      for (uint32_t idx : tm.roster) {
        if (own[idx]) continue;
        Player& p = w.players[idx];
        p.stamina = std::min(100, 60 + (std::max(w.dev[idx].f[0x27], 60) / 15 + 1) * days);
        set[idx] = 1;
      }
  return set;
}

// International appearances (record byte +0x149): one for each player who played in a match of two national teams (MatchSim_PostMatch 0x1413340E0,
// MatchSim_UserMatchPost 0x14134AA50), and at a stop one per duty day since the last stop for every other player of a national team
// (MLScene_ProceedStatus 0x1412F42D0).
void add_cap(Player& p, int n = 1) { p.f149 = (p.f149 + n) & 0xFF; }
void duty_caps(World& w, const MlTables& t) {
  const auto duty = detail::international_duty_days(w, t, w.date);
  if (!duty) return;
  const auto own = duty_match_players(w, duty->last);
  for (const Team& tm : w.teams)
    if (tm.national)
      for (uint32_t idx : tm.roster) if (!own[idx]) add_cap(w.players[idx], duty->count);
}
}  // namespace

bool season_event_day(const MlTables& t, uint32_t date) {
  const int day = calendar_row(date);
  return std::any_of(t.season_events.begin(), t.season_events.end(), [&](const auto& e) { return e.day == day || e.day2 == day; });
}

int event_day_status(const World& w, uint32_t date, uint32_t stored, bool august_start) {
  if (w.calendar.size() != kCalendarRows) return 0;
  // The year and month tests and the days since the last stop use today's date, not the queried one.
  const int year = date_year(w.date), month = date_month(w.date);
  const bool may_june_of_odd = (year & 3) == 1 && month >= 5 && month <= 6;  // the low year byte & 3 == 1
  auto is_user = [&](uint32_t handle) { const Team* tm = w.team_of(handle); return tm && tm->user; };
  int status = 0;
  for (const CalendarSlot& slot : w.calendar[size_t(calendar_row(date))]) {  // the row's slots, whatever year they are dated
    if (status == 2) break;
    if (w.job.dismissed) {
      if (slot.type != kCalendarFreeSlot) status = slot.type == 0xD || slot.type == 0x1A ? 2 : 1;
      continue;
    }
    switch (slot.type) {
      case 1: case 0x20: case 3: case 5: case 6: case 8: case 0x12: case 0xD: case 0x1A:
      case 0x17: case 0x1C: case 0x1D: case 0x1E: case 0x2F:
        status = 2;
        break;
      case 0x16: if (!(year == 2020 && month <= 7) && !may_june_of_odd) status = 2; break;
      case 0xC: status = year > 2020 ? 2 : 1; break;
      case 0x19: if (!august_start || year != 2020) status = 2; break;
      case 0x1B: if (year != 2020 || month != 1) status = 2; break;
      case kCallUpDay: if (!may_june_of_odd) status = w.national_job != pes::competition::kInvalidTeamHandle && names_squad(w, w.national_job) ? 2 : 1; break;
      case 0x31: if (w.transfer_stops == 0 && w.national_job == pes::competition::kInvalidTeamHandle) status = 2; break;  // +0x1789480 == 0
      case 2: case 9: {
        // Kind 9 (sessions 130, 131, 145): status 1. With +0x1789480 (World::transfer_stops) == 0 and the queried date today: 2 iff it is
        // the user wake date (+0x1674D94). Otherwise 2 when the setting is 1 (every day), or non-zero and the days from +0x1789474
        // (`stored`) to today (counted only when today is after it) reach it. Then the date equal to +0x1789474 gives 2.
        status = 1;
        const uint32_t stops = w.transfer_stops;
        if (date == w.date && stops == 0) {
          if (date == w.user_wake_date) status = 2;
        } else {
          const int days = date_before(stored, w.date) ? days_between(w.date, stored) : 0;
          if (stops == 1 || (stops != 0 && uint32_t(days) >= stops)) status = 2;
        }
        if (date == stored) status = 2;
        break;
      }
      case 0xE: case 0xF: case 0x10: case 0x11: case 0x13: case 0x1F: case 0x29: case 0x2A: case 0x2B: case 0x2C: case 0x2D: case 0x2E:
      case 0x32: case 0x33: case 0x34: case 0x35: case 0x38: case 0x39: case 0x3A:
        status = 1;
        break;
      case 0x28:  // Competition_Round_IsTeamInFixtures(16, 51, the user's club)
        if (std::any_of(w.matches.begin(), w.matches.end(),
                        [&](const Match& m) { return m.reg == 16 && m.round == 51 && (is_user(m.home) || is_user(m.away)); }))
          status = 2;
        break;
      case 0x36: case 0x37: status = is_user(knockout_winner(w, 1)) ? 2 : 1; break;
      default:
        break;
    }
  }
  if (status == 2 && august_start) status = 1;
  return status;
}

// The 1 January step's contract, retirement-flag and transfer pass (defined in winter_switch.cpp).
size_t run_winter_switch(World& w, const MlTables& t, Xorshift128& rng, int new_year, std::vector<std::string>* agent_issues);
// With the CPU agents: their 1 January pass after the ageing, and the retirees' youth path at the end of the step (winter_switch.cpp).
size_t run_winter_agents(World& w, const MlTables& t, Xorshift128& rng, int new_year, std::vector<std::string>& issues,
                         std::vector<AgentPlanEntry>* plans);
size_t winter_youth_path(World& w, const MlTables& t, Xorshift128& rng, std::vector<std::string>* unsupported);
// The season development again on 1 January, after the ageing (defined in winter_switch.cpp).
void winter_development(World& w, const MlTables& t, Xorshift128& rng);

void career_loaded(World& w, const MlTables& t, const MlOptions& opt) {
  if (!opt.agent_transfers || w.agents.index.built) return;
  if (w.agents.layers_built) w.agents.layers = pes::scout::reload_search_layers(w, t.search, w.agents.layers);
  Xorshift128 unused;  // BuildLayers draws nothing (FINDINGS session 89); the Searcher only needs a generator to exist
  pes::scout::Searcher(w, t, unused).build_index();
}

void detail::day_player_events(DayCtx& ctx, uint32_t date, int deadline_hours) {
  World& w = ctx.w;
  const MlTables& t = ctx.t;
  Xorshift128& rng = ctx.rng;
  const MlOptions& opt = ctx.opt;
  DayReport& R = ctx.R;
  const Team* ut = w.user_team();
  if ((!opt.player_events && !opt.player_event_step) || !ut || !w.scene_active) return;
  if (!first_window_open(w, date).value_or(true)) return;  // behind ComAgent_DailyWorkGate
  PlayerEventDay pd;
  pd.today = date;
  pd.deadline_hours = deadline_hours;
  pd.event_date = calendar_event_dates(w);
  pd.today_has_event_5_or_8 = calendar_has_event(w, 5, date) || calendar_has_event(w, 8, date);  // Date_HasCalendarEvent (dated)
  // FUN_140f2d6f0's yesterday test, dated: the day before the roll date (the row before; row 0's predecessor is outside the table).
  if (calendar_row(date) > 0) {
    const uint32_t y = date_from_day_number_impl(day_number(date) - 1);
    pd.yesterday_has_event_5_or_8 = calendar_has_event(w, 5, y) || calendar_has_event(w, 8, y);
  }
  const PlayerEventHooks* hooks = opt.player_events;
  PlayerEventHooks own;
  std::optional<CareerEventConditions> career;
  PickManagerLists pick_lists;  // the manager's per-step club lists (ResetStep at the step start)
  std::vector<std::string> pick_issues;
  std::optional<pes::scout::DayCalendar> pick_cal;
  if (!hooks) {  // MlOptions::player_event_step: the World's pending vector and the port's own rules
    career.emplace(w, t, date);
    pd.user_league_complete = career->league_complete();
    own.state = &w.player_events;
    own.manager = [&](int type, uint32_t p) { return career->member(type, p); };
    own.tracker_gate = [&](uint32_t p) { return event_tracker_gate(w, p); };
    own.in_exchange = [&](uint32_t p) { return in_exchange_talks(w, p); };
    own.matured_gone = [&](uint32_t p) { return offer_talks_over(w, p); };
    // MLMode_PendingEvents_Cleanup keeps a record while the player is a user-club player or in state 3 (the candidate walk's rule).
    own.in_scope = [&](uint32_t p) { return p < w.players.size() && p < w.dev.size() && (w.players[p].team0 == ut->handle || w.dev[p].state == 3); };
    // Roll's hit order (A7 I2a): the record value (UserOffer_FeeCap with the manager club), PlayerEvent_PickClubs, the picked clubs
    // appended to the manager's excluded list (both lists per step: ResetStep 0x140F622A0), the drop when club0 is invalid or the
    // validity test fails. A cap or a candidate list that is not decidable (a dump-loaded World's entries) keeps the hit without a
    // pick, reported (the behaviour before I2a).
    pick_cal.emplace(w, false, pick_issues);
    own.pick = [&](PendingEvent& e) {
      const std::optional<int32_t> cap = offer_fee_cap(w, t, e.player, w.manager_club);
      if (!cap) { R.unsupported.push_back("player events: fee cap not decidable (tracker entries unknown); hit kept without the club pick"); return true; }
      PickRecord r;
      r.player = e.player;
      r.type = e.type;
      r.value = *cap;
      std::vector<std::array<uint32_t, kPickRecordClubs>> pending;
      for (const PendingEvent& p : w.player_events.pending) pending.push_back(p.clubs);
      PickContext ctx{w, t, *pick_cal, rng, pick_lists, pending, pick_issues, nullptr, date};
      if (!pick_clubs(ctx, r)) { R.unsupported.push_back("player events: club pick not decidable; hit kept without it"); return true; }
      e.clubs = r.clubs;
      e.value = r.value;
      append_excluded(pick_lists, r);
      if (r.club0() == kNoTeamSlot) return false;
      const std::optional<bool> valid = event_valid(ctx, r);
      return valid.value_or(true);
    };
    // A7 I2b (MlOptions::player_event_offers): the maturity hit's offer, queued on the agent's deal queue (ml/agent_queue.h). Not decidable
    // (a dump-loaded World's entries): the hit is flagged as before, reported.
    if (opt.player_event_offers)
      own.on_matured = [&](PendingEvent& e) {
        PickRecord r;
        r.player = e.player;
        r.type = e.type;
        r.clubs = e.clubs;
        r.value = e.value;
        std::vector<std::array<uint32_t, kPickRecordClubs>> pending;
        for (const PendingEvent& p : w.player_events.pending) pending.push_back(p.clubs);
        PickContext ctx{w, t, *pick_cal, rng, pick_lists, pending, pick_issues, nullptr, date};
        const std::optional<std::optional<PassDeal>> offer = build_event_offer(ctx, r);
        if (!offer) { R.unsupported.push_back("player events: the offer is not decidable; the hit is flagged without an offer"); return true; }
        if (!*offer) return false;
        queue_deal(w, **offer);
        ++R.offers_queued;
        return true;
      };
    hooks = &own;
    own.on_lapsed = [&](const PendingEvent& e) {
      World::Message m = player_message(w, msg::kInterestEnded, e.player);
      m.team = e.club0();
      post_message(w, m);
    };
  }
  R.player_events = roll_player_events(player_event_candidates(w), t.pe, pd, *hooks, [&](uint32_t n) { return rng.below(n); });
  for (const std::string& s : pick_issues) R.unsupported.push_back("player events: " + s);
}

bool stops_for_manager(const World& w, uint32_t date) {
  for (const Match& m : w.matches) {
    if (m.date != date || m.played) continue;
    const Team *h = w.team_of(m.home), *a = w.team_of(m.away);
    if (h && a && (h->user || a->user)) return !w.job.dismissed;
  }
  return event_day_status(w, date, w.duty_from, w.august_start) == 2;
}

void run_day(World& w, const MlTables& t, Xorshift128& rng, DayReport* report, const MlOptions& opt) {
  DayReport local;
  DayReport& R = report ? *report : local;
  R = {};
  R.day_before = w.day;
  R.date_before = w.date;
  end_deadline_day(w);  // a day step moves the date: the user chose "proceed" (ml/deadline_day.h)
  career_loaded(w, t, opt);  // the fallback for a driver that steps a loaded World without calling it at load (no-op once built)
  // Calendar correction: ML_DayStep_Outer refills the day table at its start on a day with calendar event 1 (Calendar_DayHasEvent, dated).
  // Provisional: the 1 July step's switch and build run before this step in season_run (their order in the game's day is not read).
  if (calendar_has_event(w, 1, w.date)) calendar_refill(w, t, w.date);
  // The August-start flag (EditData +0x1795D25) as the step starts. ML_DayDriver saves it at 0x1413048CC ([rsp+0x61]) and its gated
  // regions test that copy, D5 even after the flag clear at 0x1413067E6; ML_UserMatch_PostFlow reads the live flag (0x1412FDD39,
  // 0x1412FE479), which has the same value at that point of the day. While it is set the game runs none of: ML_UserClub_DailyStep (user
  // growth, ML_YoungPlayer_WeeklyRoll, ML_UserClub_DailyPointsRoll), MLObjectives_UserMatchPost, the driver's tracker step, the
  // post-match morale pass, MLObjectives_Event19, ML_Finance_DailyUpdate (D1, 0x141304BB6) and ML_UserClub_DailyUpdate (D5,
  // 0x14130681C). Session 133 audit (FINDINGS "Session 133"); confirmed from the assembly and by the July of probe 115
  // (season_start_club_pass_test: no draw, every compared field equal on 1 August).
  const bool august_step = w.august_start;
  w.job.took_over = false;  // still set on 1 July: captured set at that stop, and without its effects in the step after it
  // What the stop shows before the user proceeds: here, so that 1 July's scenes see the season the switch has built.
  if (opt.objective_cycle) {
    if (opt.scene_answer) run_stop_scenes(w, t, opt.scene_answer, opt.manager.carries_out_dismissal, rng, R.scenes);
    else if (const int id = next_scene(w, t, R.scenes); id >= 0) throw std::logic_error("run_day: story scene " + std::to_string(id) + " waits for the manager");
  }
  for (const std::string& s : R.scenes.unsupported) R.unsupported.push_back(s);
  if (opt.manager.acts) opt.manager.acts(w);
  if (must_choose_club(w)) {
    R.must_choose_club = true;
    return;
  }
  if (stops_for_manager(w, w.date)) w.job.last_match = 0xFFFF;  // 0x1412FD300; a stop the game passes by itself keeps it
  if (!august_step) {
    w.scene_active = true;
    followers_proceed(w);
  }
  DayCtx ctx{w, t, rng, opt, R};
  // The step's helpers live on DayCtx (ml_day_internal.h) so the day_competitions.cpp passes share them; these forward to it.
  auto block = [&](Block k, uint32_t item, auto&& body) { ctx.block(k, item, body); };
  auto present = [&](Block k, bool dflt) { return ctx.present(k, dflt); };
  auto file_records = [&](int item, const std::vector<uint32_t>& recs) { ctx.file_records(item, recs); };

  // The stop's day status (FUN_14150D990, kind 9), read by FUN_1412F42D0 before the sim: 2 when the user club plays today
  // (FUN_14151CC70: a match dated today, not yet recorded, both sides valid, a user side) or an event gives 2. With 2,
  // EditData +0x178950D is set and FUN_1412F8E60 stores today in +0x1789474 after MatchSim_RunDay, before ML_DayDriver's
  // daily update (which clears the flag). probes 38 and 40: the predicted flag equals the dump's on 24 of 24 stops.
  // The +4 bit 30 test is not repeated: at the stop no match dated today holds a result yet (the sim sets the bit), and a
  // World record that does is the stop's own result filled in by the caller (ml_consistency copies the user's results).
  const bool stop_status_2 = stops_for_manager(w, w.date);

  // +0x13C >> 6 & 0xFFF rises by one per step for every player who played (flag +0xC bit 22) in a match dated in the step,
  // capped at 3000: probe 44, 1,737 of 1,738 players on one step, the other at the cap (confirmed, 7 steps). Code not found.
  // shortcut: players who came on as substitutes are not tracked, so only starters rise.
  auto bump_f13c = [&](uint32_t idx) {
    Player& p = w.players[idx];
    if (p.f13c < 3000) { ++p.f13c; p.w13c = (p.w13c & ~(0xFFFu << 6)) | p.f13c << 6; }
  };

  // 1. CPU matches dated today.
  bool club_match = false;
  for (Match* due : detail::todays_matches(w)) {
    Match& m = *due;
    if (m.played || m.date != w.date) continue;
    const Team *h = w.team_of(m.home), *a = w.team_of(m.away);
    if (!h || !a) continue;
    // A dismissed manager's club plays as a computer club's matches do (MatchSim_RunDay 0x141333B49): nothing of a match of his follows.
    const bool his_match = (h->user || a->user) && !w.job.dismissed;
    // After the user's match (0x1412FD680, sim thread) the CPU opponent's stamina is back at 100: probe 44 days 214,
    // 216 and 219, every opponent player below 100 the day before is at 100 the day after.
    // In a match of his national team the opponent's players who belong to his club are left out (0x1412FD680, static).
    // shortcut: the interim post-match write (record 850: 32) is not modelled.
    auto user_match_done = [&] {
      for (const Team* tm : {h, a})
        if (!tm->user)
          for (uint32_t idx : tm->roster)
            if (w.players[idx].team0 != w.manager_club) w.players[idx].stamina = 100;
    };
    if (his_match && !opt.sim_user_matches) {
      R.user_matches_skipped.push_back(m.record);
      user_match_done();
      // The XI that played: the loaded lineup of a recorded match, else the stored starters (shortcut: substitutes are not known then).
      auto xi_of = [&](const Team* tm, size_t side) {
        if (!m.lineup[side].empty()) return m.lineup[side];
        std::vector<uint32_t> xi;
        for (size_t k = 0; k < 11; ++k)
          if (tm->slots[k] < tm->roster.size()) xi.push_back(tm->roster[tm->slots[k]]);
        return xi;
      };
      // The user's side loses stamina as in the simulated branch below (probe 44 days 1 -> 2: 11 of 11 user starters
      // dropped 19 to 21 in the step of a user match the model skipped). f13c rises for everybody who played.
      for (size_t side = 0; side < 2; ++side) {
        const Team* tm = side == 0 ? h : a;
        const auto xi = xi_of(tm, side);
        m.lineup[side] = xi;
        for (uint32_t idx : xi) {
          bump_f13c(idx);
          if (tm->national) add_cap(w.players[idx]);
          if (tm->user) w.players[idx].stamina = pes::team::post_match_stamina(w.players[idx].stamina, 90, w.dev[idx].f[0] == 0);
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
      const auto rw = w.reg_words.find(m.reg);  // 0x144ADC450
      const bool et_away = m.rules.leg == 1 && rw != w.reg_words.end() && (rw->second.w304 >> 6 & 1) &&
                           !((m.reg == 10 || m.reg == 0x4E) && m.round == 0x35);
      // Lineup_IsTodaysUserMatch (0x1415042F0): the CPU side of the user club's match of the day searches with the user-match flag
      // (probe 67: equal to the emulated Team_AutoSelectLineup on both captured user matches and three perturbed lineups).
      auto sh = sim_team(w, *h), sa = sim_team(w, *a);
      sh.user_match = sh.cpu && his_match;
      sa.user_match = sa.cpu && his_match;
      const auto out = pes::match::sim_cpu_match(sh, sa, m.rules, t.rating, rng, et_away);
      m.home_goals = out.goals.home;
      m.away_goals = out.goals.away;
      m.goals = out.goals;
      for (int k : out.xi_home) m.lineup[0].push_back(h->roster[size_t(k)]);
      for (int k : out.xi_away) m.lineup[1].push_back(a->roster[size_t(k)]);
      for (const auto& [side, tm, xi, stats] : {std::tuple{0, h, &out.xi_home, &out.stats_home}, std::tuple{1, a, &out.xi_away, &out.stats_away}})
        for (size_t k = 0; k < xi->size() && k < 17; ++k) {
          const uint32_t idx = tm->roster[size_t((*xi)[k])];
          const auto& s = (*stats)[k];
          m.result[size_t(side)][k] = {uint64_t(w.players[idx].id30) << 32 | idx, 90, s.rating, true, s.goals, s.assists, s.role};
        }
      m.has_result = true;
      // shortcut: the final XI stands for the entries flagged as played; players substituted off are not tracked.
      for (const auto& side : m.lineup)
        for (uint32_t idx : side) {
          bump_f13c(idx);
          if (h->national) add_cap(w.players[idx]);
        }
      // Team_AutoSelectLineup writes the CPU side's starters into its formation slot map (slots 0..10), which later
      // readers of the day (the weekly roll's XI flag) see.
      for (auto [tm, st] : {std::pair<Team*, const std::array<int, 11>*>{w.team_of(m.home), &out.start_home},
                            std::pair<Team*, const std::array<int, 11>*>{w.team_of(m.away), &out.start_away}})
        if (tm && !tm->user) {
          set_starters(*tm, *st);
          std::array<int, 40> map;  // then its Lineup_FinaliseA on that XI
          for (size_t s = 0; s < 40; ++s) map[s] = tm->slots[s] == squad_detail::kEmpty ? -1 : int(tm->slots[s]);
          const int c = pes::match::lineup_captain(sim_team(w, *tm), map, tm->captain == squad_detail::kEmpty ? -1 : int(tm->captain));
          tm->captain = c < 0 ? squad_detail::kEmpty : uint8_t(c);
        }
    });
    if (his_match) user_match_done();
    // Player_PostMatchStaminaLoss: only the user club loses stamina, before the day's fatigue roll (probe 40 days 149
    // and 177: the roll counts the XI). shortcut: the stored XI plays 90 minutes and nobody else plays.
    for (const Team* tm : {h, a})
      if (tm->user)
        for (size_t k = 0; k < 11; ++k)
          if (tm->slots[k] < tm->roster.size()) {
            const uint32_t idx = tm->roster[tm->slots[k]];
            w.players[idx].stamina = pes::team::post_match_stamina(w.players[idx].stamina, 90, w.dev[idx].f[0] == 0);
          }

    m.played = true;
    ++R.matches_played;
    update_competition_slots(w, m, SlotUpdateSource::Record);  // Competition_TeamSlot_UpdateFromRecord (call site in the match post not read)
    // A first leg feeds its return leg with the first-leg goals.
    if (m.rules.leg == 0)
      for (Match& n : w.matches)
        if (legs_of_one_tie(m, n)) {
          n.rules.first_home = m.goals.away + m.goals.et_away;
          n.rules.first_away = m.goals.home + m.goals.et_home;
        }
    club_match = club_match || (!h->user && !a->user && h->kind != 0);
  }

  // The manager store's stop purge (0x1412F8780, ml/messages.h): MLScene_MatchDayPrep_StoreStatusDate runs it after MatchSim_RunDay, so before
  // every message of the user's match and of ML_DayDriver.
  if (stop_status_2) messages_keep_only(w, kStopPurgeKeep);
  messages_match_day(w);
  const std::vector<World::Message> store_before = w.messages;

  // The next stop day (matches or calendar events).
  const int64_t today = day_number(w.date);
  int64_t next = next_stop_day(w, today);
  // Calendar correction: ML_DayDriver refills the day table when its day advance changes the year (1 January, day word 0), before that
  // date's events are read. The port's step may pass 1 January, so the refill runs as of 1 January when the step's range reaches it, and
  // the stop is recomputed (the fill only adds slots dated from 1 January on and prunes slots over 365 days old: earlier dates of the step
  // read the same slots; it is idempotent for the same date).
  if (const int64_t jan1 = day_number(make_date(date_year(w.date) + 1, 1, 1)); w.calendar.size() == kCalendarRows && (next <= 0 || next >= jan1)) {
    calendar_refill(w, t, date_from_day_number(jan1));
    next = next_stop_day(w, today);
  }
  bool found = next > 0;
  uint32_t next_date = found ? date_from_day_number(next) : 0;
  if (opt.stop_date && day_number(opt.stop_date) > today) { next = day_number(opt.stop_date); next_date = opt.stop_date; found = true; }
  const int days = found ? int(next - today) : 1;
  R.days_passed = days;
  R.advanced = found;

  // A7 stage 1: the user club's block of MLMode_DailyComponentsStep (0x140F67630), first on a date, before scouting and the agents: run in 8a
  // for every date the step reaches. DailyStepFirst (renewals, bids; not ported) precedes the tracker's daily step. Nothing runs on an empty tracker.
  // A7 stage 2b (MlOptions::user_renewals): DailyStepFirst's requests on event-6 days, then the tracker step. The automatic acceptance on
  // event-5 / 8 days runs later, in ML_DayDriver's tracker step (see `driver_tracker_step` before the scout block).
  auto user_block = [&](uint32_t date) {
    if (opt.user_renewals) {
      renewal_prune_entries(w);
      if (day_has_event(w, date, kEventRenewals)) renewal_daily_first(w, t, date, rng, &R.deals, &R.unsupported);
    }
    user_tracker_day(w, t, date, R.deals);
  };

  // 1b. The user club's training growth (ml/user_growth.h): ML_UserClub_DailyStep's per-player loop, which runs before its young-player
  // roll and its points draw. Gate (0x1412FE479-0x1412FE49A): the August-start flag clear, game kind 9 or 10, and FUN_1412E2640 (an
  // allocation, non-null). No draws. The gate covers the whole of ML_UserClub_DailyStep, so steps 2 and 3 too: ML_YoungPlayer_WeeklyRoll
  // (0x1412DDC40) and ML_UserClub_DailyPointsRoll (0x1412DF260) have DailyStep as their only caller (IDA xrefs, session 133).
  if (!august_step) {
    UserGrowthReport ug = user_growth_step(w, t, uint32_t(days));
    for (auto& s : ug.issues) R.unsupported.push_back(std::move(s));

    // 2. Weekly young-player roll (ML_YoungPlayer_WeeklyRoll).
    if (weekly_due(w.day, days))
      block(Block::Weekly, 0, [&] {
        const std::vector<uint32_t> hits = pes::team::weekly_young_roll(roll_teams(w), t.roll, rng);
        R.weekly_hits = hits.size();
        for (uint32_t idx : hits)  // 0x1412DE1B0: no post while a message of this id lives
          if (std::none_of(w.messages.begin(), w.messages.end(), [](const World::Message& m) { return m.id == msg::kGrowthSpurt; }))
            post_message(w, player_message(w, msg::kGrowthSpurt, idx));
      });

    skill_training_step(w, t, uint32_t(days));

    // 3. ML_UserClub_DailyPointsRoll (0x1412DF260; ml/user_training.h training_points_roll). One Below(100) on every logged stop (probe 38
    // 5 of 5, probe 39 5 of 5, probe 40 19 of 19): every captured entry is at progress 40 with its StyleKey equal to the target, or has
    // key 0.
    block(Block::UserPoints, 0, [&] { training_points_roll(w, t.training, uint32_t(days), rng, &R.unsupported); });
  }

  // 3b. The user-team development pass (FUN_141328ED0, ml/user_dev_pass.h): before the sample, after the day's ability writers, on the
  // day being finished (w.date before the advance below). No draws. diag_d2b (private-reference/b10): 3,728 user-club player-days of
  // probes 38-45, pairs / phase / bucket exact. Their common caller (0x141329B90) returns before both while today is before the season
  // start (EditData +0x178946C), so neither runs in the July of a new August-start career (probe 115: no player's progress changes).
  awards_day(w, t);  // EventCompeResultListener on event 11, which ML_DayDriver sends just before that caller (0x141304B3B)
  players_of_year_day(w, t, rng);
  coach_of_year_day(w, rng);
  const bool before_season = !is_invalid_date(w.season_start) && date_before(w.date, w.season_start);
  if (!before_season) {
    const UserDevPassReport ud = user_dev_pass(w, t);
    for (const auto& s : ud.issues) R.unsupported.push_back(s);
    R.user_dev_phase_changes += ud.phase_changes;
  }

  // 4. Daily development sample.
  if (!before_season) block(Block::DevSample, 0, [&] {
    // Not stored: the original compares his team slot 0 with the manager's club here (EditData_FindTeamByKind kind 3).
    for (size_t i = 0; i < w.dev.size() && i < w.players.size(); ++i) w.dev[i].user_club = w.players[i].team0 == w.manager_club;
    apply_sample_marks(w, t.dev);  // the sample scan's mark branch (dev_pass.h); no draws
    for (const auto& s : pes::team::daily_dev_sample(w.dev, t.dev, t.rating, rng)) {
      w.dev[s.index].progress = s.progress;
      if (s.stepped) {  // a step also writes the record bytes (+0x151..+0x154), then PlayerDev_NextPhase(p, 0, 0) and the bucket
        for (size_t k = 0; k < 4; ++k) w.dev[s.index].pairs[k] = int8_t(s.record[k]);
        phase_after_step(w.dev[s.index], t.dev);
      }
      R.dev_stepped += s.stepped;
    }
  });

  // ML_DayDriver's MLDay_TrackerComponentsStep (0x140F67E10, called at 0x14130530B): the bonus clauses (0x140F56B80), UserClubTracker_SweepWakeDate (0x140F05840), then
  // UserClubTracker_AcceptRenewals (0x140F04540 via 0x140F04C60), then ScoutComponent_CallerB, then the agent parts (0x140F2E230,
  // ComAgent_DailyClubPass: run_agents_driver_step below, with the agents on; ComAgent_SendDueNegotiations is not here). The driver skips the whole region 0x141304BC1-0x14130562A while
  // the August-start flag it read at its start (+0x1795D25 at 0x1413048CC; test 0x141304BB6) is set (session 131, renewal order).
  // MLStepContext_Flag4, which also gates the sweep, is taken as clear, as for the step's other gated parts.
  const bool driver_step = !august_step;
  if (driver_step) {
    pay_bonus_clauses(w, w.date, &R.unsupported);
    std::vector<std::string> cal_issues;
    const pes::scout::DayCalendar cal(w, false, cal_issues);
    sweep_wake_date(w, cal, &R.unsupported);
    for (std::string& s : cal_issues) R.unsupported.push_back("wake date: " + s);
    if (opt.user_renewals) renewal_accept_day(w, w.date, &R.deals, &R.unsupported);
  }

  // ScoutComponent_CallerB after the development sample: one Below(1000) at 0x140F1DDD9 per active scout record (probe 38 5 of 5,
  // probe 40 19 of 19 stops: one active record). MlOptions::scout_day runs the check (scout/scout_day.h); off, the placeholder draws
  // the one Below(1000) only. shortcut: placeholder for the bare test options; a career sets scout_day.
  if (!driver_step) {
    // skipped with the driver's tracker step (August-start flag set)
  } else if (opt.scout_day) {
    block(Block::Scout, 0, [&] {
      const auto sd = pes::scout::scout_day(w, t, stop_status_2, rng);
      R.scout_steps += sd.steps;
      for (const auto& s : sd.issues) R.unsupported.push_back(s);
    });
  } else {
    block(Block::Scout, 0, [&] { rng.below(1000); });
  }
  if (driver_step && opt.agent_transfers && stop_status_2) {
    block(Block::Agents, 0, [&] {
      const auto a = pes::scout::run_agents_driver_step(w, t, rng);
      R.agent_deals += a.deals.size();
      R.offers_posted += a.posted_incoming;
      R.agent_plans.insert(R.agent_plans.end(), a.plans.begin(), a.plans.end());
      for (const std::string& s : a.issues) if (std::find(R.agent_issues.begin(), R.agent_issues.end(), s) == R.agent_issues.end()) R.agent_issues.push_back(s);
    });
  }

  // The last part of the tracker step: the manager takes the post he has chosen (ml/manager_offers.h). His match of the day still counts for the post he
  // had it in (ML_UserMatch_PostFlow runs before the driver).
  if (opt.objective_cycle) manager_match_played(w, !august_step);
  const bool new_post = driver_step && manager_offers_leave_day(w, t, w.date, rng, &R.unsupported);
  if (new_post) calendar_new_club(w, t);  // shortcut: the game does this after the day's finances; no event it removes falls on a day of offers

  // 5. Post-match morale pass (0x141321110, ML_PostMatch_MoralePass; formerly misnamed ML_UserTeam_MonthPass): today's matches in the day table's
  // order; each side that is a club and not the user club, its final XI in slot order: Below(100) < 20 -> morale +1
  // (entries flagged as played; every CPU lineup entry is). probe 38/40: draw counts equal the log in 22 of 22 spans.
  // In the driver's region D1 (0x141305409), skipped while the August-start flag is set.
  if (!august_step) {
    std::vector<uint32_t> movers;
    for (const Match* m : detail::todays_matches(w)) {
      if (!m->played || m->date != w.date) continue;
      for (int side = 0; side < 2; ++side) {
        const Team* tm = w.team_of(side == 0 ? m->home : m->away);
        if (!tm || tm->user || tm->non_club) continue;
        for (uint32_t idx : m->lineup[side]) movers.push_back(idx);
      }
    }
    if (present(Block::MonthPass, !movers.empty())) block(Block::MonthPass, 0, [&] {
      for (uint32_t idx : movers)
        if (rng.below(100) < 20) { Player& p = w.players[idx]; if (p.morale < 100) set_morale(p, p.morale + 1); ++R.morale_up; }
    });
  }

  detail::day_results(ctx);

  // In-season knockout draws: CL, EL, Libertadores and AFC rounds drawn from today's tie winners (day_competitions.cpp).
  day_knockout_draws(ctx);

  // Season-end playoffs: England and Spain promotion (regs 83, 84), Chile (160, 161), Italy (85) and the European play-offs (period 23), in that order (day_competitions.cpp).
  day_playoffs(ctx);

  // CL and EL group stages, built the day the last reg 2 return legs are played (day_competitions.cpp).
  day_group_stages(ctx);

  // CL, EL, Libertadores and AFC knockout stages from the group tables, then the World Cup knockout (day_competitions.cpp).
  day_knockouts(ctx);

  // Next season's Libertadores and AFC lists, groups and playoff, and this season's Club World Cup (day_competitions.cpp).
  day_next_continental(ctx);

  // Knockout brackets: the playoff finals of regs 83 and 84, then every fixed bracket's next round (day_competitions.cpp).
  day_brackets(ctx);

  // The season-end draw on the day of event 0x38 (draws only; day_competitions.cpp).
  day_season_end_draw(ctx);

  // International Champions Cup entrants on the day of event 0x32; their fixtures are filed after the transfer area (day_competitions.cpp).
  const bool icc_new = day_icc_entrants(ctx);

  // 6. Injury countdown. Steps 6 and 7 are ML_UserClub_DailyUpdate (0x141330140), whose only caller is the driver's region D5
  // (0x14130681C), skipped while the August-start flag is set. Inside it Player_InjuryCountdown also needs byte +0x1787A4D and today
  // other than the season start +0x178946C: shortcut: both taken as met (the season start is a constructor date, and the August-start
  // gate covers the step that reaches it in an August-start career; the byte is not read by the port, like +0x1787A4E below).
  // Its messages carry the date the step reaches (ML_UserClub_DailyUpdate runs after the day advance).
  const uint32_t reached = found ? next_date : date_from_day_number_impl(today + 1);
  // Runs rules the step evaluates before it reaches their date, and gives the records they post that date.
  const auto dated = [&w](uint32_t date, auto&& rules) {
    const std::vector<World::Message> before = w.messages;
    rules();
    for (size_t i = 0; i < before.size(); ++i)
      if (w.messages[i].id != 0xFF && w.messages[i] != before[i]) w.messages[i].date = date;
  };
  std::vector<bool> healed(w.players.size());  // the function's own list: a player back on this day is left out of its fatigue roll
  if (!august_step)
    for (uint32_t idx = 0; idx < w.players.size(); ++idx) {
      Player& p = w.players[idx];
      const bool out = p.days_out != 0;
      p.days_out = pes::team::injury_countdown(p.days_out, days);
      healed[idx] = out && p.days_out == 0;
      if (!healed[idx] || p.team0 != w.manager_club) continue;
      World::Message m = player_message(w, msg::kInjuryHealed, idx);
      m.date = reached;
      post_message(w, m);
    }
  // Player_InjuryCountdown's fatigue roll: every club side (team +0x420 & 0x1C000000 clear), every available player
  // below 100 stamina, Below(100) < int(((100 - st) * ((2 - res) * 0.15 + 0.33) + 0.7 - injured * 0.2) * days * 0.01)
  // in float32 -> out for Below(13) + 7 days. probe 38/39/40: roll counts equal the log in 25 of 30 spans.
  if (!august_step) {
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
        if (w.players[idx].days_out == 0 && !healed[idx] && w.players[idx].stamina < 100) { roll.push_back({idx, first ? injured : -1}); first = false; }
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
        const float f = ((float(100 - p.stamina) * ((2.0f - float(w.dev[idx].f[0x29])) * 0.15f + 0.33f) + 0.7f) -
                         float(total) * 0.2f) * float(days) * 0.01f;
        if (int(rng.below(100)) < int(f)) {
          p.days_out = int(rng.below(13)) + 7;
          // FUN_14150F7D0's injury type: one more draw (probe 75 confirmed the stored days); only the messages carry it.
          World::Message m = player_message(w, msg::kInjury, idx);
          m.w28 = uint16_t(pes::team::injury_type(p.days_out, rng));
          m.team = p.team0;
          m.w2c = m.date = reached;
          post_message(w, m);
          if (p.team0 == w.manager_club) { m.id = msg::kInjuryUser; post_message(w, m); }
          ++R.injuries; ++total;
        }
      }
    });
  }

  // MLScene_MatchDayPrep_StoreStatusDate (0x1412F8E60) stores today into +0x1789474 on a stop with day status 2, right after its message purge above.
  // shortcut: the port stores it here, after the readers of the day's first half, which see the stop's own status through stop_status_2.
  if (stop_status_2) w.duty_from = w.date;

  if (found) {
    // 7. ML_UserClub_DailyUpdate (0x141330140) after the fatigue roll: in kind 9 NationalTeam_DutyStamina, then
    // FUN_14132F690: every player record below 100 stamina that the duty did not set recovers for the step's days
    // (EditData +0x1789508; Player_RecoverStamina). Then the condition pass for the teams of the next date, match-record
    // order. shortcut: the gate byte EditData +0x1787A4E (set in every dump) is taken as set. All of step 7 up to the boost is skipped
    // while the August-start flag is set (see step 6); the user-match roll after it is ML_UserMatch_Prepare, which the driver calls
    // after D5 (0x141306887) whatever the flag (probable: the Below(100)'s site is not placed).
    if (!august_step) {
      const auto duty = detail::international_duty_days(w, t, next_date);
      const auto duty_set = duty_stamina(w, next_date, duty);
      for (size_t i = 0; i < w.players.size(); ++i)
        if (!duty_set[i] && w.players[i].stamina < 100)
          w.players[i].stamina = pes::team::recover_stamina(w.players[i].stamina, w.dev[i].f[0x27], days);
      internationals_back_message(w, next_date, duty.has_value());
    }
    std::vector<uint32_t> handles;
    const Match* user_match = nullptr;
    const Team* ut = w.user_team();
    const auto his = [&](uint32_t h) { const Team* tm = w.team_of(h); return tm && tm->user; };  // his club or his national team (0x14151ADC0)
    for (const Match& m : w.matches) {
      if (m.date != next_date) continue;
      handles.push_back(m.home);
      handles.push_back(m.away);
      if (!user_match && ut && (his(m.home) || his(m.away))) user_match = &m;
    }
    if (!august_step && !handles.empty()) block(Block::Condition, 0, [&] {
      for (uint32_t h : handles) {
        Team* tm = w.team_of(h);
        if (!tm) continue;
        std::vector<pes::team::ConditionInput> in;
        for (uint32_t idx : tm->roster) in.push_back({w.players[idx].stamina, w.dev[idx].f[0x28]});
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
    if (!august_step && user_match) {
      const uint32_t opp = his(user_match->home) ? user_match->away : user_match->home;
      if (const Team* o = w.team_of(opp); o && !o->user)
        for (uint32_t idx : o->roster) {
          Player& p = w.players[idx];
          const uint32_t last = last_played_match(w, idx, next_date);
          if (!last) continue;
          const int64_t v = w.dev[idx].f[0x27] - 10 + 3 * (day_number(next_date) - day_number(last));
          p.stamina = int(v < 0 ? 0 : v > 100 ? 100 : v);
        }
    }

    // 8. Condition boost for the user club on its match day.
    if (!august_step && user_match && detail::boost_regulation_allowed(w, int(user_match->reg)) && present(Block::Boost, true)) {
      block(Block::Boost, 0, [&] { std::tie(R.boost_raises, R.boost_derby) = detail::boost_user_club(w, t, ut->handle, *user_match, next_date, rng); });
    }
    // 0x14154F670 (from 0x1415251E0): one unconditional Below(100) when the pass date holds the user club's match,
    // any competition (probe 38 days 74, 76, 83; probe 40 days 176, 178). shortcut: draw only, the rest not read.
    // Then ML_UserMatch_Prepare's FUN_141551080 shuffles its id list (detail::user_match_pass_ids: length - 1 Next, 0x14475D985) and
    // 0x144AEB2C0 draws Below(3) (game kinds 9-10; 0x144AEB2F5); both only fill the match's presentation settings (read 2026-11-28).
    if (user_match) block(Block::UserMatchRoll, 0, [&] {
      rng.below(100);
      std::vector<uint32_t> ids(size_t(detail::user_match_pass_ids(w, *user_match)));
      pes::competition::shuffle_msvc(ids, rng);
      rng.below(3);
    });
  }

  // The retirement-flag roll (detail::roll_retirement_flags, FUN_140FD0550), on the events of the days the step passes (today, next]:
  // 0xE (31 December, europe-zone clubs and free players) and 0x10 (30 June, the other clubs). probe 40: the 30 June roll's 3,000 draws
  // follow the step's transfer-area draws (block 9), so it runs there; 31 December precedes the new year's step (8b), so a step into a
  // new year runs it before the winter switch.
  int roll_events = 0;  // bit 0: 0xE, bit 1: 0x10
  uint32_t roll_date = reached;
  for (int64_t d = today + 1; d <= (found ? next : today + 1); ++d)
    for (uint16_t ty : calendar_day_events(w, date_from_day_number_impl(d)))
      if (ty == 0xE || ty == 0x10) {
        roll_events |= ty == 0xE ? 1 : 2;
        roll_date = date_from_day_number_impl(d);
      }
  auto roll_flags = [&](bool europe) {
    if (t.rating.complete()) block(Block::Transfer, 1, [&] { dated(roll_date, [&] { detail::roll_retirement_flags(w, t, europe, rng); }); });
  };
  const bool new_year_step = ((found ? next_date : date_from_day_number_impl(today + 1)) & 0xFFFF) != (w.date & 0xFFFF);
  if (new_year_step && (roll_events & 1)) { roll_flags(true); roll_events &= ~1; }

  // 8a. The user's side of MLMode_DailyComponentsStep (0x140F67630), one date at a time: the tracker, the answers due (ComAgent_SendDueNegotiations
  // 0x140F94460), later the player events, the clubs' agents, the manager's agents and the deals due (TransferManager_RunDueDeals), all before the
  // user's stop (probe 99c: a deal due on 5 July is executed in the step from 4 to 5 July, after that day's 44 deals of the computer clubs).
  // On a day of a transfer window the due deals follow that day's agents (the January loop below, run_until in summer).
  // shortcut: on the dates the step passes, scouting, the player events and the agents outside a window do not run (once per stop), so their
  // interleaving with the user's deals of those dates is not the game's. The July of a new August-start career has no ML_DayStep_Outer on its
  // passed dates (next_stop_day).
  const auto in_january_window = [](uint32_t d) { return date_month(d) == 1 && date_day(d) >= 2; };
  const auto in_summer_window = [&](uint32_t d) { return opt.summer_days_follow && (date_month(d) == 7 || date_month(d) == 8); };
  const auto due_deals = [&](uint32_t d) { detail::due_deals(w, t, d, rng, R.deals, R.unsupported); };
  const auto new_club_calendar = [&](uint32_t d) {  // ML_DayStep_Outer, after the daily components
    if (!w.job.took_over || w.august_start) return;
    w.treble_noted = false;
    calendar_refill(w, t, d);
  };
  if ((!w.deals.empty() || opt.user_renewals) && found && !august_step)
    for (int64_t d = today + 1; d < next; ++d) {
      const uint32_t dd = date_from_day_number_impl(d);
      dated(dd, [&] {
        user_block(dd);
        send_due_negotiations(w, t, dd, rng, &R.deals, &R.unsupported);
      });
      if (!in_january_window(dd) && !in_summer_window(dd)) due_deals(dd);
    }
  // On 1 January the players are a year older by the user's block (probe 95: the dump inside the user's renewal requests).
  if (!new_year_step) dated(reached, [&] { user_block(reached); });

  // The reached date's scouting post, the answers due and the daily player-event roll (PlayerEvent_DailyStep_ML; its date is the step's end date),
  // before the clubs' agents.
  const auto before_agents = [&] {
    if (opt.scout_day) dated(reached, [&] { pes::scout::scout_post_day(w, t, reached, R.unsupported); });
    dated(reached, [&] { send_due_negotiations(w, t, reached, rng, &R.deals, &R.unsupported); });
    if (present(Block::Transfer, true)) block(Block::Transfer, 0, [&] { dated(reached, [&] { detail::day_player_events(ctx, next_date, 0); }); });
  };

  // 8b. The step into a new calendar year: every player record in use gets age + 1 and +0x13C bits 4 and 5 cleared,
  // before the player-event roll (probe 45 dump 20 -> edit45_se8, 1 January: 17,289 of 17,289 records in use,
  // 0 of 7,712 unused; bits cleared on 1,983 of 1,983). Code not found. probable.
  if (new_year_step) {
    const int new_year = int((found ? next_date : date_from_day_number_impl(today + 1)) & 0xFFFF);
    // Contracts, the retirement flag and the behaviour model's winter moves see the ages before the ageing (the renewals add the year themselves).
    const uint32_t new_year_day = make_date(new_year, 1, 1);
    const auto coach_market = coach_market_clubs(w);  // by the tables before the builds below
    block(Block::WinterSwitch, 0, [&] {
      dated(new_year_day, [&] { R.agent_deals += run_winter_switch(w, t, rng, new_year, opt.agent_transfers ? &R.agent_issues : nullptr); });
    });
    for (size_t i = 0; i < w.players.size() && i < w.dev.size(); ++i)
      if (w.dev[i].present) { detail::set_age(w, uint32_t(i), w.players[i].age + 1); w.players[i].w13c &= ~0x30u; }
    dated(new_year_day, [&] { user_block(new_year_day); });
    before_agents();
    if (opt.agent_transfers)
      block(Block::WinterSwitch, 1, [&] {
        dated(new_year_day, [&] { R.agent_deals += run_winter_agents(w, t, rng, new_year, R.agent_issues, &R.agent_plans); });
      });
    if (manager_offers_due(w, new_year_day)) block(Block::Coaches, 1, [&] { manager_offers_day(w, t, new_year_day, rng); });
    due_deals(new_year_day);
    new_club_calendar(new_year_day);
    // The season events due on day 0 (include table keys 1, 2 and 4: calendar-year leagues, the Libertadores and AFC
    // families) rebuild their regulations: ResetRegulation (0x141363040, from FillEntrantLists) frees every match record
    // of each. probe 45 dump 20 -> edit45_se8: all 3,194 records of the 45 listed regulations that hold records are gone,
    // none of the 2021-22 regulations (key 0, 3, 5 ...) lose one. edit45_se8 is a snapshot in the middle of the step; the
    // SetEntrants log of the same step and the dump of 21 February 2022 hold the new lists and records (the build below).
    if (!t.year_turn_regs.empty()) {
      // The continental families' old-year records go here (the 31 December builds of regs 8 / 15, dated in the new year, stay); the build frees the
      // other regulations itself, after it has read their final tables.
      std::vector<int> continental;
      for (int r : t.year_turn_regs) if ((r & 0x3FF) == 8 || (r & 0x3FF) == 9 || (r & 0x3FF) == 15) continental.push_back(r);
      drop_regs(w, continental, new_year);
      block(Block::Filing, 0, [&] {
        const auto keys = season_team_keys(w, t);
        if (const SeasonBuildReport b = run_year_build(w, t, new_year, rng, &keys); b.undated)
          R.unsupported.push_back("1 January build: " + std::to_string(b.undated) + " matches in rounds the game's calendar does not have");
      });
    }
    // MLSeason_DevelopAll runs after the season events in ML_DayStep_Outer: the builds above read the ratings before it.
    block(Block::WinterDevelopment, 0, [&] { winter_development(w, t, rng); });
    drop_skill_targets(w);
    if (opt.agent_transfers) block(Block::WinterSwitch, 2, [&] { dated(new_year_day, [&] { winter_youth_path(w, t, rng, &R.unsupported); }); });
    // probable: after Retirement_YouthPath, as on 1 July (the same listener; no capture logs the draws of a 1 January).
    block(Block::Coaches, 0, [&] { coach_market_day(w, t, coach_market, new_year_day, rng); });
  }

  // 9. The same on every other date.
  if (!new_year_step) before_agents();

  // A7 I2b (docs/a7-path-i-criteria-2026-12-12.md 8.1 item 5): ComAgent_DailyClubPass's flush at
  // the end of the agents' block, right after the player-event step. On a T7 agents day the T7 day (scout::run_agents_day, run after this
  // step for the same date) queues its plans and flushes instead, so the queue is drained once.
  if (opt.player_event_offers && !w.agents.deal_queue.empty() && !(opt.agent_transfers && pes::scout::transfer_window_date(next_date))) {
    dated(next_date, [&] {
      const FlushReport f = flush_agent_deals(w, t, next_date, &rng, &R.deals);
      R.offers_posted += f.posted_incoming;
      for (const std::string& s : f.issues) R.unsupported.push_back("agent queue: " + s);
    });
  }

  if (roll_events & 1) roll_flags(true);
  if (roll_events & 2) roll_flags(false);

  // The manager's agents after the clubs' agents (probe 40: the draws of 13 and 28 June 2021 stand here), for every day the step passes. The days of a
  // transfer window follow that day's clubs instead: 1 January above, the window loop below, run_season_switch_post (1 July) and run_until (2 July to
  // 31 August).
  for (int64_t d = today + 1; d <= day_number(reached); ++d)
    if (const uint32_t date = date_from_day_number(d); date_month(date) != 7 && date_month(date) != 8 && date_month(date) != 1 && manager_offers_due(w, date))
      block(Block::Coaches, 1, [&] { manager_offers_day(w, t, date, rng); });
  if (!new_year_step && !in_january_window(reached) && !in_summer_window(reached)) due_deals(reached);
  if (!new_year_step) new_club_calendar(reached);

  // The ICC groups' fixtures, right after the transfer area on the day day_icc_entrants stored new lists (day_competitions.cpp).
  day_icc_fixtures(ctx, icc_new);

  // Reg 106's next edition on season event 7 (27 December) (day_competitions.cpp).
  day_reg106(ctx, found, next_date, today);

  // Reg 103, the user club's yearly friendly, on the day of calendar event 0x13 (day_competitions.cpp).
  day_reg103(ctx, found, next_date, today);

  // Reg 108, the exhibition match, on the day of calendar event 0x36 (day_competitions.cpp).
  day_reg108(ctx, found, next_date, today);

  // The World Cup qualifiers (event day 216) and the World Cup group stage (season event 10) (day_competitions.cpp).
  day_world_cup(ctx, found, next_date, today);

  // B7a: the owner objectives after today's matches (MlOptions::objective_cycle). ML_UserMatch_PostFlow's EvaluateMatchTasks (the
  // user's match, ids 2, 6, 15..34), then ML_DayDriver's Event19 and EvaluateFlagged with today's date (probes 43 and 74: the day step
  // activates before the user's match, the results follow it the same date). shortcut: their order against ML_Finance_DailyUpdate
  // inside ML_DayDriver is not read; they share no input but the records (the owner reward reads states on event 0x20 days).
  // (UserClubTracker_SweepWakeDate runs in the driver's tracker step before the scout block, session 131.)
  // While the August-start flag is set both halves are skipped: MLObjectives_UserMatchPost behind ML_UserMatch_PostFlow's live-flag test
  // (0x1412FDD39) and Event19 in the driver's region D1 (0x141305448). probable for manager_streaks_after_match (its place in the gated
  // block is not read).
  if (opt.objective_cycle && !august_step && !new_post) {  // a new post begins without objectives and without series
    const ObjectiveMatch block_today = objective_match_today(w);
    objectives_match_tasks(w, t, block_today, R.objectives);
    manager_streaks_after_match(w, block_today);  // 0x14132E2A0 after EvaluateMatchTasks
    objectives_event19(w, t, block_today, R.objectives);
    manager_streaks_day_driver(w);  // ML_DayDriver: after Event19 (0x141305448) in the same pass
  }
  if (!august_step) title_races_after_match(w);  // 0x14134EDC0, after the club's match

  // The user club's per-match income, owner reward and stage prizes (ML_Finance_DailyUpdate runs with the date the step
  // starts from: the 27 June owner reward of probe 40 appears in the 26 -> 27 June step, event 0x20 on day 176).
  // ML_Finance_DailyUpdate (0x14133DA00) is in region D1 (0x1413054B5): skipped while the August-start flag is set, the monthly
  // settlement below with it (both come from the one call; the settlement's month-turn rule is this port's approximation).
  // ML_FameAwards_OnEvent (0x141320710) just before it, the call-up day's part only (0x14131F850): +10 for every player of a national team. Its
  // awards for titles, competitions and the player of the year are not ported (docs/s1b-obligations.md).
  if (!august_step && calendar_has_event(w, kCallUpDay, w.date))
    for (const Team& tm : w.teams)
      if (tm.national)
        for (uint32_t idx : tm.roster) {
          Player& p = w.players[idx];
          p.f13c = std::min(3000u, p.f13c + 10);
          p.w13c = (p.w13c & ~(0xFFFu << 6)) | p.f13c << 6;
        }
  if (w.finance.loaded && !august_step) settle_user_finance(w, t, w.day);
  messages_driver_day(w);
  const uint32_t old_month = w.date >> 16 & 0xFF;
  const uint32_t old_date = w.date;
  w.date = found ? next_date : date_from_day_number_impl(today + 1);
  // ML_DayDriver after its day advance (0x14130677C-0x1413067E6): the August-start flag is cleared once the new date reaches the season's
  // first day (+0x178946C). Dumps: 1 on the 1 July creation day only, 0 from 1 August 2020 on (432 August-career dumps).
  if (w.august_start && !is_invalid_date(w.season_start) && !date_before(w.date, w.season_start)) w.august_start = false;
  // The winter window: 2 to 31 January, one day at a time over the days this step passes (probe 51: deals every day from 1 to 31 January, none after; the day-1 step is
  // run_winter_switch). The step that ends in January never skips a day of the window.
  for (int64_t d = day_number(old_date) + 1; d <= day_number(w.date); ++d) {
    const uint32_t dd = date_from_day_number(d);
    if (in_january_window(dd)) block(Block::WinterWindow, dd >> 24, [&] {
      dated(dd, [&] { R.agent_deals += run_winter_window_day(w, t, int(dd >> 24), rng, opt.agent_transfers ? &R.agent_issues : nullptr, &R.agent_plans); });
      manager_offers_day(w, t, dd, rng);
      due_deals(dd);
      coach_moves_day(w, t, dd, rng);
    });
  }
  // Monthly settlement (ML_Finance_DailyUpdate -> 0x14133C7E0) when the step reaches a new month: item 5 gains the
  // user squad's Finance monthly income (0x14153A010), every pending item goes to its budget and is reset, the
  // transfer budget is snapshotted and the wage headroom stored. probe 40/42/43: transfer budget exact on 3 of 3
  // replayed month starts, wage budget exact on probe 114 (31 December 2023 to 1 January 2024), where the pending expense +0x16EF2B4 is
  // not 0: it is the payout of the players' bonus clauses, which the port does not produce yet (S1d). shortcut: item 0's scaling
  // (FUN_14153BFF0, read: 1 + 0.1 x lineup appearances of trait-9 players this month; ported below, unverified: the World has no
  // appearances). The headroom is wage_headroom (loans and pending signings, B6 F2); prize money is credit_user_result.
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
  if (w.finance.loaded && !august_step && !w.job.took_over && (w.date >> 16 & 0xFF) != old_month && t.finance.complete())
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
      f.headroom = wage_headroom(w);
      // Then 0x14133C7E0 ends with four setters called with 0 (session 106, decompile, probable): +0x16ECBFC and +0x16ECC00 (not
      // modelled), Finance_SetLastFee and Finance_SetWageCommitment. The ledger is not cleared.
      f.last_fee = 0;
      f.wage_commit = 0;
    }
  // Contract expiry: on 1 September every club player whose contract ends in August of this year leaves his club, after the
  // monthly settlement (probe 43 1 September: the stored headroom counts the expiring player's wage; B6 F2)
  // (probe 43: 151 of 151 still unrenewed on 30 August are clubless on 1 September, contract 0xFFFF); assumed the
  // same on 1 February for January contracts (no winter capture).
  if ((w.date >> 16 & 0xFF) != old_month && ((w.date >> 16 & 0xFF) == 9 || (w.date >> 16 & 0xFF) == 2)) {
    const int month = (w.date >> 16 & 0xFF) == 9 ? 8 : 1;
    for (size_t k = 0; k < w.teams.size(); ++k) {
      const Team& tm = w.teams[k];
      if (tm.kind == 0 || tm.non_club) continue;
      const std::vector<uint32_t> before = tm.roster;
      for (uint32_t idx : before) {
        Player& p = w.players[idx];
        if (p.contract_year != w.year || p.contract_month != month) continue;
        ++R.contracts_released;
        // Option off: the C6 model (state kept, so the record stays a club player's for the search). On: TransferManager_OnContractExpired.
        // The messages carry the month's last day, the date the game's expiry runs on (probe 43 slot 0x1F dated 31 August; probe 51: 31 January).
        if (opt.agent_transfers) dated(date_from_day_number(day_number(make_date(w.date & 0xFFFF, month + 1, 1)) - 1), [&] {
          contract_expires(w, idx, k, t.rating);
          if (w.teams[k].handle == w.manager_club) emergency_signing(w, t, idx, rng, R.unsupported, &R.deals);
        });
        else { p.contract_year = 0; p.contract_month = 0; roster_remove(w, w.teams[k], idx, t.rating); }
      }
    }
  }
  // ML_DayStep_Outer on the new date, after the competitions' day and before the fan count: the national squads, then the club ranking follows the season's results
  // on calendar event 0x20 (26 June, 29 December). A date with that event is always a stop, so only the step's end date can have it.
  national_squads_day(w, t.rating, &R.unsupported);
  if (calendar_has_event(w, 0x20, w.date)) rebuild_club_ranking(w);
  if (calendar_has_event(w, 0x2F, w.date)) post_message(w, new_message(msg::kReviewDone));
  step_end_finance(w);
  w.day = day_of_year(w.date);
  w.year = int(w.date & 0xFFFF);
  // B7a: MLObjectives_DayStep (ML_DayStep_Outer) for every date the step reaches, and the day driver's Event19 / EvaluateFlagged for
  // every date it passes without a stop (the game steps one date at a time; probe 74 logs one DAY per date). The step's own end date
  // gets its driver pass in the next step, after its matches. An August-start step has only its end date (next_stop_day).
  if (opt.objective_cycle) {
    const uint32_t end_date = w.date;
    for (int64_t d = august_step ? day_number(end_date) : day_number(old_date) + 1; d <= day_number(end_date); ++d) {
      w.date = date_from_day_number(d);
      w.day = day_of_year(w.date);
      w.year = int(w.date & 0xFFFF);
      const ObjectiveMatch block_d = objective_match_today(w);
      objectives_day_step(w, t, block_d, R.objectives, objective_classes(), opt.alt_random);
      if (d < day_number(end_date)) {
        objectives_event19(w, t, block_d, R.objectives);
        manager_streaks_day_driver(w);
      }
    }
  }
  // 0x140FCD130: a new entry of his history on 1 July, and on the day he has another club than the last entry names
  if (calendar_has_event(w, 1, w.date) || w.manager_club != w.job.season_club) w.job.previous_club = std::exchange(w.job.season_club, w.manager_club);
  if (calendar_has_event(w, 1, w.date)) {  // 1 July: a new season for the manager
    w.job.last_match = 0xFFFF;
    scenes_reset_season(w, t.scenes);
  }
  title_races_open(w);  // 0x14134BFB0
  messages_outer_day(w, t, stops_for_manager(w, w.date));
  if (stops_for_manager(w, w.date)) duty_caps(w, t);
  if (!calendar_has_event(w, 1, w.date)) w.job.took_over = false;  // MLScene_ProceedStatus, as the stop is reached; 1 July's stop comes another way
  if (stops_for_manager(w, w.date) && !w.job.dismissed) monthly_eleven_message(w);  // the scene flow of the stop, before the user takes over
  messages_settle_step(w, store_before, old_date, august_step, stop_status_2);
  if (!in_summer_window(w.date)) detail::station_day(w, R.deals);
  R.day_after = w.day;
  R.date_after = w.date;
}

// Item 1 accrues once per step, after the settlement, from the squad and popularity counter as they stand at the end
// of the step (probe 42/43/44: 86 of 86 non-month-turn steps exact; 1 Sep shows 152 left after 4805 was paid;
// FUN_14133D5A0 from ML_DayStep_Outer). Its 2.0 / 0.5 term, for the player or the club the last followers came for (World::Followers), compares
// the follower total with the copy made as the user proceeded. Followers come in at the stops, before that copy (stop_scenes; the game's match
// reports too), so the two are equal here and the term is 1.0 (probable: static order; 508 captures; FINDINGS "S1d packages E and F").
// The popularity counter is recomputed from the squad's +0x13C factors every step (ML_DayStep_Outer 0x141300D72).
int32_t wage_headroom(const World& w) {
  const Team* u = w.user_team();
  if (!u) return w.finance.wage;
  // The game's ref scans compare the low 16 bits and the high dword; a zero high dword is an empty entry.
  auto ref_of = [&](uint32_t idx) { return uint64_t(idx) | uint64_t(w.players[idx].id30) << 32; };
  auto same = [](uint64_t a, uint64_t b) { return (a >> 32) == 0 ? (b >> 32) == 0 : (a & 0xFFFF) == (b & 0xFFFF) && (a >> 32) == (b >> 32); };
  const uint32_t uh = u->handle;
  int64_t sum = 0;
  for (uint32_t i = 0; i < w.players.size(); ++i) {
    const Player& p = w.players[i];
    const bool loaned = (p.f14a & 1) != 0;
    if (!((p.team0 == uh && !loaned) || (loaned && p.loan_owner == uh))) continue;
    const uint64_t ref = ref_of(i);
    bool pending_counted = false;
    if (ref >> 32)
      for (const auto& e : w.finance.pending)
        if (same(ref, e.ref)) { pending_counted = e.amount != 0; break; }  // the first matching entry decides
    if (!pending_counted) sum += p.wage;
  }
  for (const auto& e : w.finance.pending) {
    if (!(e.ref >> 32)) continue;
    const uint32_t idx = uint32_t(e.ref & 0xFFFF);
    if (idx >= w.players.size()) continue;
    const Player& p = w.players[idx];
    if (!(p.team0 == uh && (p.f14a & 1) == 0)) sum += e.amount;
  }
  return int32_t(std::clamp<int64_t>(int64_t(w.finance.wage) - sum, INT32_MIN, INT32_MAX));
}

void step_end_finance(World& w) {
  if (!w.finance.loaded) return;
  const Team* u = w.user_team();
  if (!u) return;
  std::vector<uint32_t> fs;
  for (uint32_t idx : u->roster) fs.push_back(w.players[idx].f13c);
  w.finance.fans = fan_counter(w.finance.has_rank, w.finance.rank_byte, std::move(fs));
  int64_t total = 0;
  for (uint32_t idx : u->roster) total += player_step_income(w.finance.fans, w.players[idx].f13c, w.finance.level);
  const int32_t add = step_income_to_item(int32_t(total));
  w.finance.step_add = add > 0 ? add : 0;
  if (add > 0) w.finance.items[1] = int32_t(std::clamp<int64_t>(int64_t(w.finance.items[1]) + add, INT32_MIN, INT32_MAX));
}

namespace detail {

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
}  // namespace detail
int detail::rating_of(const World& w, uint32_t idx, const MlTables& t) {
  std::array<int32_t, pes::team::kGetters> g;
  std::copy_n(w.dev[idx].f.begin(), g.size(), g.begin());
  return pes::team::player_rating(g, t.rating);
}

MlOptions career_options(const World& w) {
  MlOptions o;
  o.agent_transfers = true;
  const bool user = w.user_team() != nullptr;
  o.scout_day = user && w.scout.has_value();
  o.player_event_step = user;
  o.player_event_offers = user;
  return o;
}

}  // namespace pes::ml
