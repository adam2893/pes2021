#include "ml/competition_view.h"

#include <algorithm>
#include <array>
#include <functional>
#include <iterator>
#include <utility>

#include "ml/awards.h"
#include "ml/career_view.h"
#include "ml/competition_mode.h"
#include "ml/regulation_queries.h"
#include "ml/standings_world.h"
#include "scout/day_calendar.h"

namespace pes::ml::view {
namespace {

using Words = World::RegWords;
constexpr int kInternational = 1, kSpecialMatches = 26, kNations = 25;
// The orders of the original's lists (0x1427D5760, 0x1427D5810, 0x1427D5840): categories, confederations, kinds of competition.
constexpr std::array kCategories{1, 26, 8, 12, 2, 3, 5, 7, 14, 11, 6, 9, 15, 4, 13, 10, 27, 22, 20, 17, 16, 18, 19, 23, 21, 28, 24, 25};
constexpr std::array kConfederations{7, 1, 6, 3, 5, 2, 0, 4, 8};
constexpr std::array kPeriods{35, 18, 19, 20, 21, 22, 24, 25, 26, 27, 28, 29, 30, 31, 32, 36, 33, 34, 1, 5, 4, 6, 7, 8, 9, 10, 11,
                              12, 13, 14, 15, 2, 3, 16, 17, 23, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 52, 53};

template <class Order>
int compare(const Order& order, int a, int b) {   // below 0: a stands first; 0: the order knows neither, or they are the same
  if (a == b) return 0;
  for (const int x : order) if (x == a || x == b) return x == a ? -1 : 1;
  return 0;
}

// 0x140EADAE0.
bool stands_before(const World& w, int a, int b) {
  const Words &x = *reg_of(w, a), &y = *reg_of(w, b);
  const auto last = [](const Words& r) { return period_of(r) >= 49 && period_of(r) <= 52; };
  if (last(x) != last(y)) return last(y);
  if (const int c = compare(kCategories, area_of(x), area_of(y))) return c < 0;
  if (const int c = compare(kConfederations, conf_of(x), conf_of(y))) return c < 0;
  if (const int c = compare(kPeriods, period_of(x), period_of(y))) return c < 0;
  for (const Words* r = &x; r && r->below >= 0;) {   // a part that another one follows
    if (r->below == b) return true;
    if (r->below == a) return false;
    r = reg_of(w, r->below);
  }
  return false;
}

std::vector<int> parts_of(const World& w, int code) {   // a competition's regulations, in the order of the table
  std::vector<int> out;
  for (const auto& [id, _] : w.regs) if (const Words* r = reg_of(w, id); r && r->kind == code) out.push_back(id);
  return out;
}

// Whether the teams of a regulation are known and its fixtures made: +0x304 bit 8, without which the original files none (0x1413AC1B7). The world
// keeps that bit as the season's start left it, so a stage that is filled during the season is told by its fixtures.
bool entered(const World& w, int id) {
  if (const Words* r = reg_of(w, id); !r || r->may_enter()) return r;
  return std::any_of(w.matches.begin(), w.matches.end(), [&](const Match& m) { return m.reg == id || regulation_parent_or_self(w, m.reg) == id; });
}

template <class Test>
int first_of(const World& w, const std::vector<int>& regs, Test test) {
  for (const int id : regs) if (test(*reg_of(w, id))) return id;
  return -1;
}
int first_of_type(const World& w, const std::vector<int>& regs, int type) { return first_of(w, regs, [&](const Words& r) { return r.type == type; }); }

// The part that a whole competition is sorted by (0x1415177E0).
int leading_part(const World& w, int code) {
  const auto regs = parts_of(w, code);
  const auto first_entered = [&](int type, bool whole) {
    const auto it = std::find_if(regs.begin(), regs.end(), [&](int id) { const Words& r = *reg_of(w, id); return r.type == type && (!whole || r.w76 < 0) && entered(w, id); });
    return it == regs.end() ? -1 : *it;
  };
  int at = first_entered(3, true);
  if (at < 0) at = first_entered(2, false);
  for (const int type : {5, 6, 1}) if (at < 0) at = first_of_type(w, regs, type);
  return at < 0 ? regs.front() : at;
}

bool by_parts(int category) { return category > 1 && category < 29 && category != kNations && category != kSpecialMatches; }   // 0x1414CF160

// Whether one of the matches after the season is listed yet (0x1415789C0): the farewell match from the calendar's event 18 on, the one against the World
// Selection for the club that has won the Club International Cup.
bool special_match_shown(const World& w, int reg) {
  constexpr int kFarewell = 103, kWorldSelection = 108, kOfOtherModes = 58, kWorldCup = 1, kPlayersKnown = 18;
  std::vector<std::string> issues;
  if (reg == kFarewell) return pes::scout::DayCalendar(w, false, issues).started(kPlayersKnown, w.date);
  if (reg == kWorldSelection) return w.user_team() && knockout_winner(w, kWorldCup) == w.manager_club;
  return reg != kOfOtherModes;
}

// The competitions of the national teams (0x1415789C0): those with a match between two known sides, a nation at home, from 5 August to the next one, in the
// order of the calendar; a stage that leads to another of them is left out.
std::vector<int> national_competitions(const World& w) {
  constexpr int kOfOtherModes = 56;
  const auto [year, month, day] = view::day_of(w.date);
  const int from = year - (std::pair(month, day) < std::pair(8, 5));
  const auto key = [](const view::Day& d) { return std::tuple(d.year, d.month, d.day); };
  const auto nation = [&](uint32_t team) { const auto t = std::find_if(w.teams.begin(), w.teams.end(), [&](const Team& x) { return x.handle == team; }); return t != w.teams.end() && t->national; };
  std::vector<int> all, out;
  for (const auto& day_list : matches_by_day(w))
    for (const Match* m : day_list) {
      const auto on = key(view::day_of(m->date));
      if (on < std::tuple(from, 8, 5) || on > std::tuple(from + 1, 8, 5) || m->home == kNoTeam || m->away == kNoTeam || !nation(m->home)) continue;
      const int id = regulation_parent_or_self(w, m->reg);
      if (id != kOfOtherModes && reg_of(w, id) && std::find(all.begin(), all.end(), id) == all.end()) all.push_back(id);
    }
  std::copy_if(all.begin(), all.end(), std::back_inserter(out), [&](int id) { const int next = reg_of(w, id)->next; return next < 0 || std::find(all.begin(), all.end(), next) == all.end(); });
  return out;
}

// The regulations of a category that its pages show (0x1415789C0, 0x1414CFB20).
std::vector<int> shown_of(const World& w, int category) {
  if (category == kNations) return national_competitions(w);
  std::vector<int> out;
  for (const auto& [id, _] : w.regs) if (const Words* r = reg_of(w, id); r && area_of(*r) == category && period_of(*r) != 34 && (category != kSpecialMatches || special_match_shown(w, id))) out.push_back(id);
  return out;
}

bool preliminary(const Words& r) { return is_preliminary_type(period_of(r)); }
bool friendly_cup(const Words& r) { return period_of(r) == 33 || period_of(r) == 36; }   // 0x1414CFDA0, 0x1414CFF20

bool all_have_players(const World& w, int reg) {
  const auto list = w.reg_teams.find(reg);
  if (list == w.reg_teams.end()) return true;
  return std::all_of(list->second.begin(), list->second.end(), [&](uint32_t team) { return !team_view(w, team).squad.empty(); });
}

// Whether a competition's group stage can be looked at (0x14151BE10).
bool groups_entered(const World& w, const std::vector<int>& regs) {
  for (const int id : regs) {
    const Words& r = *reg_of(w, id);
    if (r.type != 2) continue;
    const bool follows = std::any_of(w.reg_words.begin(), w.reg_words.end(), [&](const auto& o) { return o.second.next == id; });
    const Words* next = r.next < 0 ? nullptr : reg_of(w, r.next);
    if (follows || r.next < 0 || (next && next->type == 3)) return entered(w, id);
  }
  return false;
}

// Whether the clubs of its knockout rounds are known (0x14151C5E0): its group stage is over, or it has neither that nor a league.
bool knockout_known(const World& w, const std::vector<int>& regs) {
  for (const int id : regs) {
    const Words& r = *reg_of(w, id);
    if (const Words* next = r.next < 0 ? nullptr : reg_of(w, r.next); r.type == 2 && next && next->type == 3) return regulation_complete(w, id);
  }
  return first_of(w, regs, [](const Words& r) { return (r.type == 1 && r.w76 < 0) || r.type == 5; }) < 0;
}

// The stage that is being played, the last one when all are over (0x14150C3C0). Of the split rounds of a league the one with the manager's club comes first:
// it changes places with the first of them.
int current_part(const World& w, int code) {
  std::vector<int> regs = competition_regulations(w, code);
  const auto split = [&](int id) { const int p = period_of(*reg_of(w, id)); return p >= 13 && p <= 15; };
  const auto own = [&](int id) { const auto l = w.reg_teams.find(id); return split(id) && l != w.reg_teams.end() && std::find(l->second.begin(), l->second.end(), w.manager_club) != l->second.end(); };
  const auto first = std::find_if(regs.begin(), regs.end(), split), mine = std::find_if(regs.begin(), regs.end(), own);
  if (mine != regs.end()) std::iter_swap(first, mine);
  for (const int id : regs) if (!regulation_complete(w, id)) return id;
  return regs.empty() ? -1 : regs.back();
}

bool fixtures_available(const World& w, const MlTables& t, int code, const std::vector<int>& regs, int part) {
  if (code != 2 && code != 3) return part >= 0 && entered(w, part);
  std::vector<std::string> issues;
  if (pes::scout::DayCalendar(w, false, issues).started(code == 2 ? 34 : 35, w.date)) return true;   // the draw of the knockout rounds
  return !icc_eligible(w, t.competitions, w.manager_club) && knockout_known(w, regs);
}

// What the original's table for a competition calls a page of it; else `usual`.
uint32_t title_of(const MlTables& t, int reg, uint32_t usual) {
  const auto* row = t.competitions.kickoff.find(reg);
  return row && row->title != 0xFFFFFFFFu ? row->title : usual;
}
bool no_awards(const MlTables& t, int reg) { const auto* row = t.competitions.kickoff.find(reg); return row && !row->awards; }   // 0x1414CFB90
bool awards_made(const World& w, int reg) {
  const auto a = w.awards.find(reg);
  return a != w.awards.end() && !a->second.empty() && regulation_complete(w, reg);   // those of an earlier season do not count
}

constexpr uint32_t kWinLoss = 0x1A0009, kGroupStage = 0x3A20011, kFixtures = 0x1A022F, kKnockout = 0x3A20014, kRankings = 0x1A0005, kGoals = 0x1A00D6, kAssists = 0x1A00D7,
                   kTitles = 0x1A00E9, kTeamOfSeason = 0x2810061, kTeamOfTournament = 0x2810062, kRegulations = 0x2BC01F5, kPlayers = 0x1A02A1;   // texts of the game

}  // namespace

std::vector<int> competition_categories(const World& w) {
  std::vector<int> out;
  for (const int c : kCategories) if (!shown_of(w, c).empty()) out.push_back(c);   // 0x140EAD9F0, 0x140ACCCE0
  return out;
}

CategoryName category_name(int category) {   // 0x1415787C0, 0x1414CDBE0
  switch (category) {
    case kInternational: return {0x190266, 0};
    case 22: return {0x66006B, 0};
    case 23: return {0x660105, 0};
    case 24: return {0x660106, 0};
    case kNations: return {0x190267, 0};
    case kSpecialMatches: return {0x1A02A2, 0};
    default: break;
  }
  static constexpr std::pair<int, int> countries[] = {{2, 204}, {4, 236}, {5, 215}, {6, 228}, {3, 208}, {7, 224}, {8, 197}, {9, 230}, {10, 238}, {27, 190}, {15, 232},
                                                      {14, 226}, {12, 203}, {11, 227}, {13, 237}, {16, 146}, {17, 144}, {18, 147}, {20, 124}, {19, 148}, {21, 7}, {28, 36}};
  for (const auto& [c, country] : countries) if (c == category) return {0, country};
  return {};
}

void sort_competitions(const World& w, std::vector<ListedCompetition>& list) {
  const auto sorted_by = [&](const ListedCompetition& c) { return c.whole ? leading_part(w, reg_of(w, c.competition)->kind) : c.competition; };
  std::stable_sort(list.begin(), list.end(), [&](const auto& a, const auto& b) { return stands_before(w, sorted_by(a), sorted_by(b)); });
}

std::vector<ListedCompetition> counted_in(const World& w, int regulation) {
  const Words* r = reg_of(w, regulation);
  if (!r) return {};
  constexpr int kPlayOff = 23, kSplitLeague = 11;
  const int period = period_of(*r);
  if (!is_league_type(period) && period != kPlayOff) return {{parts_of(w, r->kind).front(), true}};
  std::vector<ListedCompetition> out{{regulation, false}};
  int league = -1;
  if (period >= 12 && period <= 15) {   // 0x1414CDA80, 0x1414CECD0
    for (const auto& [id, _] : w.regs) if (const Words* o = reg_of(w, id); o && league < 0 && area_of(*o) == area_of(*r) && period_of(*o) == kSplitLeague) league = id;
  } else if (period == 7 || period == 8) {   // 0x141547670
    league = r->w76;
  }
  if (league >= 0) out.insert(out.begin(), {league, false});
  return out;
}

namespace {
std::vector<ListedCompetition> listed(const World& w, const std::vector<int>& regulations) {   // a country's one by one, else each whole competition once
  std::vector<ListedCompetition> out;
  std::vector<int> codes;
  for (const int id : regulations) {
    if (by_parts(area_of(*reg_of(w, id)))) { out.push_back({id, false}); continue; }
    const int code = reg_of(w, id)->kind;
    if (std::find(codes.begin(), codes.end(), code) != codes.end()) continue;
    codes.push_back(code);
    out.push_back({parts_of(w, code).front(), true});
  }
  return out;
}
}  // namespace

std::vector<ListedCompetition> category_preview(const World& w, int category) {   // 0x140ACD560
  std::vector<int> regs = shown_of(w, category);
  std::erase_if(regs, [](int id) { return id == 149 || id == 150 || id == 157 || id == 158; });   // Competition_ML_IsExcludedRegulationId
  return listed(w, regs);
}

std::vector<ListedCompetition> competitions_of(const World& w, int category) {   // the builder 0x140C6A540
  std::vector<ListedCompetition> out = category_preview(w, category);
  sort_competitions(w, out);
  return out;
}

std::vector<ListedCompetition> own_competitions(const World& w) {   // the same builder in its mode 2
  if (w.mode.kind == World::Mode::Kind::cup || own_rules(w.mode)) return listed(w, {entrants_regulation(w.mode)});   // the one that is played, also when it is over
  std::vector<int> regs;
  const Team* club = w.user_team();
  if (!club) return {};
  for (const auto& [id, _] : w.regs)
    if (const Words* r = reg_of(w, id); r && r->type != 4 && r->w230 <= 1 && period_of(*r) != 6 && plays_in(w, *club, id)) regs.push_back(id);
  std::vector<ListedCompetition> out = listed(w, regs);
  sort_competitions(w, out);
  return out;
}

int game_competition(const World& w) {
  return w.mode.kind == World::Mode::Kind::cup || own_rules(w.mode) ? own_competitions(w).front().competition : first_league_regulation(w, w.manager_club);
}

std::vector<uint32_t> competition_teams(const World& w, const ListedCompetition& c) {   // 0x140B08E20
  std::vector<uint32_t> out;
  const Words* words = reg_of(w, c.competition);
  if (!words) return out;
  const int code = words->kind;
  for (const int id : c.whole ? parts_of(w, code) : std::vector<int>{c.competition}) {
    const auto list = w.reg_teams.find(id);
    if (list == w.reg_teams.end()) continue;
    const bool known = entered(w, id);
    for (size_t i = 0; i < list->second.size(); ++i) {
      const uint32_t team = list->second[i];
      if (std::find(out.begin(), out.end(), team) != out.end()) continue;
      // Before the clubs of these two are known the original leaves out who only holds a place for them.
      const auto t = std::find_if(w.teams.begin(), w.teams.end(), [&](const Team& x) { return x.handle == team; });
      if (!known && ((code == 5 && t != w.teams.end() && t->kind == 0x49) || (code == 7 && i != 0))) continue;
      out.push_back(team);
    }
  }
  return out;
}

LeagueInfo league_info(const World& w, int league) {   // 0x140C6CCB0
  constexpr int kInternational = 1, kEveryContinent = 7, kPeriodOfSuperCups = 3;
  LeagueInfo out;
  const Words* own = reg_of(w, league);
  if (!own) return out;
  std::vector<int> codes;
  for (const auto& [id, _] : w.regs) {
    const Words* r = reg_of(w, id);
    if (!r) continue;
    const bool there = r->area() == own->area() ? is_cup_period(r->period()) || r->period() == kPeriodOfSuperCups
                                                : r->area() == kInternational && (r->conf() == kEveryContinent || r->conf() == own->conf());
    if (!there || codes.size() == kLeagueCups || std::find(codes.begin(), codes.end(), r->kind) != codes.end()) continue;
    codes.push_back(r->kind);
    out.cups.push_back(id);
  }
  const auto above = std::find_if(w.regs.begin(), w.regs.end(), [&](const auto& x) { const Words* r = reg_of(w, x.first); return r && r->below == league; });
  if (above != w.regs.end()) out.upper = above->first, out.lower = league;
  else if (reg_of(w, own->below)) out.upper = league, out.lower = own->below;
  return out;
}

std::vector<int> leagues_to_join(const World& w, uint32_t club) {
  constexpr int kAllParts = -1, kShownFirst = 33;   // a competition's number that goes before the others
  const Team* c = w.team_of(club);
  if (!c) return {};
  int part = kAllParts;
  switch (c->kind) {   // the clubs without a league by the part of the world
    case 69: part = 1; break;
    case 30: case 70: part = 2; break;
    case 26: case 27: case 73: part = 5; break;
    case 75: break;
    default: return {};
  }
  std::vector<ListedCompetition> found;
  std::vector<int> areas;
  for (const auto& [id, _] : w.regs) {   // 0x141544F50: a country's first league stands for it
    const Words* r = reg_of(w, id);
    if (!r || !is_league_type(r->period()) || r->area() == 0 || std::find(areas.begin(), areas.end(), r->area()) != areas.end()) continue;
    areas.push_back(r->area());
    const int league = leading_part(w, r->kind);
    if (part == kAllParts || reg_of(w, league)->conf() == part) found.push_back({league, true});
  }
  sort_competitions(w, found);
  std::stable_partition(found.begin(), found.end(), [&](const ListedCompetition& l) { return reg_of(w, l.competition)->kind == kShownFirst; });
  std::vector<int> out;
  for (const ListedCompetition& l : found) out.push_back(l.competition);
  return out;
}

int ranking_of(const World& w, const ListedCompetition& c) {
  const Words* words = reg_of(w, c.competition);
  if (!words) return -1;
  const auto ranked = [](int type) { return type == 1 || type == 2 || type == 5 || type == 6; };
  if (!c.whole) return !ranked(words->type) || (words->type == 2 && preliminary(*words)) ? -1 : c.competition;   // 0x141509190
  const auto regs = parts_of(w, words->kind);
  const auto last = std::find_if(regs.rbegin(), regs.rend(), [&](int id) { return ranked(reg_of(w, id)->type); });
  return last == regs.rend() ? -1 : *last;
}

int scored_in(const World& w, const ListedCompetition& c) {
  const Words* words = reg_of(w, c.competition);
  return c.whole && words ? current_part(w, words->kind) : c.competition;
}

int awarded_in(const World& w, const MlTables& t, const ListedCompetition& c) {   // 0x140B11A10: the first part that gives any
  const Words* words = reg_of(w, c.competition);
  if (!words) return -1;
  for (const int id : c.whole ? parts_of(w, words->kind) : std::vector<int>{c.competition}) if (!no_awards(t, id) && w.awards.count(id)) return id;
  return -1;
}

// 0x14151F5F0 for a whole competition, 0x141520040 for one part of it: which entries there are, then which of them can be taken.
std::vector<CompetitionEntry> competition_entries(const World& w, const MlTables& t, const ListedCompetition& c) {
  std::vector<CompetitionEntry> out;
  const Words* words = reg_of(w, c.competition);
  if (!words) return out;
  const int code = words->kind;
  const auto regs = parts_of(w, code);
  const auto the_part = [&](int stage, auto test) { return c.whole ? competition_stage(w, code, stage) : test(*words) ? c.competition : -1; };
  const auto add = [&](CompetitionPage page, uint32_t text, bool available) { out.push_back({page, text, available}); };

  const int cup = c.whole ? first_of(w, regs, friendly_cup) : friendly_cup(*words) ? c.competition : -1;
  const int first = the_part(0, preliminary), groups = the_part(2, [](const Words& r) { return r.type == 2 && !preliminary(r); });
  int knockout = the_part(3, [](const Words& r) { return r.type == 3; });
  if (knockout < 0 && c.whole) knockout = competition_stage(w, code, 4);

  const auto win_loss = [&] {
    if (first >= 0 && reg_of(w, first)->type != 3) add(CompetitionPage::win_loss, title_of(t, first, kWinLoss), entered(w, first));
  };
  if (cup >= 0) add(CompetitionPage::players, kPlayers, entered(w, cup) && all_have_players(w, cup));
  if (c.whole) win_loss();
  if (groups >= 0) add(CompetitionPage::group_stage, title_of(t, groups, kGroupStage), groups_entered(w, regs));
  if (knockout >= 0) {
    const bool follows = std::any_of(w.reg_words.begin(), w.reg_words.end(), [&](const auto& o) { return o.second.next == knockout; });
    const int part = !c.whole ? knockout : knockout_known(w, regs) ? current_part(w, code) : -1;
    add(CompetitionPage::fixtures, title_of(t, knockout, follows ? kKnockout : kFixtures), fixtures_available(w, t, code, regs, part));
  }
  if (!c.whole) win_loss();
  const int table = ranking_of(w, c);
  if (c.whole ? competition_stage(w, code, 1) >= 0 : words->type == 1 || words->type == 2 || words->type == 5 || words->type == 6)
    add(CompetitionPage::rankings, kRankings, table >= 0 && !table_view(w, table).rows.empty());

  // The tables of single players. shortcut: one kind of competition that the original leaves out here has not been read (register UI-P15).
  const auto without = [](const Words& r) { return preliminary(r) || period_of(r) == 3 || friendly_cup(r); };
  if (c.whole ? regs.size() != 1 || !without(*words) : !without(*words) && period_of(*words) != 23) {
    const int part = scored_in(w, c);
    add(CompetitionPage::goals, kGoals, !scorer_table(w, part, false).empty());
    add(CompetitionPage::assists, kAssists, !scorer_table(w, part, true).empty());
  }
  const std::vector<int> judged = c.whole ? regs : std::vector<int>{c.competition};
  const bool a_cup = w.mode.kind == World::Mode::Kind::cup;   // the mode Cup shows neither entry (seen in two cups, 2 January 2027)
  if (!a_cup && !std::all_of(judged.begin(), judged.end(), [&](int id) { return no_awards(t, id); })) {
    const bool made = std::all_of(judged.begin(), judged.end(), [&](int id) { return no_awards(t, id) || awards_made(w, id); });
    const bool tournament = c.whole ? first_of_type(w, regs, 3) >= 0 : words->type == 3;
    add(CompetitionPage::titles, kTitles, made);
    add(CompetitionPage::team, tournament ? kTeamOfTournament : kTeamOfSeason, made);
  }
  add(CompetitionPage::regulations, kRegulations, true);
  return out;
}

}  // namespace pes::ml::view
