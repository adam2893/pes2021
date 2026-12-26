// The conditions of the story scenes: function 2 (vtable slot 2) of the mode::offline::ScenarioJudge classes, one per id (docs/s1d-scenes.tsv has
// each address). Read 2026-12-24 (IDA; PS4 as second reading); compared with the original program by src/tools/oracle/spec_scenes.py.
//
// Common to all: the club is the manager's (EditData_FindTeamByKind kind 0), its league Competition_Team_GetLeagueRegulation mode 0, and table
// places and points are compared unsigned, so "not in the table" (-1) is past every place.
#include <algorithm>
#include <initializer_list>
#include <iterator>
#include <numeric>
#include <optional>
#include <vector>

#include "competition/derby.h"
#include "ml/calendar.h"
#include "ml/date.h"
#include "ml/messages.h"
#include "ml/ml_day_internal.h"
#include "ml/objectives_internal.h"
#include "ml/player_event_pick.h"
#include "ml/regulation_queries.h"
#include "ml/scenes.h"
#include "ml/season_build.h"
#include "ml/standings_world.h"
#include "ml/title_race.h"
#include "ml/user_precheck.h"
#include "scout/club_plan.h"
#include "scout/day_calendar.h"

namespace pes::ml {

namespace {

using detail::league_of;
using pes::competition::kInvalidTeamHandle;

constexpr uint32_t kNone = 0xFFFFFFFFu;
constexpr int kNoReg = 0xFFFF;

struct Context : ObjectiveContext {
  const World::RegWords* league_words = nullptr;  // null without a league
  int league = kNoReg;
};

// ---- Helpers ----

bool event_today(const Context& c, int type) { return calendar_has_event(c.w, type, c.today); }
bool league_in(const Context& c, int period) { return c.league_words && period_of(*c.league_words) == period; }
uint32_t division(const Context& c) { return c.league_words ? c.league_words->w304 >> 30 : 0; }  // 1 the top division, 2 the second
bool has_division_below(const Context& c) { return c.league_words && c.league_words->below != -1; }
uint32_t team_count(const Context& c) { return c.league_words ? c.league_words->w308 >> 16 & 0x7F : 0; }

int rank_byte(const Context& c, uint32_t team) { return scout::ranking_byte(c.w, team); }
// 0x140F43E50: the club-ranking byte in four bands, 0 the best.
int club_band(const Context& c) {
  const int b = rank_byte(c, c.club);
  return b == 8 || b == 9 ? 0 : b == 6 || b == 7 ? 1 : b == 4 || b == 5 ? 2 : 3;
}
// 0x140F43EA0: the squad's rating rank in the league: the first three, then thirds of the table.
int squad_band(const Context& c) {
  const uint32_t rank = detail::owner_rating_rank(c, c.league), n = team_count(c);
  return rank <= 3 ? 0 : rank <= n / 3 ? 1 : rank <= 2 * n / 3 ? 2 : 3;
}

// The club's place; -1 when it is not in the table or no club of it has played yet (the runtime table then holds no places). The conditions compare
// it unsigned: without a place it is past every place.
uint32_t place(const Context& c, int reg) {
  const auto table = reg_table(c.w, reg);
  const auto it = std::find_if(table.begin(), table.end(), [&](const auto& r) { return r.team == c.club; });
  const bool begun = std::any_of(table.begin(), table.end(), [](const auto& r) { return r.played != 0; });
  return begun && it != table.end() ? uint32_t(it - table.begin()) + 1 : kNone;
}
uint32_t place(const Context& c) { return place(c, c.league); }
const pes::competition::StandingRow* table_row(const std::vector<pes::competition::StandingRow>& table, uint32_t team) {
  const auto it = std::find_if(table.begin(), table.end(), [&](const auto& r) { return r.team == team; });
  return it == table.end() ? nullptr : &*it;
}
uint32_t points_of(const World& w, int reg, uint32_t team) {
  const auto table = reg_table(w, reg);
  const auto* row = table_row(table, team);
  return row ? uint32_t(row->points) : kNone;
}
uint32_t played_of(const World& w, int reg, uint32_t team) {
  const auto table = reg_table(w, reg);
  const auto* row = table_row(table, team);
  return row ? uint32_t(row->played) : 0;
}
// 0x141545D20: the matches a club has left in a league (rounds of the regulation times the opponents, less those played); 0 before its entrants
// are stored.
uint32_t matches_left(const World& w, int reg, uint32_t team) {
  const World::RegWords* r = reg_of(w, reg);
  const uint32_t n = r ? r->w308 >> 16 & 0x7F : 0;
  if (!r || !(r->w304 >> 8 & 1) || n == 0) return 0;
  return (r->w308 >> 29) * (n - 1) - played_of(w, reg, team);
}
// 0x14218E550: one of the last places, as many as the league relegates.
bool in_last_places(const Context& c) {
  const auto* row = c.t.competitions.kickoff.find(c.league);
  const auto table = reg_table(c.w, c.league);
  const size_t n = row ? size_t(std::max(row->relegated, 0)) : 0;
  for (size_t k = 0; k < n && k < table.size(); ++k)
    if (table[table.size() - 1 - k].team == c.club) return true;
  return false;
}

// 0x14218E780: at the points per match (whole number) each club has so far, how the final total of the club now at `at` compares with the manager's
// club's after `less` points are taken from it. The first phase of a split league counts the matches (period 11: the country's period-12 regulation).
enum class Versus { Below = 0, AtMost = 1, AtLeast = 2, Above = 3 };
bool projected(const Context& c, Versus v, uint32_t at, uint32_t less) {
  const auto table = reg_table(c.w, c.league);
  if (at == 0 || at > table.size()) return false;
  const uint32_t other = table[at - 1].team;
  const int counted = league_in(c, 11) ? country_regulation(c.w, c.league, 12) : c.league;
  const auto total = [&](uint32_t team) -> std::optional<uint32_t> {
    const uint32_t points = points_of(c.w, c.league, team), played = played_of(c.w, counted, team);
    if (played == 0) return std::nullopt;  // the game divides by zero here: it only asks at mid-season
    return points / played * matches_left(c.w, counted, team) + points;
  };
  const auto mine = total(c.club), theirs = total(other);
  if (!mine || !theirs) return false;
  const uint32_t left = int32_t(*theirs - less) < 0 ? 0 : *theirs - less;
  return v == Versus::Below ? left < *mine : v == Versus::AtMost ? left <= *mine : v == Versus::AtLeast ? left >= *mine : left > *mine;
}

// 0x14218E6F0 over the cups of the club's competition category (the context of 0x14218B6E0): still in one of them.
constexpr int kCategories[] = {2, 3, 5, 8};
int category(const Context& c) {  // 0 when none
  const auto it = std::find_if(std::begin(kCategories), std::end(kCategories), [&](int k) { return detail::in_category(c, {k}); });
  return it == std::end(kCategories) ? 0 : *it;
}
// 0x140F44000: the final stage of the continental cup his club plays in.
uint16_t cup_finals(const Context& c) {
  const int code = category(c);
  return code == 2 ? 4 : code == 3 ? 6 : code == 8 ? 16 : code == 5 ? 10 : 0xFFFF;
}
bool any_cup_alive(const Context& c, SceneOutcome& o) {
  const int code = category(c);
  bool unknown = false;
  for (const auto& [reg, words] : c.w.reg_words) {
    if (code == 0 || words.kind != code) continue;
    const std::optional<bool> alive = detail::alive_in_cup(c, reg);
    if (alive && *alive) return true;
    unknown |= !alive;
  }
  o.unsupported |= unknown;
  return false;
}

// 0x1415411E0: the clubs a league promotes without its play-offs (the period-4 regulations of its country); -1 when it promotes none.
uint32_t promoted_directly(const Context& c) {
  const auto* row = c.t.competitions.kickoff.find(c.league);
  if (!row || row->promoted == 0 || !c.league_words) return kNone;
  uint32_t n = uint32_t(row->promoted);
  for (const auto& [id, teams] : c.w.regs)
    if (const World::RegWords* r = reg_of(c.w, id); r && period_of(*r) == 4 && area_of(*r) == area_of(*c.league_words)) --n;
  return n;
}
bool has_promotion_playoff(const Context& c) { return country_regulation(c.w, c.league, 4) != kNoReg; }
// 0x14218EE20: the size of the upper half of a split league (the period-13 regulation's +0x30C bits 0-6); -1 without one.
uint32_t upper_half_size(const Context& c) {
  const World::RegWords* r = reg_of(c.w, country_regulation(c.w, c.league, 13));
  return r ? r->w30c & 0x7F : kNone;
}

// OwnerObjective key of the first active record (0x140FB6AB0): the season objective the manager has now.
int objective_key(const Context& c) {
  for (const OwnerObjective& r : c.w.objectives) {
    if (r.state != OwnerObjective::Active || r.flag != 0) continue;
    const int id = int(&r - c.w.objectives.data());
    for (const auto& k : c.t.scenes.objective_keys)
      if (k.id == id) {
        if (k.key != 0) return k.key;
        break;
      }
  }
  return 0;
}

// 0x141541160: the last table place of a top league that leads to a continental cup: slot kind 1, 4 or 7 by the club's confederation.
uint32_t continental_place(const Context& c) {
  const int conf = detail::confederation(c), kind = conf == 0 ? 1 : conf == 1 ? 4 : conf == 2 ? 7 : -1;
  uint32_t best = kNone;
  if (kind < 0 || division(c) != 1 || !is_league_type(period_of(*c.league_words))) return best;
  for (const auto& s : c.t.competitions.qual_slots)
    if (s.reg == c.league && s.kind == kind && s.pos >= 13 && s.pos <= 40 && (best == kNone || best < uint32_t(s.pos - 12))) best = uint32_t(s.pos - 12);
  return best;
}

// ---- Matches ----

bool league_match(const Context& c) {
  const World::RegWords* r = reg_of(c.w, c.match.reg);
  return r && is_league_type(period_of(*r));
}
bool plays(const Match& m, uint32_t team) { return m.home == team || m.away == team; }
uint32_t other_side(const Match& m, uint32_t team) { return m.home == team ? m.away : m.home; }
const Match* record_of(const World& w, int record) {
  for (const Match& m : w.matches)
    if (int(m.record) == record) return &m;
  return nullptr;
}
uint32_t opponent_today(const Context& c) {
  const Match* m = record_of(c.w, c.match.id);
  return m ? other_side(*m, c.club) : kInvalidTeamHandle;
}
const Match* club_match_on(const Context& c, uint32_t date) {
  for (const Match& m : c.w.matches)
    if (m.date == date && plays(m, c.club)) return &m;
  return nullptr;
}
int outcome_for(const Match& m, uint32_t team) { return match_record_outcome(m, m.home == team ? 0 : 1); }
uint32_t winner_of(const Match& m) {
  const int r = match_record_result(m);
  return r == 1 ? m.home : r == 2 ? m.away : kInvalidTeamHandle;
}

// ---- Records shown before ----

struct Shown {
  int id = -1;
  SceneRecord r;
};
bool is_shown(const SceneRecord& r) { return r.state == SceneRecord::Shown || r.state == SceneRecord::Repeated; }
template <class F>
Shown first_shown(const Context& c, F&& of) {
  for (size_t id = 0; id < c.w.scenes.size(); ++id)
    if (is_shown(c.w.scenes[id]) && of(c.t.scenes.rows[id])) return {int(id), c.w.scenes[id]};
  return {};
}
// 0x140F46370 / 0x140F462D0: the scene shown in a series; in the series that leads to scene `id`.
Shown shown_in(const Context& c, int series) { return first_shown(c, [&](const SceneTables::Row& r) { return r.series == series; }); }
Shown shown_before(const Context& c, int id) {
  return first_shown(c, [&](const SceneTables::Row& r) { return r.next == c.t.scenes.rows[size_t(id)].series; });
}

template <class T>
void put(std::array<T, 3>& to, std::initializer_list<T> from) { std::copy(from.begin(), from.end(), to.begin()); }
bool post_scene(SceneOutcome& o) {
  o.message = msg::kSceneNews;
  return true;
}

// ---- Players ----

uint64_t ref_of(const World& w, uint32_t player) { return uint64_t(player) | uint64_t(w.players[player].id30) << 32; }
bool no_player(uint64_t ref) { return ref >> 32 == 0; }
int player_class(const World& w, uint32_t player) { return std::min(w.dev[player].f[0x30], 7); }
bool goalkeeper(const World& w, uint32_t player) { return w.dev[player].f[0] == 0; }
bool starts(const Team& t, size_t squad_index) {
  return std::find(t.slots.begin(), t.slots.begin() + 11, uint8_t(squad_index)) != t.slots.begin() + 11;
}

// 0x14158A380: a player's figures in a competition, over every match record whose lineups hold him.
struct Figures {
  int goals = 0;
  int rating = 0;  // the mean of his ratings x 10, rounded
};
Figures figures_in(const World& w, uint64_t player, int reg) {
  int goals = 0, sum = 0, rated = 0;
  for (const Match& m : w.matches) {
    if (m.reg != reg) continue;
    for (const auto& side : m.result)
      for (const Match::ResultEntry& e : side)
        if (e.ref == player) {
          goals += e.goals;
          if (e.rating != 0) sum += e.rating, ++rated;
          goto next_match;  // the first entry that holds him
        }
  next_match:;
  }
  return {goals, rated ? int(float(sum) / float(rated) + 0.5f) : 0};
}

// 0x1415763C0 / 0x141576580: the season a club is in: from 1 July when it takes part in the summer tournaments, else the calendar year.
struct Season {
  uint32_t first, last;
};
Season season_of(const Context& c, uint32_t team) {
  const int y = date_year(c.today);
  if (!icc_eligible(c.w, c.t.competitions, team)) return {make_date(y, 1, 1), make_date(y, 12, 31)};
  const int start = date_before(c.today, make_date(y, 7, 1)) ? y - 1 : y;
  return {make_date(start, 7, 1), make_date(start + 1, 6, 30)};
}

void name_players(SceneOutcome& o, const World& w, const std::vector<uint32_t>& players) {
  for (size_t k = 0; k < players.size() && k < 3; ++k) o.record.players[k] = ref_of(w, players[k]);
}

// ---- 0-6: the first press conference ----

bool first_conference(const Context& c, int id, SceneOutcome& o) {
  if (id == 6) return std::any_of(c.w.messages.begin(), c.w.messages.end(), [](const World::Message& m) { return m.id == 45; });
  if (c.w.scene_active) return false;
  const int squad = squad_band(c);
  const bool second = division(c) == 2;
  switch (id) {
    case 0:
    case 1:
      if (second || (club_band(c) == 0) != (id == 0) || squad != 0) return false;
      if (id == 1) o.record.regs[0] = cup_finals(c);
      o.record.teams[0] = c.club;
      return true;
    case 2: return !second && club_band(c) == 0 && squad == 1;
    case 3: return !second && club_band(c) != 0 && squad == 1;
    case 4: return squad == 2 || (squad == 3 && division(c) == 1 && !has_division_below(c)) || second;
    default:
      if (squad < 2 || !has_division_below(c)) return false;
      o.record.teams[0] = c.club;
      return true;
  }
}

// ---- 7-15: the season objective ----

bool season_objective(const Context& c, int id, SceneOutcome& o) {
  if (c.w.scene_active && !event_today(c, 1)) return false;
  const int key = objective_key(c);
  const bool second_tier = c.league_words && period_of(*c.league_words) >= 6 && period_of(*c.league_words) <= 10;
  const uint32_t n = team_count(c), below_middle = (n >> 1) - 2;
  uint32_t a = 0xFF, b = 0xFF;
  if (id == 15) {
    if (key != 0 && !second_tier) return false;
    a = n / 3, b = 2 * n / 3;
  } else {
    static constexpr int kKeys[] = {2, 2, 3, 4, 5, 6, 7, 1};  // scenes 7..14
    const bool best = rank_byte(c, c.club) >= 9;
    if (second_tier || key != kKeys[id - 7] || (id == 7 && !best) || (id == 8 && best)) return false;
    switch (id) {
      case 8: a = continental_place(c); break;
      case 9:
      case 10: a = continental_place(c), b = below_middle; break;
      case 11: a = n / 3, b = 2 * n / 3; break;
      case 12: a = below_middle; break;
      case 13: a = below_middle, b = continental_place(c); break;
      default: break;
    }
  }
  o.record.places = {uint8_t(a), uint8_t(b)};
  o.message = msg::kObjectiveTalk;
  return true;
}

// ---- 16-28: how the objective stands at mid-season ----

bool mid_season(const Context& c, int id, SceneOutcome& o) {
  if (!event_today(c, 6)) return false;
  if (id == 28) return true;
  const OwnerEvaluation e = owner_evaluation(c.w, c.t.finance);
  const int key = e.key;
  const auto last_or_place = [&](uint32_t last) {  // the place a changed objective asks for: just above the last ones, else today's
    const size_t rows = reg_table(c.w, c.league).size();
    const bool relegation = has_division_below(c) && (last == 4 || division(c) == 1);
    const bool low = relegation ? in_last_places(c) : last == 4 ? place(c) >= rows - 4 : place(c) > rows - 3;
    o.record.places[0] = uint8_t(low ? rows - last : place(c));
  };
  switch (id) {
    case 16:
      switch (key) {
        case 1: return place(c) == 1 && any_cup_alive(c, o);
        case 2:
        case 6: return place(c) <= 3;
        case 3: return any_cup_alive(c, o);
        case 4:
        case 5: return place(c) <= e.target + 2;
        case 9: return place(c) <= promoted_directly(c) + 2;
        default: return false;
      }
    case 17: return (key == 1 || key == 3) && !any_cup_alive(c, o) && projected(c, Versus::AtMost, 1, 16);
    case 18:
      if ((key != 1 && key != 3) || any_cup_alive(c, o) || !projected(c, Versus::Above, 1, 16)) return false;
      last_or_place(4);
      return true;
    case 19: return (key == 1 || key == 2) && any_cup_alive(c, o) && projected(c, Versus::Above, 1, 16);
    case 20: return (key == 4 || key == 5) && projected(c, Versus::AtMost, 1, 16);
    case 21:
      return (key == 4 || key == 5) && has_division_below(c) && division(c) == 1 && projected(c, Versus::Above, 1, 16) && in_last_places(c);
    case 22:
      if ((key != 4 && key != 5) || !projected(c, Versus::Above, 1, 16)) return false;
      last_or_place(3);
      return true;
    case 23: return key == 8 && league_in(c, 11) && projected(c, Versus::Above, upper_half_size(c), 3);
    case 24: return key == 7;
    case 25: {
      const auto* row = c.t.competitions.kickoff.find(c.league);
      return key == 10 && division(c) == 1 && has_division_below(c) &&
             projected(c, Versus::Above, team_count(c) - uint32_t(row ? row->relegated : 0), 0);
    }
    case 26:
      if ((key != 6 && key != 9) || division(c) != 2 || has_promotion_playoff(c) || !projected(c, Versus::Above, promoted_directly(c), 16)) return false;
      o.record.places[0] = uint8_t(team_count(c) >> 1);
      return true;
    default: return key == 6 && division(c) == 2 && has_promotion_playoff(c) && projected(c, Versus::Above, promoted_directly(c), 16);
  }
}

// ---- 29-33: the objective at the season's end ----

bool season_end(const Context& c, int id, SceneOutcome&) {
  if (!event_today(c, 0x20)) return false;
  if (shown_in(c, 2).r.objective_changed != (id == 30 || id >= 32)) return false;
  const OwnerEvaluation e = owner_evaluation(c.w, c.t.finance);
  switch (id) {
    case 29:
    case 30: return e.state == OwnerObjective::Achieved;
    case 31: return e.key != 10 && e.state == OwnerObjective::Failed;
    case 33: return e.state == OwnerObjective::Failed;  // the manager loses his job
    default: break;
  }
  switch (e.key) {
    case 2: return place(c) <= 3;
    case 3: {
      const int code = category(c);
      return code != 0 && competition_place_by_code(c.w, code, c.club) <= 4;
    }
    case 5: return place(c) <= e.target + 2;
    case 7: {
      if (!league_in(c, 11)) return false;
      const uint32_t upper = place(c, country_regulation(c.w, c.league, 13));
      return upper == kNone ? place(c, country_regulation(c.w, c.league, 14)) <= 3 : upper <= 6;
    }
    case 8: {
      const uint32_t size = league_in(c, 11) ? upper_half_size(c) : kNone;
      return size != kNone && place(c, country_regulation(c.w, c.league, 12)) <= size + 2;
    }
    default: return false;
  }
}

// ---- 149-153: the manager's post at risk ----

// 0x1789474 + 14 days and today + 14 days on either side of calendar event 6: the first stop within 14 days of the winter window's preparation.
bool two_weeks_before_winter(const Context& c) {
  constexpr int kWinterWindow = 6, kDays = 14;
  std::vector<std::string> issues;
  const scout::DayCalendar calendar(c.w, false, issues);
  const auto passed = [&](uint32_t date) { return calendar.passed(kWinterWindow, date_from_day_number(day_number(date) + kDays)); };
  return passed(c.today) && !(c.w.duty_from && passed(c.w.duty_from));
}

// The group stage of the continental cup his club plays in (0x140F44000, 0x14150AF30 with 2): of the regulations of its competition that stand for
// themselves or first for their parent, the first of type 2 but the qualifying ties. -1 when none.
int continental_groups(const Context& c) {
  const int code = category(c);
  std::vector<int> parents;
  for (const auto& [id, teams] : c.w.regs) {
    const World::RegWords* r = reg_of(c.w, id);
    if (code == 0 || !r || r->kind != code) continue;
    const int parent = r->w76 == -1 ? id : r->w76;
    if (std::find(parents.begin(), parents.end(), parent) != parents.end()) continue;
    parents.push_back(parent);
    if (r->type == 2 && !is_preliminary_type(period_of(*r))) return id;
  }
  return -1;
}

bool post_at_risk(const Context& c, int id, SceneOutcome& o) {
  if (id >= 152) {
    if (!two_weeks_before_winter(c)) return false;
    const OwnerEvaluation e = owner_evaluation(c.w, c.t.finance);
    if (id == 153) return e.key == 5 && place(c) > uint32_t(e.target) + 5;
    constexpr int kOutInTheGroup = 10;
    const int groups = e.key == 3 ? continental_groups(c) : -1;
    if (groups < 0 || competition_place(c.w, groups, c.club) != kOutInTheGroup) return false;
    o.record.reg = o.record.regs[0] = cup_finals(c);  // the knockout stage he has missed
    return true;
  }
  const Match* last = record_of(c.w, c.w.job.last_match);
  if (!last) return false;
  constexpr int kUltimatum = 5, kDecision = 6;  // rounds of his league
  if (id != 149) return last->round == kDecision && last->reg == shown_in(c, 34).r.reg && (winner_of(*last) == c.club) == (id == 150);
  if (date_year(c.today) <= 2020 || last->round != kUltimatum || last->reg != c.league) return false;
  const int standing = rank_byte(c, c.club), row = standing >= 7 ? 0 : standing >= 5 ? 1 : standing >= 3 ? 2 : 3;  // not club_band's bounds
  const int32_t most = c.t.scenes.ultimatum_points[size_t(row * 4 + squad_band(c))];
  if (most == 0 || points_of(c.w, c.league, c.club) > uint32_t(most)) return false;
  o.record.reg = uint16_t(c.league);
  return true;
}

// ---- 34-39: the summer tournament ----

bool tournament(int reg) { return reg >= 105 && reg <= 107; }

bool tournament_start(const Context& c, int id, SceneOutcome& o) {
  const Team* t = c.w.team_of(c.club);
  if (id == 36 || !t || !tournament(c.match.reg) || c.match.round != 0) return false;
  uint32_t best = kNone;
  std::array<int, 3> best_key{};
  for (size_t k = 0; k < t->roster.size(); ++k) {
    const uint32_t p = t->roster[k];
    if (starts(*t, k) || (c.w.players[p].age <= 21) != (id == 34)) continue;
    const std::array<int, 3> key{player_class(c.w, p), detail::rating_of(c.w, p, c.t.development), c.w.players[p].age};
    if (best == kNone || key > best_key) best = p, best_key = key;
  }
  if (best == kNone) return false;
  o.record.player = o.record.players[0] = ref_of(c.w, best);
  o.record.reg = uint16_t(c.match.reg);
  o.record.team = c.club;
  return true;
}

// Once the club's tournament is over: how the player of the scene before did in it.
bool tournament_end(const Context& c, int id, SceneOutcome& o) {
  int reg = 105;
  while (reg <= 107 && !detail::lists_club(c, reg)) ++reg;
  if (id == 40 || reg > 107 || !regulation_complete(c.w, reg)) return false;
  const auto& dates = reg == 106 ? c.t.competitions.rounds(106) : c.t.competitions.rounds(105);
  if (dates.empty() || day_of_year(c.w.duty_from) > dates.back().day || c.w.day <= dates.back().day) return false;
  const uint64_t player = shown_before(c, id).r.player;
  if (no_player(player)) return false;
  const Figures f = figures_in(c.w, player, reg);
  const bool good = f.rating >= 65, fair = f.rating >= 57 && f.rating <= 64, poor = f.rating >= 1 && f.rating <= 56;
  if (id == 37 ? !good : id == 38 ? !fair && f.goals == 0 : !poor || f.goals != 0) return false;
  o.record.players[0] = o.record.player = player;
  o.record.regs[0] = o.record.reg = uint16_t(reg);
  o.record.team = c.club;
  return true;
}

// ---- 41-57: the league begins ----

bool league_opening(const Context& c, int id, SceneOutcome& o) {
  const bool stayed = c.w.job.previous_club == c.club;  // the manager's entry before this season's names the same club
  if (stayed != (id == 44) || !league_match(c) || c.match.round != 0) return false;
  if (id == 41) {  // News_UserClub_RankPlayers (0x140F45A40) case 41: the squad's players who joined after the manager
    const Team* t = c.w.team_of(c.club);
    size_t n = 0;
    for (uint32_t p : t ? t->roster : std::vector<uint32_t>{})
      if (date_before(c.w.job.since(), c.w.players[p].joined)) {
        if (n < 3) o.record.players[n] = ref_of(c.w, p);
        ++n;
      }
    o.record.player = o.record.players[0];
    return n != 0;
  }
  o.record.teams[0] = opponent_today(c);
  o.record.team = c.club;
  return true;
}

bool league_first_result(const Context& c, int id, SceneOutcome& o) {
  const uint32_t date = shown_in(c, 6).r.date;
  const Match* m = date == c.w.duty_from ? club_match_on(c, date) : nullptr;
  if (!m) return false;
  const uint32_t winner = winner_of(*m);
  switch (id) {
    case 48: put(o.record.teams, {c.club}); return winner == c.club;
    case 49: put(o.record.teams, {other_side(*m, c.club), c.club}); return winner == kInvalidTeamHandle;
    case 50: put(o.record.teams, {c.club, winner}); return winner != c.club && winner != kInvalidTeamHandle;
    default: return false;
  }
}

// 0x140F44780: the points after three rounds against what a club of this rank with this squad should have: 0 enough, 1 fair, 2 too few.
int start_band(const Context& c) {
  const uint16_t limits = c.t.scenes.points_band[size_t(club_band(c) * 4 + squad_band(c))];
  const uint32_t points = points_of(c.w, c.league, c.club) & 0xFF;
  return points >= (limits & 0xFFu) ? 0 : points < uint32_t(limits >> 8) ? 2 : 1;
}

bool league_after_three(const Context& c, int id, SceneOutcome& o) {
  static constexpr int kBand[] = {-1, 0, 0, -1, 1, -1, 2};  // 51..57
  if (kBand[id - 51] < 0 || !league_match(c) || c.match.round != 3 || start_band(c) != kBand[id - 51]) return false;
  o.record.teams[0] = c.club;
  if (id == 55) return true;
  if (id == 57) return post_scene(o);
  const Team* t = c.w.team_of(c.club);
  const auto* slot = t ? competition_slot(*t, c.match.reg) : nullptr;
  const int wins = slot ? slot->wins : 0;
  if (id == 52 ? wins != 3 : wins >= 3) return false;
  if (id == 52) {
    const Match* last = nullptr;
    for (const Match& m : c.w.matches)
      if (m.reg == c.match.reg && m.round == 2 && plays(m, c.club) && has_date(m.date) && !date_before(c.today, m.date)) last = &m;
    if (!last) return false;
    o.record.teams[1] = other_side(*last, c.club);
    o.record.reg = uint16_t(c.match.reg);
  }
  return post_scene(o);
}

// ---- 58-60: squad rotation before a cup match ----

// 0x140F43B00: how often each of the players was on the pitch in his club's matches of the season (regulations 58 and 103 left out).
std::vector<int> appearances(const Context& c, const std::vector<uint32_t>& squad) {
  std::vector<int> n(squad.size(), 0);
  const Season season = season_of(c, c.club);
  for (const Match& m : c.w.matches) {
    if (!plays(m, c.club) || !has_date(m.date) || date_before(m.date, season.first) || date_before(season.last, m.date) || m.reg == 58 || m.reg == 103) continue;
    for (const Match::ResultEntry& e : m.result[m.home == c.club ? 0 : 1]) {
      const auto it = std::find_if(squad.begin(), squad.end(), [&](uint32_t p) { return e.played && ref_of(c.w, p) == e.ref; });
      if (it != squad.end()) ++n[size_t(it - squad.begin())];
    }
  }
  return n;
}

bool rotation(const Context& c, int id, SceneOutcome& o) {
  const World::RegWords* reg = reg_of(c.w, c.match.reg);
  const Team *t = c.w.team_of(c.club), *opponent = c.w.team_of(opponent_today(c));
  if (!reg || !is_cup_period(period_of(*reg)) || !t || !opponent) return false;
  const int64_t today = day_number(c.today);
  const auto soon = [&](const Match& m) { const int64_t d = has_date(m.date) ? day_number(m.date) - today : 0; return d >= 1 && d <= 7 && plays(m, c.club); };
  if (std::count_if(c.w.matches.begin(), c.w.matches.end(), soon) < 2) return false;  // 0x141585DD0
  const int own = team_rating_value(c.w, c.t.development, (*t).development), other = team_rating_value(c.w, c.t.development, *opponent);
  const bool derby = pes::competition::get_relation(c.t.competitions.derbies, c.club, opponent->handle).has_value();
  const auto available = [&](uint32_t p) { return c.w.players[p].days_out == 0; };
  uint32_t best = kNone;
  if (id == 60) {  // against an equal or a rival: the best of those who have played less than the eleven most used
    if (own - 5 >= other && !derby) return false;
    std::vector<uint32_t> squad = t->roster;
    const std::vector<int> played = appearances(c, squad);
    std::vector<size_t> order(squad.size());
    std::iota(order.begin(), order.end(), size_t(0));
    std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) { return played[a] > played[b]; });
    for (size_t k = 11; k < order.size(); ++k) {
      const uint32_t p = squad[order[k]];
      if (goalkeeper(c.w, p) || !available(p)) continue;
      if (best == kNone || detail::rating_of(c.w, p, c.t.development) > detail::rating_of(c.w, best, c.t.development)) best = p;
    }
    if (best == kNone) return false;
    o.record.players[0] = o.record.player = ref_of(c.w, best);
    o.record.teams[0] = opponent->handle;
    return true;
  }
  if (own - 4 <= other || derby) return false;
  for (size_t k = 0; k < t->roster.size(); ++k) {
    const uint32_t p = t->roster[k];
    if (starts(*t, k) || goalkeeper(c.w, p)) continue;
    const int age = c.w.players[p].age;
    if (id == 59 && age < 22) return false;
    if ((id == 58 && age > 21) || !available(p)) continue;
    if (best == kNone || (id == 58 ? detail::rating_of(c.w, p, c.t.development) > detail::rating_of(c.w, best, c.t.development) : age < c.w.players[best].age)) best = p;
  }
  if (best == kNone) return false;
  o.record.players[0] = o.record.player = ref_of(c.w, best);
  if (id == 59) return true;
  o.record.teams[0] = c.club;
  o.record.reg = uint16_t(c.match.reg);
  return post_scene(o);
}

// ---- 85-93: on the way to a derby ----

// A match before today, back to the season's first day (event 1).
bool earlier_this_season(const Context& c, const Match& m) {
  if (!has_date(m.date) || !date_before(m.date, c.today)) return false;
  const auto start = calendar_event_date(c.w, 1);
  return !start || date_before(c.today, *start) || !date_before(m.date, *start);
}
// 0x142198460: how the club's last league derby against `rival` before today ended for it, back to the season's first day (event 1); 3 none.
int last_derby(const Context& c, uint32_t rival) {
  const Match* last = nullptr;
  if (!pes::competition::get_relation(c.t.competitions.derbies, c.club, rival)) return 3;
  for (const Match& m : c.w.matches) {
    const World::RegWords* r = reg_of(c.w, m.reg);
    if (!plays(m, c.club) || !plays(m, rival) || !r || !is_league_type(period_of(*r)) || !earlier_this_season(c, m)) continue;
    if (!last || date_before(last->date, m.date)) last = &m;
  }
  return last ? outcome_for(*last, c.club) : 3;
}
// 0x1415774E0's test: the last day of a season (30 June).
int64_t season_last_day(const Context& c) {
  const int y = date_year(c.today);
  const uint32_t end = make_date(y, 6, 30);
  return day_number(date_before(end, c.today) ? make_date(y + 1, 6, 30) : end);
}
// The club's matches from today up to the season's last day, by date.
std::vector<const Match*> matches_ahead(const Context& c) {
  std::vector<const Match*> out;
  const int64_t last = season_last_day(c);
  for (const Match& m : c.w.matches)
    if (has_date(m.date) && !date_before(m.date, c.today) && day_number(m.date) < last && plays(m, c.club)) out.push_back(&m);
  std::stable_sort(out.begin(), out.end(), [](const Match* a, const Match* b) { return date_before(a->date, b->date); });
  return out;
}
bool league_record(const World& w, const Match& m) {
  const World::RegWords* r = reg_of(w, m.reg);
  return r && is_league_type(period_of(*r));
}
// 0x14157EA10: the matches the club plays before its next league derby against `rival` (today's counts), and that derby's date; 0 when none comes.
struct DerbyAhead {
  int matches = 0;
  uint32_t date = kDateInvalid;
};
DerbyAhead derby_ahead(const Context& c, uint32_t rival, bool league_only) {
  DerbyAhead out;
  const bool derby = pes::competition::get_relation(c.t.competitions.derbies, c.club, rival).has_value();
  for (const Match* m : matches_ahead(c)) {
    const bool league = league_record(c.w, *m);
    if (league && derby && plays(*m, rival)) return {out.matches, m->date};
    if (league || !league_only) ++out.matches;
  }
  return {};
}
// 0x142198050: the derby opponent of the league matches ahead: the first of the rival pair table, else the best rated.
uint32_t derby_rival(const Context& c) {
  uint32_t best = kInvalidTeamHandle;
  int best_rating = -1;
  for (const Match* m : matches_ahead(c)) {
    const uint32_t other = other_side(*m, c.club);
    const Team* t = c.w.team_of(other);
    if (!league_record(c.w, *m) || !t || !pes::competition::get_relation(c.t.competitions.derbies, c.club, other)) continue;
    if (pes::competition::rival_eligible(c.t.competitions.rivals, c.club, other)) return other;
    if (const int r = team_rating_value(c.w, c.t.development, (*t).development); r > best_rating) best = other, best_rating = r;
  }
  return best;
}

bool derby_two_before(const Context& c, int id, SceneOutcome& o) {
  const uint32_t rival = derby_rival(c);
  if (id == 87 || c.match.id == 0xFFFF || !league_match(c) || last_derby(c, rival) != 3) return false;
  const DerbyAhead ahead = derby_ahead(c, rival, true);
  if (ahead.matches != 2) return false;
  if (id == 85 && (rank_byte(c, c.club) < 8 || rank_byte(c, rival) < 8)) return false;
  o.record.team = opponent_today(c);
  o.record.teams[0] = rival;
  if (id == 85) o.record.dates[0] = ahead.date;
  return post_scene(o);
}

// The match the club played on the day the scene of `series` was shown, when that is over; null otherwise.
const Match* match_of(const Context& c, const Shown& s) {
  if (c.match.id == 0xFFFF || !date_before(s.r.date, c.today)) return nullptr;
  return club_match_on(c, s.r.date);
}

bool derby_one_before(const Context& c, int id, SceneOutcome& o) {
  const Shown before = shown_in(c, 22);
  const Match* m = league_match(c) ? match_of(c, before) : nullptr;
  if (!m || (winner_of(*m) == c.club) != (id == 88)) return false;
  if (before.r.team != kInvalidTeamHandle) {
    o.record.team = opponent_today(c);
    o.record.teams[0] = before.r.teams[0];
  }
  return post_scene(o);
}

bool derby_day(const Context& c, int id, SceneOutcome& o) {
  const Shown before = shown_in(c, 23), first = shown_in(c, 22);
  const Match* m = league_match(c) ? match_of(c, before) : nullptr;
  if (id == 94 || !m || before.id != (id <= 91 ? 88 : 89) || (winner_of(*m) == c.club) != (id == 90 || id == 92)) return false;
  switch (id) {
    case 90: {  // 0x1421961D0: and the best of the rival's outfield players in today's eleven
      put(o.record.teams, {first.r.team, other_side(*m, c.club), first.r.teams[0]});
      std::vector<uint32_t> eleven;
      const Team* rival = c.w.team_of(first.r.teams[0]);
      for (size_t k = 0; rival && opponent_today(c) == rival->handle && k < rival->roster.size(); ++k)
        if (starts(*rival, k) && !goalkeeper(c.w, rival->roster[k])) eleven.push_back(rival->roster[k]);
      std::stable_sort(eleven.begin(), eleven.end(), [&](uint32_t a, uint32_t b) { return detail::rating_of(c.w, a, c.t.development) > detail::rating_of(c.w, b, c.t.development); });
      name_players(o, c.w, eleven);
      break;
    }
    case 91: put(o.record.teams, {before.r.team, first.r.teams[0]}); return true;
    case 92: put(o.record.teams, {first.r.team, before.r.team, first.r.teams[0]}); return true;
    default: break;
  }
  return post_scene(o);
}

// ---- 95-113: the second derby of the season ----

// 0x1421A0600: the club's league keeps its teams for a season of two rounds, and the derby has been played once.
bool second_derby_ahead(const Context& c, uint32_t rival) {
  return c.league_words && is_first_league_period(period_of(*c.league_words)) && c.league_words->w308 >> 29 == 2 && last_derby(c, rival) != 3;
}
// 0x1421A06D0: the leader's lead is smaller than the number of matches the club has left.
bool can_catch_leader(const Context& c, uint32_t team, int reg) {
  const auto table = reg_table(c.w, reg);
  return !table.empty() && uint32_t(table.front().points) - points_of(c.w, reg, team) < matches_left(c.w, reg, team);
}

bool derby_again(const Context& c, int id, SceneOutcome& o) {
  const uint32_t rival = shown_in(c, 22).r.teams[0];
  if (id > 97 || c.match.id == 0xFFFF || !second_derby_ahead(c, rival)) return false;
  const DerbyAhead ahead = derby_ahead(c, rival, false);
  if (ahead.matches != 2) return false;
  if (id == 97) {
    o.record.team = o.record.teams[0] = rival;
    return true;
  }
  const uint32_t own = points_of(c.w, c.league, c.club), theirs = points_of(c.w, c.league, rival);
  if (own == theirs || !can_catch_leader(c, c.club, c.league) || !can_catch_leader(c, rival, c.league)) return false;
  if (place(c) > 4) return false;
  const auto table = reg_table(c.w, c.league);
  const auto* row = table_row(table, rival);
  if (!row || row - table.data() >= 4) return false;
  if ((last_derby(c, rival) == 1) != (id == 95)) return false;
  const int32_t gap = int32_t(own - theirs);
  o.record.team = rival;
  put(o.record.teams, {rival, rival});
  if (id == 95) {
    put(o.record.dates, {ahead.date});
    put(o.record.values, {gap, int32_t(day_number(ahead.date) - day_number(c.today))});
  } else {
    put(o.record.values, {gap, gap, gap});
  }
  return post_scene(o);
}

bool derby_again_after(const Context& c, int id, SceneOutcome& o) {
  const Shown before = shown_in(c, 25);
  const Match* m = match_of(c, before);
  const uint32_t rival = before.r.team;
  if (!m) return false;
  if (id == 108) {
    if (league_record(c.w, *m)) return false;
    o.record.team = o.record.teams[0] = rival;
    return true;
  }
  if (!league_record(c.w, *m)) return false;
  const bool close = id <= 103;
  if (close ? before.id != 95 && before.id != 96 : before.id != 97) return false;
  const int own = outcome_for(*m, c.club);
  int theirs = 3;
  for (const Match& r : c.w.matches)
    if (r.date == before.r.date && plays(r, rival)) { theirs = league_record(c.w, r) ? outcome_for(r, rival) : 3; break; }
  const int k = (id - 100) % 4;
  const auto won = [](int outcome, bool want) { return want ? outcome == 0 : outcome == 1 || outcome == 2; };
  if (!won(own, k < 2) || !won(theirs, k % 2 == 0)) return false;
  if (id == 100 || rival == kInvalidTeamHandle) return true;
  o.record.team = o.record.teams[0] = rival;
  if (id == 101) o.record.teams[1] = c.club;
  if (close) o.record.values[0] = int32_t(points_of(c.w, c.league, c.club) - points_of(c.w, c.league, rival));
  return true;
}

bool derby_again_day(const Context& c, int id, SceneOutcome& o) {
  const Shown before = shown_in(c, 26);
  const Match* m = match_of(c, before);
  if (id > 113 || !m) return false;
  const auto after = [&](std::initializer_list<int> ids) { return std::find(ids.begin(), ids.end(), before.id) != ids.end(); };
  const int own = outcome_for(*m, c.club);
  const bool won = own == 0, not_won = own == 1 || own == 2;
  const uint32_t rival = shown_in(c, 25).r.team;
  switch (id) {
    case 109:
      if (!after({100, 101}) || !won) return false;
      if (rival == kInvalidTeamHandle) return true;
      o.record.team = rival;
      o.record.last_outcome = last_derby(c, rival);
      put(o.record.teams, {rival, rival, rival});
      return true;
    case 110: return after({100, 101, 104, 105, 106, 107, 108}) && not_won;
    case 111: return after({102, 103, 106, 107}) && won;
    case 112:
      if (!after({102, 103}) || !not_won) return false;
      o.record.team = rival;
      return true;
    default: return after({104, 105, 108}) && won;
  }
}

// ---- 71: another club has shown interest in one of the manager's players ----

// 0x140EE8420: a type of event whose club the player would leave for, and an offer worth more than the manager may ask.
std::optional<bool> tempted(const Context& c, const PendingEvent& e) {
  static constexpr int kTypes[] = {7, 9, 11, 12, 14, 15, 17};
  if (std::find(std::begin(kTypes), std::end(kTypes), e.type) == std::end(kTypes)) return false;
  const auto rank = [&](uint32_t team) {  // the club-ranking entry's +4, -1 without one, compared unsigned
    const auto& all = c.w.club_ranking;
    const auto it = std::find(all.begin(), all.end(), team);
    return it == all.end() ? kNone : uint32_t(it - all.begin()) + 1;
  };
  if (rank(e.club0()) >= 10 && rank(e.club0()) >= rank(c.club)) return false;
  std::vector<std::string> issues;
  const scout::DayCalendar calendar(c.w, false, issues);
  PickManagerLists lists;
  const std::vector<std::array<uint32_t, kPickRecordClubs>> none;
  pes::competition::Xorshift128 no_draws;
  PickContext pick{c.w, c.t, calendar, no_draws, lists, none, issues, nullptr, c.today};
  PickRecord r;
  r.player = e.player, r.type = e.type, r.clubs = e.clubs, r.value = e.value;
  return event_draw_gate(pick, r);
}

bool robbery(const Context& c, int, SceneOutcome& o) {
  std::vector<std::string> issues;
  if (c.w.player_events.pending.empty() || !scout::DayCalendar(c.w, false, issues).started(6, c.today)) return false;
  for (const PendingEvent& e : c.w.player_events.pending) {
    if (e.matured) continue;
    const std::optional<bool> yes = tempted(c, e);
    o.unsupported |= !yes;
    if (!yes || !*yes || tracker_holds_player(c.w, e.player, 0)) continue;
    o.record.team = o.record.teams[0] = e.club0();
    o.record.player = o.record.players[0] = ref_of(c.w, e.player);
    return true;
  }
  return false;
}

// ---- 117-119: the title race ----

bool title_race(const Context& c, int id, SceneOutcome& o) {
  const Match* last = id == 119 ? nullptr : detail::last_match_this_year(c.w, c.club, c.today);
  if (id == 119 ? c.match.id == 0xFFFF : !last) return false;
  const int reg = id == 119 ? c.match.reg : last->reg;
  const World::RegWords* r = reg_of(c.w, reg);
  const int period = r ? period_of(*r) : 0;
  if (period != 8) {
    if (period != 1 && (period < (id == 119 ? 14 : 13) || period > 15)) return false;
    // 0x1414CF4F0: a second stage (period 9 or 10) decides the title
    if (std::any_of(c.w.reg_words.begin(), c.w.reg_words.end(),
                    [&](const auto& x) { return x.second.kind == r->kind && (period_of(x.second) == 9 || period_of(x.second) == 10); }))
      return false;
  }
  if (regulation_complete(c.w, reg)) return false;
  const TitleRace* race = title_race_of(c.w, reg);
  const uint32_t left = matches_left(c.w, reg, c.club);
  switch (id) {
    case 117: {  // the next win can settle it
      if (left <= 1 || (race && race->state == TitleRace::Won)) return false;
      const auto table = reg_table(c.w, reg);
      const auto* own = table_row(table, c.club);
      return own && std::all_of(table.begin(), table.end(), [&](const auto& x) {
        return x.team == c.club || int32_t(uint32_t(x.points) + 3 * matches_left(c.w, reg, x.team)) < own->points + 3;
      });
    }
    case 118: {  // the last match has settled it: the club's top scorer
      if (!race || race->state != TitleRace::Won || race->previous == TitleRace::Won || date_before(last->date, c.w.duty_from)) return false;
      const Team* t = c.w.team_of(c.club);
      uint32_t best = kNone;
      int goals = 0;
      for (uint32_t p : t ? t->roster : std::vector<uint32_t>{})
        if (const int n = figures_in(c.w, ref_of(c.w, p), reg).goals; best == kNone || n > goals) best = p, goals = n;
      if (best != kNone) o.record.players[0] = ref_of(c.w, best);
      o.record.values[0] = int32_t(left);
      return true;
    }
    default:  // three matches to go and still open
      if (!race || race->state != TitleRace::Open || left != 3) return false;
      o.record.teams[0] = c.club;
      return true;
  }
}

// ---- 154-177: in the locker room before the match ----

constexpr int kFinal = 53, kSemiFinal = 52;

bool rivals(const Context& c, uint32_t other) { return pes::competition::rival_eligible(c.t.competitions.rivals, c.club, other); }

// The club's league matches against rivals, latest first, as the conditions meet them: walking back through its day table (by day of the year) from
// today to the season's first day. In a league that runs with the calendar year that takes the matches still to come after 1 July for earlier ones.
std::vector<const Match*> earlier_rival_matches(const Context& c) {
  std::vector<const Match*> out;
  uint32_t date = c.today;
  for (int k = 0; k < 366; ++k, date = date_from_day_number(day_number(date) - 1)) {
    const size_t row = size_t(day_of_year(date));
    for (int record : row < c.w.day_matches.size() ? c.w.day_matches[row] : std::vector<int>{})
      if (const Match* m = record_of(c.w, record); m && plays(*m, c.club)) {
        // Competition_Reg_IsPlainLeague with its flag: not a stage of another regulation either
        if (date != c.today && league_record(c.w, *m) && regulation_parent_or_self(c.w, m->reg) == m->reg && rivals(c, other_side(*m, c.club))) out.push_back(m);
        break;
      }
    if (calendar_has_event(c.w, 1, date)) break;
  }
  return out;
}

bool locker_room(const Context& c, int id, SceneOutcome& o) {
  const World::RegWords* r = c.match.id == 0xFFFF ? nullptr : reg_of(c.w, c.match.reg);
  const uint32_t opponent = opponent_today(c);
  if (!r) return false;
  const int period = period_of(*r);
  const auto name_opponent = [&] { o.record.team = c.club, o.record.teams[0] = opponent; return true; };
  switch (id) {
    case 154:
      if (c.match.round != 0 || (period != 1 && period != 7 && period != 8 && period != 12)) return false;
      o.record.reg = uint16_t(c.match.reg);
      return name_opponent();
    case 156:  // the season's first league match against a rival
      if ((period != 1 && period != 7 && period != 12) || !rivals(c, opponent) || !earlier_rival_matches(c).empty()) return false;
      o.record.reg = uint16_t(c.match.reg);
      return name_opponent();
    case 162:
    case 163:
    case 164: {  // the second leg of a continental semi-final, by the first one
      if (c.match.round != kSemiFinal || (c.match.state != 1 && c.match.state != 2) || period != 22) return false;
      const Match* today = record_of(c.w, c.match.id);
      const auto first = std::find_if(c.w.matches.begin(), c.w.matches.end(), [&](const Match& m) { return today && m.rules.leg == 0 && legs_of_one_tie(m, *today); });
      if (first == c.w.matches.end()) return false;
      const auto& g = first->goals;
      const bool home = first->home == c.club;
      const int own = home ? g.home + g.et_home : g.away + g.et_away, theirs = home ? g.away + g.et_away : g.home + g.et_home;
      const int outcome = outcome_for(*first, c.club);
      return id == 162 ? outcome == 0 && own <= theirs + 2 : outcome == 1 && (id == 163 ? own + 3 <= theirs : own + 2 >= theirs);
    }
    case 167:
    case 168: {  // a continental final after the league, with the title or without it
      if (c.match.round != kFinal || (c.match.state != 1 && c.match.state != 2) || period != 22 || conf_of(*r) != 1) return false;
      const int key = owner_evaluation(c.w, c.t.finance).key;
      if (key < 1 || key > 3 || !regulation_complete(c.w, c.league)) return false;
      const auto table = reg_table(c.w, c.league);
      if ((!table.empty() && table.front().team == c.club) != (id == 167)) return false;
      o.record.regs[0] = uint16_t(c.match.reg);
      return true;
    }
    default: {  // 175-177: the second league match against a rival, by the first one
      if (period != 1 || r->w308 >> 29 != 2 || !rivals(c, opponent)) return false;
      const auto met = earlier_rival_matches(c);
      const auto before = std::find_if(met.begin(), met.end(), [&](const Match* m) { return plays(*m, opponent); });
      if (before == met.end() || outcome_for(**before, c.club) != (id == 175 ? 1 : id == 176 ? 0 : 2)) return false;
      return name_opponent();
    }
  }
}

// ---- 183-203: other scenes ----

// 0x140F44A00: a competition with three clubs of the best ranking byte, or two and one of the next.
bool strong_competition(const Context& c, int reg) {
  int best = 0, next = 0;
  if (const auto it = c.w.reg_teams.find(reg); it != c.w.reg_teams.end())
    for (uint32_t team : it->second) best += rank_byte(c, team) == 9, next += rank_byte(c, team) == 8;
  return best >= 3 || (best >= 2 && next != 0);
}

bool other_scene(const Context& c, int id, SceneOutcome& o) {
  const World::RegWords* r = c.match.id == 0xFFFF ? nullptr : reg_of(c.w, c.match.reg);
  if (!r) return false;
  const uint32_t opponent = opponent_today(c);
  if (id == 183 || (id >= 189 && id <= 191)) {  // the first match of a continental cup's groups
    if (c.match.round != 0) return false;
    if (id != 183) {
      if (r->w76 != 3 && r->w76 != 9) return false;
      const bool strong = strong_competition(c, c.match.reg);
      return id == 191 ? !strong : strong && (rank_byte(c, c.club) >= 8) == (id == 189);
    }
    if (r->w76 != 5) return false;
    o.record.regs[0] = uint16_t(c.match.reg);
    return true;
  }
  const Team* own = c.w.team_of(c.club);
  if (id == 203) {  // the yearly friendly: the best of the players whose +0x13C bit 26 is set
    uint32_t best = kNone;
    for (uint32_t p : own && c.match.reg == 103 ? own->roster : std::vector<uint32_t>{})
      if ((c.w.players[p].w13c >> 26 & 1) != 0 && (best == kNone || detail::rating_of(c.w, p, c.t.development) > detail::rating_of(c.w, best, c.t.development))) best = p;
    if (best == kNone) return false;
    o.record.player = o.record.players[0] = ref_of(c.w, best);
    return true;
  }
  // 192-195: a continental final, against a club of the same league or of another one
  if (c.match.round != kFinal || (c.match.reg != 4 && c.match.reg != 6 && c.match.reg != 10 && c.match.reg != 16)) return false;
  if ((first_league_regulation(c.w, opponent) == first_league_regulation(c.w, c.club)) != (id == 192)) return false;
  if (id == 192) return true;
  const bool strong = rank_byte(c, c.club) >= 8, strong_opponent = rank_byte(c, opponent) >= 8;
  if (strong != (id != 194) || strong_opponent != (id != 195)) return false;
  o.record.regs[0] = uint16_t(c.match.reg);
  if (id == 194) o.record.teams[0] = opponent;
  if (id == 195) {
    put(o.record.teams, {c.club, opponent});
    const Team* t = c.w.team_of(opponent);
    uint32_t best = kNone;
    for (size_t k = 0; t && k < t->roster.size(); ++k) {
      const uint32_t p = t->roster[k];
      if (starts(*t, k) && c.w.players[p].days_out == 0 && (best == kNone || detail::rating_of(c.w, p, c.t.development) > detail::rating_of(c.w, best, c.t.development))) best = p;
    }
    if (best != kNone) o.record.players[0] = ref_of(c.w, best);
  }
  return true;
}

// 196 UEFA, 197 CONMEBOL, 198 AFC, 199 World: the day the player of the year is shown.
// Not kept: the two lists of players in the news that the test writes (0x144B264D0), which only screens read (S1D-9).
bool player_of_year(const Context& c, int id, SceneOutcome& o) {
  using Kind = World::PlayerOfYear::Kind;
  struct Row { int event; Kind kind; };
  constexpr std::array<Row, 4> kRows{{{28, Kind::Uefa}, {29, Kind::Conmebol}, {30, Kind::Afc}, {27, Kind::World}}};
  const Row& row = kRows[size_t(id - 196)];
  if (!event_today(c, row.event)) return false;
  const uint32_t player = c.w.players_of_year[size_t(row.kind)].published[0].player;
  if (player >= c.w.players.size()) return true;
  o.record.player = o.record.players[0] = ref_of(c.w, player);
  o.record.team = c.w.players[player].team0;
  return true;
}

using SceneTest = bool (*)(const Context&, int id, SceneOutcome&);
struct Group {
  int first, last;
  SceneTest test;
};
constexpr Group kGroups[] = {
    {0, 6, first_conference},   {7, 15, season_objective},      {16, 28, mid_season},         {29, 33, season_end},
    {34, 36, tournament_start}, {37, 40, tournament_end},       {41, 41, league_opening},     {43, 44, league_opening},
    {48, 50, league_first_result}, {51, 57, league_after_three}, {58, 60, rotation},           {71, 71, robbery},
    {85, 87, derby_two_before},
    {88, 89, derby_one_before}, {90, 94, derby_day},            {95, 99, derby_again},        {100, 108, derby_again_after},
    {109, 116, derby_again_day}, {117, 119, title_race},        {149, 153, post_at_risk},     {154, 154, locker_room},      {156, 156, locker_room},
    {162, 164, locker_room},    {167, 168, locker_room},        {175, 177, locker_room},      {183, 183, other_scene},
    {189, 195, other_scene},        {196, 199, player_of_year},     {203, 203, other_scene},
};

}  // namespace

bool scene_ported(int id) {
  return std::any_of(std::begin(kGroups), std::end(kGroups), [&](const Group& g) { return id >= g.first && id <= g.last; });
}

static Context context_of(const World& w, const MlTables& t, const ObjectiveMatch& match) {
  const Team* club = detail::club_job_team(w);
  Context c{{w, t, match, w.date, club ? club->handle : kInvalidTeamHandle, nullptr}};
  c.league = league_of(c);
  c.league_words = reg_of(w, c.league);
  return c;
}

std::array<uint16_t, 3> scene_competitions(const World& w, const MlTables& t, int id, const SceneRecord& r) {
  constexpr uint16_t kNone = 0xFFFF;
  if (r.regs[0] != kNone) return r.regs;
  const ObjectiveMatch no_match{};
  const Context c = context_of(w, t, no_match);
  const uint16_t league = uint16_t(c.league);
  const auto qualify = [&] {  // 0x140F446C0: the continental cup of the club's confederation
    const int group = confederation_group(w, c.league);
    return uint16_t(group == 0 ? 4 : group == 2 ? 16 : 10);
  };
  const auto division_above = [&] {  // 0x141546690, row +0x7C: the other end of the link +0x7E
    const auto it = std::find_if(w.reg_words.begin(), w.reg_words.end(), [&](const auto& e) { return c.league_words && e.second.below == c.league; });
    return it == w.reg_words.end() ? kNone : uint16_t(it->first);
  };
  switch (id) {
    case 7: case 17: case 19: case 152: return {cup_finals(c), league, kNone};
    case 8: return {qualify(), cup_finals(c), league};
    case 9: return {uint16_t(national_cup(w, c.league)), qualify(), league};
    case 10: case 13: return {qualify(), league, kNone};
    case 11: case 15: case 18: case 22: case 26: return {league, kNone, kNone};
    case 12: return {division_above(), league, kNone};
    case 14: case 23: return {uint16_t(country_regulation(w, c.league, 13)), uint16_t(country_regulation(w, c.league, 23)), league};
    case 27: return {uint16_t(promotion_playoff(w, c.league)), kNone, kNone};
    default: return {kNone, kNone, kNone};
  }
}

SceneOutcome scene_test(const World& w, const MlTables& t, const ObjectiveMatch& match, int id) {
  SceneOutcome o;
  if (size_t(id) < w.scenes.size()) o.record = w.scenes[size_t(id)];
  Context c = context_of(w, t, match);
  for (const Group& g : kGroups)
    if (id >= g.first && id <= g.last) o.shown = g.test(c, id, o) && !o.unsupported;
  return o;
}

}  // namespace pes::ml
