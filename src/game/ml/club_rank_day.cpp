#include "ml/club_rank_day.h"

#include <algorithm>
#include <array>
#include <vector>

#include "competition/club_ranking.h"
#include "ml/career_values.h"
#include "ml/regulation_queries.h"
#include "ml/standings_world.h"

namespace pes::ml {
namespace {

constexpr uint32_t kInv = pes::competition::kInvalidTeamHandle;

// 0x1415484B0: the regulations whose places are league positions (code 12 + position).
bool place_is_position(const World::RegWords& r, int reg) {
  return r.type == 1 || r.type == 5 || r.type == 6 || reg == 9 || reg == 41 || reg == 77 || reg == 104;
}

int division_of(const World::RegWords& r) { return int(r.w304 >> 30); }

bool lists_team(const World& w, int reg, uint32_t team) {  // 0x14151D340: the live list of the regulation's parent, or its own
  if (!reg_of(w, reg)) return false;
  const auto l = w.reg_teams.find(regulation_parent_or_self(w, reg));
  return l != w.reg_teams.end() && std::find(l->second.begin(), l->second.end(), team) != l->second.end();
}

int country_regulation(const World& w, int country, int period) {  // the last one in table order, as the user's points take it
  int out = -1;
  for (const auto& [id, n] : w.regs)
    if (const World::RegWords* r = reg_of(w, id); r && area_of(*r) == country && period_of(*r) == period) out = id;
  return out;
}

int position_in(const World& w, int reg, uint32_t team) {  // 0 without a row
  for (const auto& r : standings_table(w, reg)) if (r.team == team) return r.position;
  return 0;
}

struct Entry {  // one table record; the rank is its position + 1
  uint32_t handle = kInv;
  World::ClubRankPoints points;
  int tier = 0;
};

// 0x1413235A0's target rank. `old_rank`: the user's rank before the rebuild.
int user_target_rank(const World& w, uint32_t user, int old_rank, int count) {
  const int league = first_league_regulation(w, user);
  const auto table = league == -1 ? std::vector<pes::competition::StandingsRow>{} : standings_table(w, league);
  int target;
  if (league == -1 || regulation_complete(w, league)) {
    const uint32_t v = user_club_points(w);
    const int by_points = v > 1000 ? 1 - int((v - 1000) / 50) : 201 - int(v / 5);  // 0x14150F5E0
    target = (old_rank + by_points + 1) >> 1;                                      // ceilf(0.5f * the sum)
  } else {
    // 0x1428E52E0: ranks won by the position in the running league.
    static constexpr int kSteps[] = {0, 3, 2, 2, 2, 1, 1, 1, 0, 0, 0, 0, -1, -1, -1, -2, -2, -2, -3, -3, -3, -3, -3, -3, -3, -3, -3, -3, -3, -3, -3};
    int position = 0;
    for (const auto& r : table) if (r.team == user) position = r.position;
    target = old_rank - (position >= 0 && size_t(position) < std::size(kSteps) ? kSteps[position] : 0);
    if (old_rank <= 5 && target < old_rank) target = old_rank;
  }
  return target > count ? count : std::max(target, 1);
}

// 0x1413235A0's move: the user club is taken out, the clubs behind it close up, and it goes in at `target`, where it takes the place and the
// strengths of the club it pushes down. Bonuses stay at their table positions throughout.
void place_user(std::vector<Entry>& t, uint32_t user, int target) {
  const size_t n = t.size();
  World::ClubRankPoints own;
  bool gone = false;
  for (size_t i = 0; i < n; ++i) {
    if (t[i].handle == user) { own = t[i].points; gone = true; }
    if (!gone || i + 1 == n) continue;
    t[i].handle = t[i + 1].handle;
    t[i].tier = t[i + 1].tier;
    t[i].points.base = t[i + 1].points.base;
    t[i].points.current = t[i + 1].points.current;
  }
  t[n - 1] = {};  // also when the user club was not listed
  const size_t at = size_t(target - 1);
  for (size_t i = n - 1; i > at; --i) {
    t[i].handle = t[i - 1].handle;
    t[i].tier = t[i - 1].tier;
    t[i].points.base = t[i - 1].points.base;
    t[i].points.current = t[i - 1].points.current;
  }
  t[at].handle = user;
  t[at].points.bonus = 0;
  if (at + 1 == n) {
    t[at].points.base = own.base;
    t[at].points.current = own.current;
  }
  t[at].tier = club_rank_byte(uint32_t(target));
}

}  // namespace

int club_ranking_points(int period, int code, int division) {
  struct Row { int8_t period, code, division; uint8_t points; };
  static constexpr Row kRows[] = {
      {22, 0, 0, 50},  {22, 1, 0, 40},  {30, 0, 0, 30},  {30, 1, 0, 20},  {1, 13, 1, 40},  {1, 14, 1, 30},  {1, 15, 1, 20},  {7, 13, 1, 20},
      {7, 14, 1, 15},  {7, 15, 1, 10},  {8, 13, 1, 20},  {8, 14, 1, 15},  {8, 15, 1, 10},  {9, 0, 0, 20},   {9, 1, 0, 15},   {9, 2, 0, 10},
      {9, 3, 0, 10},   {9, 4, 0, 10},   {10, 0, 0, 20},  {10, 1, 0, 15},  {10, 2, 0, 10},  {10, 3, 0, 10},  {10, 4, 0, 10},  {11, 13, 0, 40},
      {11, 14, 0, 30}, {11, 15, 0, 20}, {2, 0, 0, 30},   {2, 1, 0, 20},   {1, 13, 2, 30},  {1, 14, 2, 20},  {1, 15, 2, 10}};
  for (const Row& r : kRows)
    if (r.period == period && r.code == code && (period != 1 || r.division == division)) return r.points;
  return 0;
}

std::map<uint32_t, int> season_ranking_points(const World& w) {
  std::map<uint32_t, int> out;
  const auto add = [&](uint32_t team, int points) {
    const auto [it, fresh] = out.emplace(team, points);
    if (!fresh) it->second = std::max(it->second, points);
  };
  for (const auto& [id, n] : w.regs) {
    const World::RegWords* r = reg_of(w, id);
    if (id == -1 || !r || !regulation_complete(w, id)) continue;
    const int period = period_of(*r), division = division_of(*r);
    const auto points = [&](int place) {
      const int code = place_is_position(*r, id) ? place + 12 : place == 1 ? 0 : place == 2 ? 1 : place == 3 || place == 4 ? 4 : kNoPlace;
      return club_ranking_points(period, code, division);
    };
    if (r->type == 3 && r->w76 == -1) {
      const uint32_t teams[] = {knockout_winner(w, id), knockout_loser(w, id, 0x35), knockout_loser(w, id, 0x34, 0), knockout_loser(w, id, 0x34, 1)};
      for (int k = 0; k < 4; ++k)
        if (const int p = points(std::min(k + 1, 3)); teams[k] != kInv && p != 0) add(teams[k], p);
    }
    if (!is_league_type(period)) continue;
    // A half-season championship (periods 7 and 8) decided by a play-off of its country (periods 9 and 10) gives no points itself.
    if ((period == 7 || period == 8) && country_regulation(w, area_of(*r), period + 2) != -1) continue;
    for (const auto& row : standings_table(w, id))
      if (row.position <= 3) add(row.team, points(row.position));
  }
  return out;
}

uint32_t user_club_points(const World& w) {
  const Team* u = w.user_team();
  if (!u) return 0;
  const uint32_t user = u->handle;
  const int league = first_league_regulation(w, user);
  if (league == -1) return 0;
  const World::RegWords& lr = *reg_of(w, league);

  // The league, or both halves of a two-part one (type 5), each replaced by the place in the championship play-off when the club was in it.
  static constexpr std::array<int, 24> kHalf = {0, 450, 425, 400, 375, 350, 325, 300, 275, 250, 225, 200, 175, 150, 125, 100, 75, 75, 75, 75, 75, 75, 75, 0};
  static constexpr std::array<int, 24> kSecond = {0, 200, 200, 200, 100, 100, 100, 100, 100, 100, 50, 50, 50, 50, 50, 50};
  const auto top = [](int p) { return p == 0 ? 0 : p <= 15 ? 950 - 50 * p : 150; };
  int parts[2] = {league, -1}, finals[2] = {-1, -1};
  const bool halves = lr.type == 5;
  if (halves) {
    const int country = area_of(lr);
    for (int k = 0; k < 2; ++k) {
      parts[k] = -1;
      for (const auto& [id, n] : w.regs)  // Competition_Team_GetLeagueRegulation modes 1 and 2: the club's league of period 7 / 8
        if (const World::RegWords* r = reg_of(w, id); r && period_of(*r) == 7 + k && lists_team(w, id, user)) { parts[k] = id; break; }
      finals[k] = country_regulation(w, country, 9 + k);
    }
    if (finals[0] == -1 || finals[1] == -1) finals[0] = finals[1] = -1;
  }
  uint32_t v = 0;
  for (int k = 0; k < 2; ++k) {
    if (parts[k] == -1) continue;
    const int place = finals[k] != -1 && lists_team(w, finals[k], user) ? competition_place_by_code(w, reg_of(w, finals[k])->kind, user) : kNoPlace;
    const size_t p = size_t(std::clamp(position_in(w, parts[k], user), 0, 23));
    if (place == 0) v += 450;
    else if (place == 1) v += 425;
    else if (place >= 2 && place <= 4) v += 400;
    else if (place == 5) v += 325;
    else if (halves) v += uint32_t(kHalf[p]);
    else v += uint32_t(division_of(*reg_of(w, parts[k])) == 2 ? kSecond[p] : top(int(p)));
  }

  // The national cup (0x141542D30: the first cup of period 2 in the league's country).
  int cup = -1;
  if (is_league_type(period_of(lr)))
    for (const auto& [id, n] : w.regs)
      if (const World::RegWords* r = reg_of(w, id); r && period_of(*r) == 2 && area_of(*r) == area_of(lr)) { cup = id; break; }
  if (cup == -1) return 0;
  if (lists_team(w, cup, user)) switch (competition_place_by_code(w, reg_of(w, cup)->kind, user)) {
      case 0: case 1: v += 90; break;
      case 4: v += 50; break;
      case 5: v += 30; break;
      case 6: v += 10; break;
      default: break;
    }

  // 0x142980200 (regulations, competition codes) and 0x14297FF30 (points by place).
  struct Cup { int reg, code; struct { int place, points; } rows[7]; };
  static constexpr Cup kCups[] = {
      {4, 2, {{0, 300}, {1, 90}, {4, 75}, {5, 65}, {6, 50}, {8, 50}}},    {6, 3, {{0, 100}, {1, 100}, {4, 70}, {5, 50}, {6, 30}, {41, 10}, {8, 10}}},
      {10, 5, {{0, 100}, {1, 85}, {4, 75}, {5, 65}, {6, 50}, {8, 50}}},   {13, 6, {{0, 65}, {1, 65}, {4, 45}, {5, 40}, {6, 35}, {8, 35}}},
      {78, 48, {{0, 100}, {1, 85}, {4, 75}, {5, 65}, {6, 50}, {8, 50}}},  {102, 91, {{0, 65}, {1, 65}, {4, 45}, {5, 40}, {6, 35}, {8, 35}}},
      {16, 8, {{0, 65}, {1, 45}, {4, 35}, {5, 20}, {6, 10}, {8, 10}}},    {1, 1, {{0, 100}, {1, 40}}}};
  for (const Cup& c : kCups) {
    if (!lists_team(w, c.reg, user)) continue;
    const int place = competition_place_by_code(w, c.code, user);
    for (const auto& row : c.rows) if (row.points != 0 && row.place == place) v += uint32_t(row.points);
  }
  return v;
}

void rebuild_club_ranking(World& w) {
  const size_t n = w.club_ranking.size();
  if (n == 0 || w.club_rank_points.size() != n) return;
  std::vector<Entry> table(n);
  std::vector<int> tiers(n);
  for (size_t i = 0; i < n; ++i) {
    const auto rb = w.club_rank_byte.find(w.club_ranking[i]);
    tiers[i] = rb == w.club_rank_byte.end() ? 0 : rb->second;
    table[i] = {w.club_ranking[i], w.club_rank_points[i], tiers[i]};
  }
  const Team* u = w.user_team();
  const auto user_at = u ? std::find_if(table.begin(), table.end(), [&](const Entry& e) { return e.handle == u->handle; }) : table.end();
  const int old_rank = user_at == table.end() ? -1 : int(user_at - table.begin()) + 1;

  // 0x141322FB0
  for (Entry& e : table) {
    e.points.bonus = 0;
    if (const Team* tm = w.team_of(e.handle); tm && tm->user) e.points.current = -1;
  }
  for (const auto& [team, points] : season_ranking_points(w)) {
    if (const Team* tm = w.team_of(team); tm && tm->user) continue;
    auto e = std::find_if(table.begin(), table.end(), [&](const Entry& x) { return x.handle == team; });
    if (e == table.end()) e = table.begin();  // the game writes the first record for a club the table does not hold
    e->points.current = int16_t(e->points.base + points);
    e->points.bonus = int16_t(points);
  }
  // 0x141322300: only the club and its strengths move; the bonus and the tier stay at their table positions.
  std::vector<Entry> sorted = table;
  pes::competition::msvc_sort(sorted, [](const Entry& a, const Entry& b) { return a.points.current > b.points.current; });
  for (size_t i = 0; i < n; ++i) {
    sorted[i].points.bonus = table[i].points.bonus;
    sorted[i].tier = tiers[i];
  }
  if (u) place_user(sorted, u->handle, user_target_rank(w, u->handle, old_rank, int(n)));

  w.club_rank_byte.clear();
  for (size_t i = 0; i < n; ++i) {
    w.club_ranking[i] = sorted[i].handle;
    w.club_rank_points[i] = sorted[i].points;
    w.club_rank_byte.emplace(sorted[i].handle, sorted[i].tier);
    if (u && sorted[i].handle == u->handle) {
      w.finance.has_rank = true;
      w.finance.rank_byte = sorted[i].tier;
      w.finance.rank_pos = int32_t(i) + 1;
    }
  }
}

}  // namespace pes::ml
