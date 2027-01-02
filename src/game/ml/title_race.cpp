#include "ml/title_race.h"

#include <algorithm>
#include <cstdlib>
#include <vector>

#include "ml/ml_day.h"
#include "ml/objectives_cycle.h"
#include "ml/objectives_internal.h"
#include "ml/regulation_queries.h"
#include "ml/standings_world.h"

namespace pes::ml {

namespace {

constexpr int kNoReg = 0xFFFF;

bool tournament(int reg) { return reg >= 105 && reg <= 107; }
bool league_or_group(const World::RegWords& r) { return r.type == 1 || r.type == 5; }

// 0x14134D210 for the first outcome: a league of its own or the stage of one, unless a second stage (period 9 or 10) decides it.
bool decides_title(const World& w, int reg) {
  const World::RegWords* r = reg_of(w, reg);
  if (!r || r->type != 1) return false;
  const int period = period_of(*r);
  if ((period == 7 || period == 8) && country_regulation(w, reg, period + 2) != kNoReg) return false;
  const int parent = regulation_parent_or_self(w, reg);
  if (parent == reg) return true;
  const World::RegWords* p = reg_of(w, parent);
  return !p || p->type == 5 || p->type == 0;
}

// The same for the fifth outcome: how many a group of a cup sends on; 0: it is no such group.
int places_through(const World& w, int reg) {
  const World::RegWords* r = reg_of(w, reg);
  const World::RegWords* whole = r ? reg_of(w, regulation_parent_or_self(w, reg)) : nullptr;
  return whole && whole != r && r->type == 1 && whole->type == 2 ? int(r->places_through()) : 0;
}

struct Row {
  uint32_t team = 0xFFFFFFFFu;
  int points = 0, left = 0;
  int most() const { return points + 3 * left; }
};

struct Table {
  int criteria = 0;  // regulation +0x2F8: 0 goal difference first, 2 and 3 the matches between the clubs
  std::vector<Row> rows;  // best first
  std::vector<const Match*> matches;

  static bool played(const Match& m) { return m.played || m.recorded; }
  static bool between(const Match& m, uint32_t a, uint32_t b) { return (m.home == a && m.away == b) || (m.home == b && m.away == a); }

  bool meet_again(uint32_t a, uint32_t b) const {  // 0x14134D3D0
    return std::any_of(matches.begin(), matches.end(), [&](const Match* m) { return !played(*m) && between(*m, a, b); });
  }
  int meetings_left(uint32_t a, uint32_t b) const {
    return int(std::count_if(matches.begin(), matches.end(), [&](const Match* m) { return !played(*m) && between(*m, a, b); }));
  }
  struct Meetings { int points = 0, goals = 0, away_goals = 0; };
  Meetings meetings(uint32_t a, uint32_t b) const {  // 0x14134D690, 0x14134D4B0 and 0x14134D0A0, seen from `a`
    Meetings r;
    for (const Match* m : matches) {
      if (!played(*m) || !between(*m, a, b)) continue;
      const auto& g = m->goals;
      const int home = g.home + g.et_home, away = g.away + g.et_away, sign = m->home == a ? 1 : -1;
      const int result = (home + g.pen_home) - (away + g.pen_away);
      r.points += result == 0 ? 1 : sign * (result > 0 ? 3 : -3);  // a draw counts for `a` only, as in the game
      r.goals += sign * (home - away);
      r.away_goals -= sign * away;
    }
    return r;
  }

  // 0x14134C230: level on points, `a` is certain to stay ahead of `b`.
  bool ahead_when_level(uint32_t a, uint32_t b) const {
    const int left = meetings_left(a, b);
    const Meetings m = meetings(a, b);
    if (criteria == 2 || criteria == 3) {
      if (left != 0) return m.points - 3 * left > 0;
      return m.points > 0 || (m.points == 0 && criteria == 2 && m.goals > 0);
    }
    if (criteria != 0 || left != 0) return false;
    return m.goals > 0 || (m.goals == 0 && m.away_goals >= 1);
  }
  // The same function asked the other way: level on points, `a` is certain to stay behind `b`.
  bool behind_when_level(uint32_t a, uint32_t b) const {
    if (criteria == 0) return true;
    if (criteria != 2 && criteria != 3) return false;
    const int left = meetings_left(a, b);
    const Meetings m = meetings(a, b);
    if (left != 0) return m.points + 3 * left < 0;
    return m.points < 0 || (m.points == 0 && criteria == 2 && m.goals < 0);
  }

  bool won_by(const Row& own) const {  // 0x14134C900
    return std::all_of(rows.begin(), rows.end(), [&](const Row& r) {
      return r.team == own.team || own.points > r.most() || (own.points == r.most() && ahead_when_level(own.team, r.team));
    });
  }
  // 0x14134C4D0: no two others can both keep him out. As in the original, which looks at pairs only, and where the points of the first of two who still meet
  // are added to the second's matches left.
  bool through(const Row& own, int places) const {
    const auto passes = [&](int most, const Row& r) { return most > own.points || (most == own.points && !ahead_when_level(own.team, r.team)); };
    for (size_t i = 0; i < rows.size(); ++i)
      for (size_t k = i + 1; k < rows.size(); ++k) {
        const Row &a = rows[i], &b = rows[k];
        if (a.team == own.team || b.team == own.team) continue;
        if (!meet_again(a.team, b.team)) {
          if (passes(a.most(), a) + passes(b.most(), b) >= places) return false;
        } else if (passes(a.most(), a) + passes(b.most() - 3, b) >= places || passes(a.points + 3 * b.left - 3, a) + passes(b.most(), b) >= places) return false;
      }
    return true;
  }
  bool lost_by(const Row& own) const {  // 0x14134CA90
    const auto out_of_reach = [&](const Row& r) { return own.most() < r.points || (own.most() == r.points && behind_when_level(own.team, r.team)); };
    const auto first = std::find_if(rows.begin(), rows.end(), [&](const Row& r) { return r.team != own.team; });
    if (first == rows.end()) return false;
    const int top = first->points;
    for (const Row& leader : rows) {
      if (leader.team == own.team) continue;
      if (top > leader.points) break;
      // The rivals close to the leader who still meet him: one of the two takes points there.
      std::vector<const Row*> chasers;
      for (const Row& r : rows) {
        if (r.team == leader.team || r.team == own.team) continue;
        if (std::abs(top - r.points) > 3) break;
        if (meet_again(leader.team, r.team)) chasers.push_back(&r);
      }
      if (chasers.empty()) {
        if (out_of_reach(leader)) return true;
        continue;
      }
      for (const Row* r : chasers) {
        if (leader.points > r->points + 3) continue;
        if ((leader.points == r->points + 3 && out_of_reach(leader)) || out_of_reach(*r)) return true;
      }
    }
    return false;
  }
};

int phase_two_matches(const World& w, int reg) {  // the matches a club of the upper half plays after the first phase
  const World::RegWords* r = reg_of(w, country_regulation(w, reg, 13));
  if (!r) return -1;
  const int clubs = int(r->places());
  return int(r->legs()) * (clubs + (clubs & 1) - 1);
}

Table table_of(const World& w, int reg) {  // 0x14134E000 and 0x14134D9C0
  Table t;
  const World::RegWords& r = *reg_of(w, reg);
  t.criteria = int(r.w2f8);
  for (const Match& m : w.matches)
    if (m.reg == reg) t.matches.push_back(&m);
  const bool first_phase = period_of(r) == 12, halved = first_phase && area_of(r) == 8;
  for (const auto& s : reg_table(w, reg)) {
    const Team* team = w.team_of(s.team);
    const auto* slot = team ? competition_slot(*team, reg) : nullptr;
    if (!slot) continue;
    Row row{s.team, slot->points,
            int(std::count_if(t.matches.begin(), t.matches.end(), [&](const Match* m) { return !Table::played(*m) && (m->home == s.team || m->away == s.team); }))};
    if (halved) row.points >>= 1, row.left >>= 1;
    if (first_phase) row.left += std::max(phase_two_matches(w, reg), 0);
    t.rows.push_back(row);
  }
  return t;
}

// The first half of the league's rounds is over (0x14134E6C0); a first phase counts the matches of the second.
bool half_way(const World& w, int reg) {
  const World::RegWords& r = *reg_of(w, reg);
  const int rounds = filed_rounds(w, reg);
  int all = rounds;
  if (period_of(r) == 12) {
    const int second = phase_two_matches(w, reg);
    if (second < 0) return false;
    all = rounds * (area_of(r) == 8 ? 2 : 1) + second;
  }
  if (all == 0) return false;
  const int half = (all + 1) / 2 - 1;
  return half >= rounds || std::none_of(w.matches.begin(), w.matches.end(), [&](const Match& m) { return m.reg == reg && m.round == half && !Table::played(m); });
}

void decide(const World& w, TitleRace& race) {
  const World::RegWords* r = reg_of(w, race.reg);
  if (!r || race.state != TitleRace::Open || !decides_title(w, race.reg)) return;
  const int period = period_of(*r);
  if (period == 14 || period == 15 || (period != 13 && !half_way(w, race.reg))) return;
  if (period != 12 && regulation_complete(w, race.reg)) {
    const auto table = reg_table(w, race.reg);
    race.state = !table.empty() && table.front().team == race.club ? TitleRace::Won : TitleRace::Lost;
    return;
  }
  const Table t = table_of(w, race.reg);
  const auto own = std::find_if(t.rows.begin(), t.rows.end(), [&](const Row& x) { return x.team == race.club; });
  if (own == t.rows.end()) return;
  if (t.lost_by(*own)) race.state = TitleRace::Lost;
  else if (t.won_by(*own)) race.state = TitleRace::Won;
}

void decide_group(const World& w, TitleRace& race) {
  const int places = places_through(w, race.reg);
  if (places == 0 || race.state != TitleRace::Open || !half_way(w, race.reg)) return;
  if (regulation_complete(w, race.reg)) {
    const auto table = reg_table(w, race.reg);
    const auto own = std::find_if(table.begin(), table.end(), [&](const auto& s) { return s.team == race.club; });
    race.state = own != table.end() && own - table.begin() < places ? TitleRace::Won : TitleRace::Lost;
    return;
  }
  const Table t = table_of(w, race.reg);
  const auto own = std::find_if(t.rows.begin(), t.rows.end(), [&](const Row& x) { return x.team == race.club; });
  if (own != t.rows.end() && t.through(*own, places)) race.state = TitleRace::Won;
}

const TitleRace* race_of(const std::vector<TitleRace>& l, int reg) {
  const auto it = std::find_if(l.begin(), l.end(), [&](const TitleRace& r) { return r.reg == reg; });
  return it == l.end() ? nullptr : &*it;
}

}  // namespace

const TitleRace* group_race_of(const World& w, int reg) { return race_of(w.group_races, reg); }
const TitleRace* title_race_of(const World& w, int reg) {
  return race_of(w.title_races, reg);
}

// The original also opens records for the groups of his national team; they belong to cups whose places nothing reads.
void title_races_open(World& w) {
  const Team* club = w.user_team();
  if (!club || !objective_match_today(w).present) return;
  std::erase_if(w.title_races, [&](const TitleRace& r) { return r.club != club->handle; });
  std::erase_if(w.group_races, [&](const TitleRace& r) { return r.club != club->handle; });
  for (const auto& [reg, row] : w.regs) {
    const World::RegWords* r = reg_of(w, reg);
    if (!r || tournament(reg) || title_race_of(w, reg)) continue;
    if (places_through(w, reg) != 0) {
      if (const auto l = w.reg_teams.find(reg); l != w.reg_teams.end() && !group_race_of(w, reg) && std::find(l->second.begin(), l->second.end(), club->handle) != l->second.end())
        w.group_races.push_back({reg, club->handle});
      continue;
    }
    const int period = period_of(*r);
    const bool second_phase = period >= 13 && period <= 15;
    if (!second_phase && !decides_title(w, reg)) continue;
    const auto teams = w.reg_teams.find(reg);
    if (teams == w.reg_teams.end() || std::find(teams->second.begin(), teams->second.end(), club->handle) == teams->second.end()) continue;
    TitleRace race{reg, club->handle};
    if (period == 13)  // the state starts anew, the one before it stays
      for (const TitleRace& x : w.title_races)
        if (const World::RegWords* p = reg_of(w, x.reg); p && period_of(*p) == 12) race.previous = x.previous;
    w.title_races.push_back(race);
  }
}

void title_races_after_match(World& w) {
  const ObjectiveMatch m = objective_match_today(w);
  const World::RegWords* r = m.present ? reg_of(w, m.reg) : nullptr;
  if (!r || tournament(m.reg) || !league_or_group(*r)) return;
  for (TitleRace& race : w.title_races) race.previous = race.state;
  for (TitleRace& race : w.group_races) {
    race.previous = race.state;
    if (race.reg == m.reg) decide_group(w, race);
  }
  for (TitleRace& race : w.title_races)
    if (race.reg == m.reg || race.reg == regulation_parent_or_self(w, m.reg)) decide(w, race);
}

}  // namespace pes::ml
