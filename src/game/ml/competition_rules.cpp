// The competition rules (moved from ml_day.cpp, 2026-11-20, engineering audit step 8 stage 4; no change): league and carried tables, champions and
// cup winners, match filing (kickoff and venue), association keys, the continental knockouts and group stages, the Libertadores playoff, the
// Italy and two-part league playoffs, and the record helpers they share with run_day (ml_day_internal.h). Public API in ml_day.h.
#include "ml/standings_world.h"
#include "ml/ml_day.h"
#include "ml/ml_day_internal.h"
#include "ml/squad.h"
#include "transfer/squad_need.h"

#include <algorithm>
#include <array>
#include <climits>
#include <cmath>
#include <map>
#include <set>
#include <span>
#include <cstdint>
#include <tuple>
#include <utility>

#include "competition/continental_draw.h"
#include "competition/group_draw.h"
#include "ml/continental_next.h"
#include "ml/regulation_queries.h"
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
using detail::add_record;
using detail::drop_regs;
using detail::group_order;
using detail::set_rules;
using detail::table_date;
using detail::tie_winner;
using pes::competition::Xorshift128;

// Winner of a decided tie from its last leg: aggregate with the first-leg goals (rules.first_*), then away goals
// when the rules use them, then penalties.
bool detail::extra_time_away_goals(const World& w, const Match& m) {
  const auto r = w.reg_words.find(m.reg);
  return m.rules.leg == 1 && r != w.reg_words.end() && r->second.extra_time_away_goals() && !((m.reg == 10 || m.reg == 0x4E) && m.round == 0x35);
}

uint32_t detail::tie_winner(const Match& m) {
  const auto& g = m.goals;
  const int ah = g.home + g.et_home + m.rules.first_home, aa = g.away + g.et_away + m.rules.first_away;
  bool home_wins;
  if (ah != aa) home_wins = ah > aa;
  else if (m.rules.away_goals && m.rules.first_home != g.away) home_wins = m.rules.first_home > g.away;
  else home_wins = g.pen_home > g.pen_away;
  return home_wins ? m.home : m.away;
}

// Competition_Standings_UpdateAggregate (0x140FCB890, read 2026-12-23): the table of a type-6 regulation (a split league: regs 115, 133 and
// 141) from the tables of its country. While the second-phase groups (periods 13, and 14 or 15) have no table it is a copy of the first
// phase's (period 12). Afterwards it is the period-13 group's table followed by the other group's with its positions counted on, each row's
// played, wins, draws, losses and goals plus those of the first phase (the points are not added: the groups carry theirs), then the clubs of the
// first phase that are in neither group, as they stood there. Not modelled: two or more groups of period 14 / 15 are sorted together; no
// league of the game's table has them, so such a league has no table here.
static std::vector<pes::competition::StandingsRow> aggregate_table(const World& w, int reg) {
  const int country = area_of(w.reg_words.at(reg));
  int phase = -1, top = -1;
  std::vector<int> others;
  for (const auto& [id, n] : w.regs) {
    const World::RegWords* r = reg_of(w, id);
    if (!r || area_of(*r) != country) continue;
    const int period = period_of(*r);
    if (period == 12 && phase == -1) phase = id;
    else if (period == 13 && top == -1) top = id;
    else if (period == 14 || period == 15) others.push_back(id);
  }
  const auto table = [&](int id) { return id == -1 ? std::vector<pes::competition::StandingsRow>{} : standings_table(w, id); };
  const auto first = table(phase);
  auto out = table(top);
  if (others.size() > 1) return {};
  const auto rest = others.empty() ? out : table(others.front());
  if (out.empty() || rest.empty()) return first;
  if (!others.empty()) {
    const int offset = int(out.size());
    for (auto r : rest) {
      r.position += offset;
      out.push_back(r);
    }
  }
  if (regulation_complete(w, phase))
    for (auto& r : out)
      for (const auto& f : first)
        if (f.team == r.team) {
          r.stats.played += f.stats.played;
          r.stats.wins += f.stats.wins;
          r.stats.draws += f.stats.draws;
          r.stats.losses += f.stats.losses;
          r.stats.goals_for += f.stats.goals_for;
          r.stats.goals_against += f.stats.goals_against;
        }
  for (const auto& f : first)
    if (std::none_of(out.begin(), out.end(), [&](const auto& r) { return r.team == f.team; })) out.push_back(f);
  return out;
}

std::vector<pes::competition::StandingsRow> standings_table(const World& w, int reg) {
  if (const World::RegWords* rw = reg_of(w, reg); rw && rw->type == 6) return aggregate_table(w, reg);
  std::vector<uint32_t> members;
  for (const Team& t : w.teams) if (competition_slot(t, reg)) members.push_back(t.handle);
  std::sort(members.begin(), members.end(), [](uint32_t a, uint32_t b) { return (a >> 14) < (b >> 14); });
  auto rows = standings_rows(w, reg, members);
  sort_regulation_standings(w, reg, rows);
  return rows;
}

std::vector<pes::competition::StandingsRow> held_standings_table(const World& w, int reg) {
  auto rows = standings_table(w, reg);
  if (std::any_of(rows.begin(), rows.end(), [](const auto& r) { return r.stats.played != 0 || r.stats.points != 0; })) return rows;
  const auto list = w.reg_teams.find(reg);
  if (rows.empty() || list == w.reg_teams.end()) return rows;
  std::vector<uint32_t> teams = list->second;
  std::erase(teams, pes::competition::kInvalidTeamHandle);
  return standings_rows(w, reg, teams);
}

std::vector<pes::competition::StandingRow> reg_table(const World& w, int reg) {
  std::vector<pes::competition::StandingRow> out;
  for (const auto& r : standings_table(w, reg))
    out.push_back({r.team, r.stats.played, r.stats.points, int(r.stats.goals_for), int(r.stats.goals_against)});
  return out;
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

uint32_t last_season_champion(const World& w, int reg) {
  if (!w.last_results) return pes::competition::kInvalidTeamHandle;
  const auto last = w.last_results->find(reg);
  return last == w.last_results->end() ? pes::competition::kInvalidTeamHandle : last->second[0];
}

// Competition_Team_AtPosition (0x1415799E0) at position 0xD, as ICC_SelectEntrants and Competition_Reg106_PickRanked call it (disassembly
// 0x141359D51: r8d = 0xD). Complete regulation: type 1 or 5 -> the standings head; type 3 -> invalid (a cup knows positions 0 to 3 only);
// type 6 -> the aggregate standings' head; other types invalid. Read 2026-12-02. Not complete: the champion of its last finished season
// (0x1415905F0). shortcut: a World loaded from a capture does not hold that season and gives the running table's head.
uint32_t league_champion(const World& w, int reg) {
  const World::RegWords* r = reg_of(w, reg);
  if (!r) return pes::competition::kInvalidTeamHandle;
  if (w.last_results && !regulation_complete(w, reg)) return last_season_champion(w, reg);
  if (regulation_complete(w, reg) && r->type != 1 && r->type != 5 && r->type != 6) return pes::competition::kInvalidTeamHandle;
  const auto t = reg_table(w, reg);
  return t.empty() ? pes::competition::kInvalidTeamHandle : t.front().team;
}

std::vector<uint32_t> pot1_cup_champions(const World& w) {
  using namespace pes::competition;
  auto country_of = [&](const World::RegWords& rv) { return int(rv.area()); };
  std::vector<uint32_t> out;
  for (int32_t nation : kChampionCountryOrder) {
    uint32_t champ = kInvalidTeamHandle;
    const int idx = country_index(nation);
    for (const auto& [id, count] : w.regs) {
      const auto rv = w.reg_words.find(id);
      const auto list = w.reg_teams.find(id);
      if (idx < 0 || rv == w.reg_words.end() || list == w.reg_teams.end() || rv->second.period() != 3 ||
          country_of(rv->second) != idx)
        continue;
      const auto& l = list->second;
      size_t at = 0;
      if (rv->second.date_mode() == 2 && rv->second.live_teams() > 1 && l.size() >= 2 &&
          ((l[0] & 0x3FFF) != 0 || (l[1] & 0x3FFF) != 0))
        at = 1;
      if (l.size() <= at) continue;
      for (const auto& [lid, lc] : w.regs) {  // the first league regulation of the country decides membership
        const auto lv = w.reg_words.find(lid);
        if (lv == w.reg_words.end() || !is_league_type(period_of(lv->second)) || country_of(lv->second) != idx) continue;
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

// The winner of a played final record: a two-legged final (Copa do Brasil, AFC) by aggregate, away goals, penalties; one match by
// goals with extra time, then penalties.
static uint32_t final_winner(const Match& m) {
  if (m.rules.leg == 1) return tie_winner(m);
  const auto& g = m.goals;
  const int th = g.home + g.et_home, ta = g.away + g.et_away;
  return (th != ta ? th > ta : g.pen_home > g.pen_away) ? m.home : m.away;
}

uint32_t knockout_loser(const World& w, int reg, int round, int entry) {
  // Every decided tie of the round has one deciding record (the second leg, or the only match); entry: the tie's place in record order.
  for (const Match& m : w.matches)
    if (m.reg == reg && m.round == round && m.rules.leg != 0 && (m.played || m.recorded) && entry-- == 0) return final_winner(m) == m.home ? m.away : m.home;
  return pes::competition::kInvalidTeamHandle;
}

uint32_t cup_winner(const World& w, int reg) {
  const Match* last = cup_final(w, reg);
  return last ? final_winner(*last) : pes::competition::kInvalidTeamHandle;
}

uint32_t knockout_winner(const World& w, int reg) {
  const World::RegWords* r = reg_of(w, reg);
  if (!r || r->type != 3) return pes::competition::kInvalidTeamHandle;
  const Match* fin = nullptr;
  for (const Match& m : w.matches)
    if (m.reg == reg && m.round == 0x35 && (!fin || m.record > fin->record)) fin = &m;
  // The game finds the final by its round record's code (+0x204 top six bits == 0x35); shortcut: a played or loaded result stands in for it.
  if (!fin || !(fin->played || fin->recorded)) return pes::competition::kInvalidTeamHandle;
  return final_winner(*fin);
}

uint32_t leader_or_winner(const World& w, int reg) {
  const World::RegWords* r = reg_of(w, reg);
  if (!r) return pes::competition::kInvalidTeamHandle;
  if (r->type == 3) return knockout_winner(w, reg);
  // shortcut: the game takes the first standings entry (0x141579B90, +0x3C0 count) whose position (+4) is 1; the computed table's head
  // stands in for it (equal once the regulation is complete, its only caller's case). Upgrade if called on an unfinished table.
  const auto t = reg_table(w, reg);
  return t.empty() ? pes::competition::kInvalidTeamHandle : t.front().team;
}

// Competition_Knockout_LastRoundOfTeam (0x141543B90): the code of the last round of the regulation whose entries hold the club, 0x37 without one. shortcut: the club's match records stand in for the round entries, so a round whose records
// the 1 January purge removed is not seen; upgrade when the World keeps the round records.
static int last_round_of(const World& w, int reg, uint32_t team) {
  int code = -1;
  for (const Match& m : w.matches)
    if (m.reg == reg && (m.home == team || m.away == team)) code = std::max(code, m.round);
  return code == -1 ? 0x37 : code;
}

int competition_place(const World& w, int reg, uint32_t team) {
  const World::RegWords* row = reg_of(w, reg);  // the regulation asked for: its limits also serve the group found below
  if (!row || !regulation_complete(w, reg)) return kNoPlace;
  int at = reg, type = row->type;
  if (type == 2) {  // groups: the child whose list holds the club
    for (const auto& [id, n] : w.regs) {
      const World::RegWords* c = reg_of(w, id);
      const auto list = w.reg_teams.find(id);
      if (!c || id == reg || c->w76 != reg || list == w.reg_teams.end()) continue;
      if (std::find(list->second.begin(), list->second.end(), team) != list->second.end()) { at = id; type = c->type; }
    }
    if (type == 2) return kNoPlace;
  }
  const int parent = regulation_parent_or_self(w, at), period = period_of(*reg_of(w, at));
  const uint32_t through = row->places_through();  // places that go through
  const auto position = [&] {                      // 0x1415456F0: the table's position, -1 without a row
    for (const auto& r : standings_table(w, at)) if (r.team == team) return r.position;
    return -1;
  };
  const auto next_stage = [&] {
    const int next = reg_of(w, parent)->next;
    return next == -1 || next == parent || next == at ? kNoPlace : competition_place(w, next, team);
  };
  const World::RegWords* pr = reg_of(w, parent);
  if (parent != at && pr && pr->type == 2) {
    if (period == 40 || period == 41) return uint32_t(position()) <= through ? 9 : 10;
    if (type == 3) return leader_or_winner(w, at) == team ? next_stage() : 11;
    if (type != 1) return kNoPlace;
    const int p = position();
    return p == -1 ? kNoPlace : uint32_t(p) <= through ? next_stage() : 10;
  }
  if (type != 3) {
    if (type != 1 && type != 2 && type != 5 && type != 6) return kNoPlace;
    const uint32_t p = uint32_t(position());
    if (period == 40 || period == 41) return p <= through ? 9 : 10;
    return p <= 0x1C ? int(p) + 12 : kNoPlace;
  }
  const uint32_t winner = knockout_winner(w, at);
  if (winner == team) return 0;
  if (period == 4 || period == 23) return 12;
  if (knockout_loser(w, at, 0x35) == team) return 1;
  if (row->third_place_match()) {  // a third place match
    if (knockout_loser(w, at, 0x36) == team) return 3;
    for (const Match& m : w.matches)
      if (m.reg == at && m.round == 0x36 && (m.played || m.recorded) && final_winner(m) == team) return 2;
  }
  switch (last_round_of(w, at, team)) {
    case 0x2E: return 8;
    case 0x2F: return (row->live_teams()) <= 0x20 ? 6 : 41;
    case 0x30: return 6;
    case 0x33: return 5;
    case 0x34: case 0x36: return 4;
    default: return 42;
  }
}

int competition_place_by_code(const World& w, int code, uint32_t team) {
  const std::vector<int> parts = competition_regulations(w, code, true), stages = competition_regulations(w, code);
  if (parts.empty()) return kNoPlace;
  if (stages.empty() || !regulation_complete(w, stages.back())) return 42;
  int pick = -1;
  for (int id : parts)
    if (const int type = reg_of(w, id)->type; type == 5 || type == 6) { pick = id; break; }
  if (pick == -1)
    for (int id : parts)
      if (const auto l = w.reg_teams.find(id); l != w.reg_teams.end() && std::find(l->second.begin(), l->second.end(), team) != l->second.end()) pick = id;
  return pick == -1 ? kNoPlace : competition_place(w, pick, team);
}

bool regulation_complete(const World& w, int reg) {
  const World::RegWords* r = reg_of(w, reg);
  if (!r) return false;
  bool kids = false;  // Competition_Regulation_HasChildren (0x141546860): every child (+0x76 == reg) complete
  for (const auto& [id, c] : w.reg_words) {
    if (id == reg || c.w76 != reg) continue;
    kids = true;
    if (!regulation_complete(w, id)) return false;
  }
  if (kids) return true;
  if (r->type == 6) {  // the split phases of its country (0x1414CDA80: the regulations of periods 12 to 15), every one complete
    const int country = area_of(*r);
    for (const auto& [id, c] : w.reg_words)
      if (area_of(c) == country && period_of(c) >= 12 && period_of(c) <= 15 && !regulation_complete(w, id)) return false;
    return true;
  }
  // The rounds (+0x300 bits 19-24) and their day slots: every valid match seen must be recorded (record +4 bit 30).
  // shortcut: all World::matches of the regulation stand in for the round records' match ids; equal while the World holds only
  // matches that are in a round record.
  bool seen = false;
  for (const Match& m : w.matches)
    if (m.reg == reg) {
      if (!(m.played || m.recorded)) return false;
      seen = true;
    }
  if (seen) return true;
  return r->may_enter() && r->live_teams() == 1;  // no match: a regulation that needs none
}

// Competition_Match_TieOutcome's two-leg path (0x141514CD0, flag set; read 2026-12-01). T1 is the first leg's home side (the second
// leg's away side), T2 the other. Either leg not recorded: 3. Then, deciding in this order while the two numbers differ: the normal-time
// aggregate; T1's and T2's away goals when the second leg has the away-goals rule (Competition_Tie_AwayGoals = TieRules::away_goals);
// the second leg's extra-time goals; when those are level and non-zero with MatchTie_ExtraTimeAwayGoals (record +4 bit 28, regulation
// +0x304 bit 6, not regs 10 / 0x4E in round 0x35), T1 wins; then the second leg's penalties, where level penalties give T1 the tie. The
// winner side gets 0, the loser 1, a team on neither side 3. shortcut: a second leg with +4 bit 31 (the first leg's goals not added) is
// not modelled: the loader does not keep the bit, and no knockout record of probes 42 and 51 has it (private-reference/b7/leg_bits.py).
static int two_leg_outcome(const World& w, const Match& l1, const Match& l2, uint32_t team, bool level_is_drawn) {
  const auto done = [](const Match& x) { return x.played || x.recorded; };
  if (!done(l1) || !done(l2)) return 3;
  const int side = team == l1.home ? 0 : team == l1.away ? 1 : 2;  // Competition_MatchRecord_TeamSide on the first leg
  const auto decide = [&](int t1, int t2) { return side == 2 ? 3 : (t1 > t2) == (side == 0) ? 0 : 1; };
  const auto &g1 = l1.goals, &g2 = l2.goals;
  const int a1 = g1.home + g2.away, a2 = g2.home + g1.away;
  if (a1 != a2) return decide(a1, a2);
  if (l2.rules.away_goals && g2.away != g1.away) return decide(g2.away, g1.away);
  if (g2.et_away != g2.et_home) return decide(g2.et_away, g2.et_home);
  const World::RegWords* r = reg_of(w, l2.reg);
  const bool special = (l2.reg == 10 || l2.reg == 0x4E) && l2.round == 0x35;
  const bool et_away = r && r->extra_time_away_goals() && !special;  // +4 bit 28 holds: leg 1
  if (et_away && g2.et_away != 0) return side == 2 ? 3 : side;
  if (g2.pen_away == g2.pen_home) return level_is_drawn ? 2 : side == 2 ? 3 : side;
  return decide(g2.pen_away, g2.pen_home);
}

std::optional<int> team_match_outcome(const World& w, int record, uint32_t team) {
  const auto it = std::find_if(w.matches.begin(), w.matches.end(), [&](const Match& m) { return int(m.record) == record; });
  if (it == w.matches.end()) return std::nullopt;
  const Match& m = *it;
  const World::RegWords* r = reg_of(w, m.reg);
  if (!r) return 4;
  // TieOutcome with its flag set: a single-leg round (Competition_Regulation_IsSingleLegRound: types 1 and 4 always) reads the slot's match through
  // 0x1414E19B0. In the play-offs 0x41, 0x54 and 0x55 a level tie goes to the club that stands higher in their league.
  if (r->type != 1 && r->type != 3 && r->type != 4) return std::nullopt;
  const bool play_off = m.reg == 0x41 || m.reg == 0x54 || m.reg == 0x55;
  const auto by_table = [&](int outcome, uint32_t first) {
    if (!play_off || outcome != 2) return outcome;
    // shortcut: the league comes from the club; the game finds the play-off's league from its regulation (0x141542F50).
    for (const auto& place : reg_table(w, first_league_regulation(w, first))) {
      if (place.team == team) return 0;
      if (place.team == m.home || place.team == m.away) return 1;
    }
    return team == first ? 0 : 1;
  };
  // shortcut: the game reads the day slot's third match id; for these single-leg rounds it is taken to be this record (probable).
  // Competition_MatchRecord_TeamSide (0x140FC12A0): 0 home, 1 away, 2 neither.
  // shortcut: a knockout (type 3) round's leg rule is taken from the record's leg bits (+4 bits 28-29: 2 single, 0 first, 1 second leg),
  // which the filing writes from Competition_Regulation_IsSingleLegRound, instead of evaluating that function.
  if (r->type != 3 || m.rules.leg == 2) return by_table(match_record_outcome(m, team == m.home ? 0 : team == m.away ? 1 : 2), m.home);
  // Two legs: the slot's ids 0 and 1. A tie without its other leg is not decided.
  const auto other = std::find_if(w.matches.begin(), w.matches.end(), [&](const Match& x) { return legs_of_one_tie(m, x); });
  if (other == w.matches.end()) return std::nullopt;
  const Match &l1 = m.rules.leg == 0 ? m : *other, &l2 = m.rules.leg == 0 ? *other : m;
  return by_table(two_leg_outcome(w, l1, l2, team, play_off), l1.home);
}

pes::competition::VenueReg venue_reg_of(const World& w, int reg) {
  const auto it = w.reg_words.find(reg);
  pes::competition::VenueReg vr;
  vr.found = it != w.reg_words.end();
  if (vr.found) {
    vr.type = it->second.type;
    vr.kind = it->second.kind;
    vr.parent = it->second.w76;
  }
  vr.resolved_id = regulation_parent_or_self(w, reg);
  if (const auto rk = w.reg_words.find(vr.resolved_id); rk != w.reg_words.end()) vr.resolved_kind = rk->second.kind;
  return vr;
}

bool match_venue_needed(const World& w, const Match& m) { return pes::competition::venue_needed(venue_reg_of(w, m.reg), m.round, m.rules.leg); }

int match_record_result(const Match& m) {
  if (!(m.played || m.recorded)) return 0;
  const auto& g = m.goals;
  const bool pens = g.pen_home || g.pen_away;
  const int h = pens ? g.pen_home : g.home + g.et_home, a = pens ? g.pen_away : g.away + g.et_away;
  return h > a ? 1 : h < a ? 2 : 3;
}

int match_record_outcome(const Match& m, int side) {
  switch (match_record_result(m)) {
    case 1: return side != 0 ? 1 : 0;
    case 2: return side != 1 ? 1 : 0;
    case 3: return 2;
    default: return 3;
  }
}

uint32_t match_record_winner(const Match& m) {
  const int r = match_record_result(m);
  return r == 1 ? m.home : r == 2 ? m.away : pes::competition::kInvalidTeamHandle;
}

// Group table of one child regulation, best first. UEFA tie-break: head-to-head first (the game's group tables;
// season 1: 2 of 20 groups need it to match the drawer's input, EL groups 3 and 6); the other groups go by goal difference.
std::vector<uint32_t> detail::group_order(const World& w, int id, bool& complete) {
  size_t all = 0, done = 0;
  for (const Match& m : w.matches)
    if (m.reg == id) { ++all; done += m.played || m.recorded; }
  complete = all > 0 && done == all;
  std::vector<uint32_t> out;
  // The group's standings (reg_table: the game's criteria from +0x2F8; this replaces a fitted head-to-head rule for the UEFA and World Cup
  // groups, which the probe 39 / 47 cases below were evidence for: Libertadores group 6, World Cup group 4).
  for (const auto& r : reg_table(w, id)) out.push_back(r.team);
  return out;
}

void file_match(const World& w, const CompetitionTables& t, Match& m, Xorshift128& rng) {
  using namespace pes::competition;
  const auto it = w.reg_words.find(m.reg);
  const World::RegWords rw = it != w.reg_words.end() ? it->second : World::RegWords{};
  const Slot s = pick_match_slot(t.kickoff, m.reg, rw.type, m.round, rng);
  m.hour = s.hour;
  m.minute = s.minute;
  m.night = s.night;
  const VenueReg vr = venue_reg_of(w, m.reg);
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
    if (is_league_type(period_of(rw->second)) && std::find(lt->second.begin(), lt->second.end(), h) != lt->second.end())
      return pes::competition::continental_association(int32_t(rw->second.area()), tm ? tm->country : 0);
  }
  return tm ? tm->country : 0;
}

pes::competition::GroupDrawTeam group_draw_team(const World& w, uint32_t h, uint32_t rank) {
  pes::competition::GroupDrawTeam g{h, rank, -1, -1, -1};
  const Team* tm = w.team_of(h);
  g.nation = tm ? tm->country : -1;
  for (const auto& lk : w.league_keys)
    if (std::find(lk.teams.begin(), lk.teams.end(), h) != lk.teams.end()) { g.league = lk.key; return g; }
  g.country = g.nation;
  return g;
}

int knockout_target(const World& w, int group_reg) {
  // Competition_Season_ProgressionSwitch (0x141345CC0) cases 3, 9, 0xF, 0x22, 0x29, 0x2C, 0x2F and 0x68: after Competition_Groups_TopTwo the knockout regulation is
  // the group regulation's +0x78 word (0x141345DE7, passed to DrawByRegulation at 0x141345E01; T7-A8-1). The EL's 5 -> 6 is not among
  // the cases read there: kept fixed until its caller is read.
  if (group_reg == 5) return 6;
  constexpr int kGroups[] = {3, 9, 15, 34, 41, 44, 47, 104};
  if (std::find(std::begin(kGroups), std::end(kGroups), group_reg) == std::end(kGroups)) return -1;
  const auto rw = w.reg_words.find(group_reg);
  return rw != w.reg_words.end() ? rw->second.next : -1;
}

bool create_continental_knockout(World& w, const CompetitionTables& t, int group_reg, std::vector<uint32_t>* created) {
  using pes::competition::KnockoutTeam;
  constexpr uint32_t kInv = pes::competition::kInvalidTeamHandle;
  // DrawByRegulation (0x14155A600) picks its drawer by the target id (a switch in the exe): 4, 6, 10 and 0x10 are ported.
  const int ko = knockout_target(w, group_reg);
  if ((ko != 4 && ko != 6 && ko != 10 && ko != 16) || t.rounds(4).size() != 7 || t.rounds(6).size() != 9 ||
      t.rounds(10).size() != 10 || t.rounds(16).size() != 8)
    return false;
  for (const Match& m : w.matches) if (m.reg == ko) return false;
  const auto rw = w.reg_words.find(ko);
  std::vector<uint32_t> pairs;
  if (ko == 10 || ko == 16) {
    // Competition_Season_ProgressionSwitch cases 9 and 0xF -> FUN_141346180 (the top (+0x304 >> 20 & 0xF) = 2 of every
    // group child, in table order) -> DrawByRegulation(10 / 0x10) -> FUN_14155D040 / FUN_14155C7F0.
    const int base = group_reg;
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
      // Reg 9's own standings: its slots take every group result (the parent write of update_competition_slots).
      std::vector<uint32_t> win, run;
      for (const auto& row : reg_table(w, 9))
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
    for (auto [base, groups, take] : {std::tuple<int, int, int>{group_reg, ko == 4 ? 8 : 12, 2}, {3, 8, 3}}) {
      if (take == 3 && ko != 6) break;
      if (take == 3 && !reg_of(w, 3)) {   // the cup is played for itself (0x141344D70)
        if (w.mode.further.size() != 8) return false;
        in.insert(in.end(), w.mode.further.begin(), w.mode.further.end());
        break;
      }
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
  if (ko == 10) dates = pes::competition::apply_date_mode(t.rounds(10), rw != w.reg_words.end() ? rw->second.date_mode() : 2);
  else if (ko == 16) dates = t.rounds(16);  // date case 4, id 0x10: no mode filter (FUN_1415805B0)
  else {
    pes::competition::DateCaseData dc;
    dc.rows[2] = t.rounds(4);
    dc.rows[3] = t.rounds(6);
    dates = pes::competition::fixture_dates(1, uint32_t(ko), {}, dc).value_or(std::vector<pes::competition::RoundDate>{});
  }
  // Competition_Regulation_IsSingleLegRound from the regulation row: regs 4, 6 and 10 are type 3 date mode 1 (rounds 0x35
  // and 0x36 one leg; no 0x36 is built), reg 16 mode 2 (every round two legs, the AFC final too).
  const auto km = pes::competition::knockout_matches(pairs, {}, [&](uint32_t round) {
    return rw != w.reg_words.end() &&
           pes::competition::knockout_single_leg(uint32_t(rw->second.type), rw->second.date_mode(), rw->second.live_teams(), round);
  });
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
    detail::set_rules(w, m, int(lm.kind));
    w.matches.push_back(m);
    if (created) created->push_back(m.record);
    detail::file_on_day(w, m);
  }
  std::sort(w.matches.begin(), w.matches.end(), [](const Match& x, const Match& y) { return x.record < y.record; });
  w.reg_teams[ko] = pairs;
  enter_competition(w, ko, pairs);
  return true;
}

// ---- Next season's continental competitions (regs 1, 8, 9, 15 and their children): record helpers.

// Removes the match records of `regs` (the game reuses the slots of the previous season's records, as it does for the
// ICC) from the match table and the day table.
void detail::drop_regs(World& w, const std::vector<int>& regs, int before_year) {
  std::set<int> gone;
  for (const Match& m : w.matches)  // before_year: only records dated earlier (the model files next year's 31 December builds before the year turn)
    if (std::find(regs.begin(), regs.end(), m.reg) != regs.end() && (!before_year || int(m.date & 0xFFFF) < before_year)) gone.insert(int(m.record));
  if (gone.empty()) return;
  for (auto& day : w.day_matches) day.erase(std::remove_if(day.begin(), day.end(), [&](int r) { return gone.count(r) != 0; }), day.end());
  w.matches.erase(std::remove_if(w.matches.begin(), w.matches.end(), [&](const Match& m) { return gone.count(int(m.record)) != 0; }), w.matches.end());
}

// Date of a table row: days below 180 fall in the calendar year after a season start (as the CL group stage).
uint32_t detail::table_date(const World& w, int day) {
  return date_from_day_number(day_number(make_date(w.year + (w.day >= 180 && day < 180), 1, 1)) + day);
}

// Adds `m` at the lowest free record index and into the day table; returns the index.

uint32_t detail::add_record(World& w, Match m) {
  std::set<uint32_t> used;
  for (const Match& x : w.matches) used.insert(x.record);
  uint32_t rec = 0;
  while (used.count(rec)) ++rec;
  m.record = rec;
  w.matches.insert(std::upper_bound(w.matches.begin(), w.matches.end(), rec, [](uint32_t r, const Match& x) { return r < x.record; }), m);
  file_on_day(w, m);
  return rec;
}

void detail::file_on_day(World& w, const Match& m) {
  const int doy = day_of_year(m.date);
  if (!has_date(m.date) || doy < 0 || size_t(doy) >= w.day_matches.size()) return;
  auto& row = w.day_matches[size_t(doy)];
  int entry = int(m.record);
  if (m.round == 0x36) {
    const auto final_match = std::find_if(row.begin(), row.end(), [&](int r) {
      return std::any_of(w.matches.begin(), w.matches.end(), [&](const Match& x) { return int(x.record) == r && x.round == 0x35; });
    });
    if (final_match == row.end()) return;
    std::swap(*final_match, entry);
  }
  row.push_back(entry);
}

std::vector<Match*> detail::todays_matches(World& w) {
  std::vector<Match*> out;
  if (size_t(w.day) >= w.day_matches.size()) return out;
  for (int record : w.day_matches[size_t(w.day)])
    for (Match& m : w.matches)
      if (int(m.record) == record) { out.push_back(&m); break; }
  return out;
}

void detail::set_rules(const World& w, Match& m, int leg) {
  const World::RegWords* row = reg_of(w, m.reg);
  m.rules.leg = leg;
  m.rules.penalties = row && leg != 0 && row->penalties();
  m.rules.extra_time = row && leg != 0 && row->extra_time();
  // The final of the American nations' cup has it although that cup's other matches have not (0x14151C130).
  // shortcut: in League and Cup only; a career gets it with the next migration of the reference careers (S1b-M11).
  constexpr int kAmericanCup = 43, kFinal = 0x35;
  if (w.mode.kind != World::Mode::Kind::career && m.reg == kAmericanCup && m.round == kFinal && leg != 0) m.rules.extra_time = true;
  m.rules.away_goals = row && leg == 1 && row->away_goals();
}

// A group's matches as BuildLeague makes them: the fixed group tables (competition::group_builder_matches), else the round
// table (legs = +0x308 >> 29, first leg row-home as for an ordinary league).
std::vector<pes::competition::LeagueMatch> group_matches(const World& w, int id, const std::vector<uint32_t>& teams) {
  const auto rw = w.reg_words.find(id);
  const uint32_t legs = rw != w.reg_words.end() ? rw->second.legs() : 0;
  if (auto g = pes::competition::group_builder_matches(uint32_t(id), legs, teams)) return *g;
  return pes::competition::league_matches(pes::competition::league_round_table(uint32_t(teams.size()), legs, false), teams);
}

// The groups of a continental group stage: child regulation (k << 10) | base holds order[4(k-1) .. 4k-1]; 12 matches
// each (group_matches) on the rounds of `dates`. Returns the new record indices.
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
    enter_competition(w, id, grp);
    for (const auto& lm : group_matches(w, id, grp)) {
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
    enter_competition(w, id, {a, b});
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

bool create_italy_playoff(World& w, const CompetitionTables& t, std::vector<uint32_t>& recs) {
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
  enter_competition(w, 85, e);
  // The bracket (BuildKnockout over the entrants in the order above): HasByeAfter's table for the count gives the byes
  // (top seeds), rounds are 0x2E / 0x34 / 0x35 by bracket size, and IsSingleLegRound (type 3, mode 3: round 0x2E single
  // for more than 4 entrants) the legs. Dates are date case 30 by (round, leg tag). The 0x36 third-place match needs
  // regulation +0x304 bit 9, which reg 85 does not have, so it is not built. probable: no capture has an Italy playoff.
  const auto bye = t.bye_tables.find(uint32_t(e.size()));
  if (t.rounds(85).size() != 7 || bye == t.bye_tables.end()) return true;
  const uint32_t mode = rw->second.date_mode();
  const auto km = pes::competition::knockout_matches(e, bye->second, [&](uint32_t round) {
    return pes::competition::knockout_single_leg(uint32_t(rw->second.type), mode, uint32_t(e.size()), round);
  });
  for (const auto& lm : km) {
    Match m;
    m.reg = 85;
    m.round = int(lm.round);
    for (const auto& d : t.rounds(85))
      if (uint32_t(d.round) == lm.round && uint32_t(d.flags) == lm.kind) { m.date = table_date(w, d.day); break; }
    m.home = lm.slot14 == pes::competition::kBye ? kInv : lm.slot14;
    m.away = lm.slot18 == pes::competition::kBye ? kInv : lm.slot18;
    set_rules(w, m, int(lm.kind));
    recs.push_back(add_record(w, m));
  }
  return true;
}

// The playoff of a two-part league's part (regs 160 / 161 after 168 / 169): the top 8 of the part's table in the order [1, 5, 4, 8, 2, 6, 3, 7] (consecutive pairs are the
// two-legged quarter-finals, the higher seed at home first), filed like the other knockouts (dates by the regulation's date case, the lowest free record indices).
// probe 45 dump 20 (2021: reg 160 records 10240..10253, reg 161 records 6980..6993) and probe 47 dump 1 (2022: reg 160 records 10303..10316): list order = [1,5,4,8,2,6,3,7]
// of the part's table in 3 of 3, pairs, rounds and dates equal (ml_deals_test). probable; the cases with fewer or more than 8 entrants are not ported.
bool create_table_playoff(World& w, const CompetitionTables& t, int league, int po, Xorshift128& rng) {
  const auto rw = w.reg_words.find(po);
  if (rw == w.reg_words.end() || rw->second.type != 3) return false;
  for (const Match& m : w.matches) if (m.reg == po) return false;
  const auto table = reg_table(w, league);
  if (rw->second.places() != 8 || table.size() < 8) return false;
  std::vector<uint32_t> list;
  for (size_t i : {0, 4, 3, 7, 1, 5, 2, 6}) list.push_back(table[i].team);
  size_t undated = 0;
  refile_regulation(w, t, po, list, rng, true, &undated, int(w.date & 0xFFFF));
  return undated == 0;
}

// Competition_Playoff_BuildSplit (0x141343D70), reached from Competition_Season_ProgressionSwitch (0x141345CC0) for regulations 134..136, 147,
// 148, 152..156, 172 and 175 when the finished regulation's period (+0x308 >> 23 & 0x3F) is 12. The phase's standings rows in order are dealt
// to Competition_Regulation_ChildrenByPeriod's list (0x1414CEE10: the regulations of the phase's area, +0x30C >> 7 & 0x3F, in regulation
// table order, those of period 13 first, then 14, then 15); each child takes the next +0x30C & 0x7F clubs, a child left without a club is not
// filed, and the children are queued from a std::map, so they are filed in ascending regulation id (SetEntrantsAndQueue, RegisterAll).
// Read 2026-12-02 (private-reference/b5); probable, checked on probe 46 (156 / 172) and probe 51 (148 / 175) by split_stage_test.
// Not ported: a child that still holds records (the captures show none on the split day; nothing is filed then).
std::map<int, std::vector<uint32_t>> split_stage_lists(const World& w, int league, const std::vector<uint32_t>& standings) {
  static constexpr int kSplitCases[] = {134, 135, 136, 147, 148, 152, 153, 154, 155, 156, 172, 175};
  const auto own = w.reg_words.find(league);
  if (own == w.reg_words.end() || std::find(std::begin(kSplitCases), std::end(kSplitCases), league) == std::end(kSplitCases) ||
      own->second.period() != 12)
    return {};
  const uint32_t area = own->second.area();
  std::vector<int> children;
  for (uint32_t period : {13u, 14u, 15u})
    for (const auto& [reg, row] : w.regs) {
      const auto rw = w.reg_words.find(reg);
      if (rw != w.reg_words.end() && rw->second.area() == area && rw->second.period() == period) children.push_back(reg);
    }
  std::map<int, std::vector<uint32_t>> lists;
  size_t next = 0;
  for (int child : children) {
    if (next >= standings.size()) break;
    const uint32_t n = w.reg_words.at(child).places();
    for (uint32_t k = 0; k < n && next < standings.size(); ++k) lists[child].push_back(standings[next++]);
  }
  return lists;
}

std::vector<int> file_split_stage(World& w, const CompetitionTables& t, const std::map<int, std::vector<uint32_t>>& lists, Xorshift128& rng) {
  for (const auto& [child, list] : lists)
    for (const Match& m : w.matches) if (m.reg == child) return {};
  std::vector<int> filed;
  for (const auto& [child, list] : lists) {
    refile_regulation(w, t, child, list, rng, true, nullptr, int(w.date & 0xFFFF));
    filed.push_back(child);
  }
  return filed;
}

std::vector<int> create_split_stage(World& w, const CompetitionTables& t, int league, Xorshift128& rng) {
  // The game reads its live standings (Competition_Standings_Get); the port's are reg_table's (see the tie-break note in ml_day.h).
  std::vector<uint32_t> standings;
  for (const auto& row : reg_table(w, league)) standings.push_back(row.team);
  return file_split_stage(w, t, split_stage_lists(w, league, standings), rng);
}

}  // namespace pes::ml
