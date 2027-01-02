#include "ml/coaches.h"

#include <algorithm>
#include <iterator>
#include <numeric>
#include <utility>

#include "ml/calendar.h"
#include "ml/career_formations.h"
#include "ml/date.h"
#include "ml/manager_posts.h"
#include "ml/messages.h"
#include "ml/ml_day.h"
#include "ml/ml_day_internal.h"
#include "ml/regulation_queries.h"
#include "ml/standings_world.h"

namespace pes::ml {
namespace {

constexpr int kNoTeamKind = 0x7B;

// The due moves that form a closed ring (0x140F6AB10), in the order they are made: after a move comes the one that fills the club it left. A ring that
// begins with a coach who only leaves is taken first.
std::vector<std::vector<CoachMove>> due_rings(const World& w, uint32_t date) {
  std::vector<CoachMove> due;
  std::copy_if(w.coach_moves.begin(), w.coach_moves.end(), std::back_inserter(due), [&](const CoachMove& m) { return !date_before(date, m.date); });
  std::vector<std::vector<CoachMove>> rings;
  while (!due.empty()) {
    auto next = std::find_if(due.begin(), due.end(), [](const CoachMove& m) { return m.to == pes::competition::kInvalidTeamHandle; });
    if (next == due.end()) next = due.begin();
    std::vector<CoachMove> ring;
    while (next != due.end()) {
      ring.push_back(*next);
      due.erase(next);
      next = std::find_if(due.begin(), due.end(), [&](const CoachMove& m) { return m.to == ring.back().from; });
    }
    if (ring.size() >= 2 && ring.front().to == ring.back().from) rings.push_back(std::move(ring));
  }
  return rings;
}

// The first team of a kind the coach has.
uint32_t first_team(const World& w, uint16_t coach, bool national) {
  for (const Team& t : w.teams)
    if (t.coach == coach && t.kind != kNoTeamKind && (national ? t.national : !t.non_club)) return t.handle;
  return pes::competition::kInvalidTeamHandle;
}

// The first year's coach (0x140FD8860): one of the three best ranked clubs of the Champions League's group stage that the computer runs, and that in the
// game's own way of keeping a short list: the fourth club joins the three, later ones replace the first that is ranked below the head of the list.
void decide_by_ranking(World& w, pes::competition::Xorshift128& rng) {
  constexpr int kChampionsLeagueGroups = 3, kPlacesForFavoured = 10;
  const auto entrants = w.reg_teams.find(kChampionsLeagueGroups);
  if (!reg_of(w, kChampionsLeagueGroups) || entrants == w.reg_teams.end()) return;
  struct Row { uint16_t coach; uint32_t rank; };
  std::vector<Row> list;
  Row replaced{kNoCoach, UINT32_MAX};
  for (const uint32_t handle : entrants->second) {
    const Team* t = w.team_of(handle);
    if (!t || t->user || t->coach >= w.coaches.size()) continue;
    const auto at = std::find(w.club_ranking.begin(), w.club_ranking.end(), handle);
    const uint32_t place = at == w.club_ranking.end() ? 1 : uint32_t(at - w.club_ranking.begin()) + 1;  // a club without a place reads the first
    const Row row{t->coach, place + (w.coaches[t->coach].favoured ? 0 : kPlacesForFavoured)};
    if (list.size() >= 3) {
      if (row.rank >= replaced.rank) continue;
      std::erase_if(list, [&](const Row& r) { return r.coach == replaced.coach; });
    }
    list.push_back(row);
    if (list.size() <= 3) continue;
    const auto worse = std::find_if(list.begin(), list.end(), [&](const Row& r) { return r.rank > list.front().rank; });
    replaced = worse == list.end() ? list.front() : *worse;
  }
  if (list.empty()) return;
  for (size_t i = 0; i < list.size(); ++i)
    for (size_t j = i + 1; j < list.size(); ++j)
      if (list[i].rank > list[j].rank) std::swap(list[i], list[j]);
  if (list.size() > 3) list.resize(3);
  const uint32_t x = rng.below(100);
  const uint16_t coach = (x < 50 || list.size() < 2 ? list.front() : x < 80 ? list[1] : list.back()).coach;
  w.coach_of_year.decided = {coach, first_team(w, coach, false), first_team(w, coach, true)};
}

// The coach of a winner (0x140FD91A0): the manager's title before a computer's, the World Cup before the clubs'. A computer's Club World Cup never counts.
void decide_by_titles(World& w) {
  CoachOfYear& y = w.coach_of_year;
  const auto pick = [&](bool by_user, std::initializer_list<CoachOfYear::Title> order) -> const CoachOfYear::Winner* {
    for (const auto title : order)
      if (const CoachOfYear::Winner& c = y.winners[title]; c.coach != kNoCoach && c.by_user == by_user) return &c;
    return nullptr;
  };
  const CoachOfYear::Winner* best = pick(true, {CoachOfYear::WorldCup, CoachOfYear::ClubWorldCup, CoachOfYear::ChampionsLeague});
  if (!best) best = pick(false, {CoachOfYear::WorldCup, CoachOfYear::ChampionsLeague});
  y.decided = {};  // also without a winner
  if (best) {
    const uint32_t club = first_team(w, best->coach, false);
    const Team* t = w.team_of(club);
    y.decided = {best->coach, club, first_team(w, t && t->user ? uint16_t(best->coach + 1) : best->coach, true)};
  }
  y.winners = {};
}

// No file fills the manager's record as national coach, so it holds them,
// every slot its own number and captain 0, until he first takes a national team (80 of 80 captured careers). The World leaves that record empty.
}  // namespace

const Team* team_of_coach(const World& w, uint16_t coach) {
  if (coach == kNoCoach) return nullptr;
  const auto it = std::find_if(w.teams.begin(), w.teams.end(), [&](const Team& t) { return t.coach == coach; });
  return it == w.teams.end() ? nullptr : &*it;
}
Team* team_of_coach(World& w, uint16_t coach) { return const_cast<Team*>(team_of_coach(std::as_const(w), coach)); }

uint16_t draw_free_coach(const World& w, pes::competition::Xorshift128& rng) {
  std::vector<uint16_t> free;
  for (uint16_t c = 0; c < w.coaches.size(); ++c)
    if (w.coaches[c].id != kManagerCoachId && !team_of_coach(w, c)) free.push_back(c);
  return free.empty() ? kNoCoach : free[rng.below(uint32_t(free.size()))];
}

bool seat_coach(World& w, const DevelopmentTables& t, uint32_t team, uint16_t coach) {
  Team* to = w.team_of(team);
  if (!to || coach >= w.coaches.size() || to->coach == coach) return false;
  if (to->coach < w.coaches.size()) {
    Coach& old = w.coaches[to->coach];
    old.tactics = to->tactics, old.slots = to->slots, old.captain = to->captain;
  }
  if (Team* from = team_of_coach(w, coach)) {
    to->tactics = from->tactics, to->slots = from->slots, to->captain = from->captain;
    from->coach = kNoCoach;
  } else {
    const Coach& c = w.coaches[coach];
    to->tactics = c.tactics, to->slots = c.slots, to->captain = c.captain;
    if (to->tactics.positions() == std::array<uint8_t, 11>{}) {
      to->tactics = {}, to->captain = 0;
      to->tactics.blocks.fill(pes::team::first_block());
      to->tactics.takers.fill(9);  // captured in the same record; its writer has not been read
      std::iota(to->slots.begin(), to->slots.end(), uint8_t{0});
    }
  }
  to->coach = coach;
  if (t.rating.complete()) rebuild_team_lineup(w, *to, t.rating, 0x17);
  return true;
}

void make_coach_move(World& w, const MlTables& t, const CoachMove& move, uint32_t date, pes::competition::Xorshift128& rng, std::vector<std::string>* issues) {
  if (seat_coach(w, t.development, move.to, move.coach)) {
    if (w.recent_coaches.size() >= kRecentCoaches) w.recent_coaches.erase(w.recent_coaches.begin());
    w.recent_coaches.push_back(move.coach);
    World::Message m = new_message(msg::kCoachChanged);
    m.team = move.from;
    m.w20 = move.coach;
    m.w24 = w.coaches[move.coach].id;
    m.w28 = uint16_t(calendar_row(date));
    m.date = date;
    post_message(w, m);
  }
  manager_moved(w, t, move.coach, move.to, move.from, date, rng, issues);
}

std::vector<std::vector<uint32_t>> coach_market_clubs(const World& w) {
  constexpr size_t kLast = 3;
  const Team* manager = detail::club_job_team(w);
  std::vector<std::vector<uint32_t>> out;
  if (w.coaches.empty()) return out;
  std::vector<int> countries;
  for (const auto& [id, n] : w.regs) {
    const World::RegWords* r = reg_of(w, id);
    if (!r || !is_league_type(period_of(*r)) || std::find(countries.begin(), countries.end(), area_of(*r)) != countries.end()) continue;
    const auto table = held_standings_table(w, id);
    if (table.size() <= kLast || table.back().position == -1) continue;  // -1: never sorted; the original tries the last finished table first
    std::vector<uint32_t> clubs;
    for (size_t i = table.size() - kLast; i < table.size(); ++i)
      if (table[i].team != pes::competition::kInvalidTeamHandle && !(manager && manager->handle == table[i].team)) clubs.push_back(table[i].team);
    if (clubs.size() < 2) continue;
    countries.push_back(area_of(*r));
    out.push_back(std::move(clubs));
  }
  return out;
}

void draw_coach_moves(World& w, const std::vector<std::vector<uint32_t>>& countries, uint32_t date, pes::competition::Xorshift128& rng) {
  constexpr size_t kClubs = 3;
  constexpr uint32_t kDays = 10;
  std::vector<uint32_t> clubs;
  for (const auto& last : countries) clubs.push_back(last[rng.below(uint32_t(last.size()))]);
  if (clubs.empty()) return;
  pes::competition::shuffle_msvc(clubs, rng);
  if (clubs.size() > kClubs) clubs.resize(kClubs);
  const uint32_t due = date_from_day_number(day_number(date) + rng.below(kDays));
  for (size_t i = 0; i < clubs.size(); ++i) {
    const Team* from = w.team_of(clubs[i]);
    w.coach_moves.push_back({from ? from->coach : kNoCoach, clubs[(i + 1) % clubs.size()], clubs[i], due});
  }
}

void coach_market_day(World& w, const MlTables& t, const std::vector<std::vector<uint32_t>>& countries, uint32_t date,
                      pes::competition::Xorshift128& rng) {
  draw_coach_moves(w, countries, date, rng);
  coach_moves_day(w, t, date, rng);
}

void agree_move(World& w, uint16_t manager, uint32_t to, uint32_t from, uint32_t date, pes::competition::Xorshift128& rng) {
  w.coach_moves.push_back({manager, to, from, date});
  if (const Team* t = w.team_of(to)) w.coach_moves.push_back({t->coach, pes::competition::kInvalidTeamHandle, to, date});
  if (!w.team_of(from)) return;
  if (const uint16_t next = draw_free_coach(w, rng); next != kNoCoach) w.coach_moves.push_back({next, from, pes::competition::kInvalidTeamHandle, date});
}

void coach_moves_day(World& w, const MlTables& t, uint32_t date, pes::competition::Xorshift128& rng, std::vector<std::string>* issues) {
  for (const auto& ring : due_rings(w, date))
    for (const CoachMove& m : ring) {
      make_coach_move(w, t, m, date, rng, issues);
      std::erase(w.coach_moves, m);
    }
  std::erase_if(w.coach_moves, [&](const CoachMove& m) { return date_before(m.date, date); });
}

void coach_of_year_day(World& w, pes::competition::Xorshift128& rng) {
  constexpr int kDecision = 41, kPublication = 42;
  constexpr std::array<int, 3> kCompetitions = {4, 35, 1};  // by CoachOfYear::Title
  if (w.coaches.empty()) return;
  CoachOfYear& y = w.coach_of_year;
  for (const Match* m : detail::todays_matches(w)) {  // 0x140FD8630
    const auto title = std::find(kCompetitions.begin(), kCompetitions.end(), regulation_parent_or_self(w, m->reg));
    if (title == kCompetitions.end() || !regulation_complete(w, *title)) continue;
    if (const Team* t = w.team_of(leader_or_winner(w, *title))) y.winners[size_t(title - kCompetitions.begin())] = {t->coach, t->user};
  }
  if (calendar_has_event(w, kDecision, w.date)) {
    if (date_year(w.date) == kFirstCareerYear) decide_by_ranking(w, rng);
    else decide_by_titles(w);
  }
  if (calendar_has_event(w, kPublication, w.date)) {
    if (y.decided.coach != kNoCoach) y.published = y.decided;
    y.year = date_year(w.date);
  }
}

}  // namespace pes::ml
