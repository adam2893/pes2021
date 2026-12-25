#include "ml/manager_offers.h"

#include <algorithm>
#include <array>
#include <span>
#include <string>
#include <utility>

#include "competition/club_ranking.h"
#include "competition/derby.h"
#include "ml/calendar.h"
#include "ml/coaches.h"
#include "ml/date.h"
#include "ml/messages.h"
#include "ml/ml_day.h"
#include "ml/ml_day_internal.h"
#include "ml/regulation_queries.h"
#include "ml/standings_world.h"
#include "scout/day_calendar.h"

namespace pes::ml {
namespace {
using pes::competition::Xorshift128;
constexpr uint32_t kNoTeam = pes::competition::kInvalidTeamHandle;
constexpr int kWindowEndWinter = 8, kSummerWindow = 3, kNationalOfferDay = 12, kClubOfferDay = 13, kChoiceDay = 26;  // calendar events
constexpr int kOtherGroups = 6;  // confederation group "none"

// --- Clubs ---

// `place` is the table position: tied clubs share it, and the -1 of a table that was never sorted is compared without sign, so it is the last.
struct Row { int reg; uint32_t team; uint32_t place; bool operator==(const Row&) const = default; };

// The clubs near his own (0x140FA5710): the rows of `leagues` and his own in the order of their places (`upwards`: the worst first, so better clubs
// follow), the `n` after his own row, or those before it when there are fewer; one draw between them. The clubs in `taken` and the club of his season
// before last are left out; the pick joins `taken`.
uint32_t pick_club(const World& w, int own_league, uint32_t own, const std::vector<int>& leagues, bool upwards, size_t n, std::vector<uint32_t>& taken,
                   Xorshift128& rng) {
  std::vector<Row> rows;
  for (int reg : leagues)
    for (const auto& s : held_standings_table(w, reg))
      if (std::find(taken.begin(), taken.end(), s.team) == taken.end() && s.team != w.job.previous_club) rows.push_back({reg, s.team, uint32_t(s.position)});
  if (rows.empty()) return kNoTeam;
  Row mine{own_league, own, 0};
  for (const auto& s : held_standings_table(w, own_league)) if (s.team == own) mine.place = uint32_t(s.position);
  if (std::find(rows.begin(), rows.end(), mine) == rows.end()) rows.push_back(mine);
  // Clubs of several leagues hold the same place, so the order of equal rows is the original sort's.
  if (upwards) pes::competition::msvc_sort(rows, [](const Row& a, const Row& b) { return a.place > b.place; });
  else pes::competition::msvc_sort(rows, [](const Row& a, const Row& b) { return a.place < b.place; });

  const size_t at = size_t(std::find(rows.begin(), rows.end(), mine) - rows.begin());
  std::vector<uint32_t> near;
  for (size_t i = at; i < rows.size() && near.size() < n; ++i) if (rows[i].team != own) near.push_back(rows[i].team);
  for (size_t i = at + 1; i-- > 0 && near.size() < n;) if (rows[i].team != own) near.push_back(rows[i].team);
  if (near.empty()) return kNoTeam;
  const uint32_t pick = near[rng.below(uint32_t(near.size()))];
  taken.push_back(pick);
  return pick;
}

// A club that may make an offer (0x140FA1140): no derby opponent or rival of his club, and none of his own league while the summer window of the season
// has not begun.
bool may_offer(const World& w, const MlTables& t, const pes::scout::DayCalendar& cal, uint32_t date, uint32_t own, uint32_t club) {
  if (club == kNoTeam) return false;
  if (const auto derby = pes::competition::get_relation(t.derbies, own, club); derby && derby->kind <= 1) return false;
  if (detail::is_rival(w, own, club)) return false;
  return cal.started(kSummerWindow, date) || first_league_regulation(w, club) != first_league_regulation(w, own);
}

void add_offer(std::vector<PostOffer>& list, uint32_t team, uint32_t date, uint32_t answer_by) {
  const auto it = std::find_if(list.begin(), list.end(), [&](const PostOffer& o) { return o.team == team; });
  if (it != list.end()) *it = {team, date, answer_by};
  else list.push_back({team, date, answer_by});
}

void club_offer(World& w, uint32_t club, uint32_t date) {
  uint32_t until = date;  // the choice day itself when it is one, else the next
  for (int k = 0; k < 366 && !calendar_has_event(w, kChoiceDay, until); ++k) until = date_from_day_number(day_number(until) + 1);
  add_offer(w.manager_offers.clubs, club, date, until);
  World::Message m = new_message(msg::kClubOffer);
  m.team = club;
  m.w2c = date;
  m.date = date;
  post_message(w, m);
}

// Which round of offers a day of event 13 is (Calendar_ClubOfferClass 0x1415754D0).
int offer_round(uint32_t date) {
  switch (date_month(date) * 100 + date_day(date)) {
    case 509: case 1107: return 1;
    case 613: case 1212: return 2;
    case 628: case 1230: return 3;
  }
  return 0;
}

void club_offers(World& w, const MlTables& t, uint32_t date, Xorshift128& rng) {
  const Team* club = detail::club_job_team(w);
  const int round = offer_round(date);
  if (!club || !round) return;
  const uint32_t own = club->handle;
  const int league = first_league_regulation(w, own);
  const int group = league < 0 ? kOtherGroups : confederation_group(w, league);
  if (group == kOtherGroups) return;
  std::vector<uint32_t> taken;
  for (const PostOffer& o : w.manager_offers.clubs) if (o.team != own) taken.push_back(o.team);
  std::vector<std::string> issues;
  const pes::scout::DayCalendar cal(w, false, issues);

  // The top-level leagues of a confederation on the division level of his own league, in table order.
  const auto leagues_of = [&](int g) {
    std::vector<int> out;
    for (const auto& [id, n] : w.regs) {
      const World::RegWords* r = reg_of(w, id);
      if (r && r->w304 >> 30 == reg_of(w, league)->w304 >> 30 && is_league_type(period_of(*r)) && regulation_parent_or_self(w, id) == id &&
          confederation_group(w, id) == g)
        out.push_back(id);
    }
    return out;
  };
  if (round == 1) {
    const uint32_t c = pick_club(w, league, own, {league}, false, 3, taken, rng);
    if (may_offer(w, t, cal, date, own, c)) club_offer(w, c, date);
  } else if (round == 2) {
    const uint32_t c = pick_club(w, league, own, leagues_of(group), true, 2, taken, rng);
    if (may_offer(w, t, cal, date, own, c)) club_offer(w, c, date);
  } else {
    if (cal.passed(kWindowEndWinter, date) && std::none_of(w.manager_offers.clubs.begin(), w.manager_offers.clubs.end(), [&](const PostOffer& o) { return o.team == own; }))
      club_offer(w, own, date);
    std::vector<uint32_t> picks{pick_club(w, league, own, {league}, true, 2, taken, rng)};
    std::vector<int> others;
    for (int g = 0; g < kOtherGroups; ++g)
      if (g != group) { const auto l = leagues_of(g); others.insert(others.end(), l.begin(), l.end()); }
    picks.push_back(pick_club(w, league, own, others, true, 2, taken, rng));
    for (uint32_t c : picks) if (may_offer(w, t, cal, date, own, c)) club_offer(w, c, date);
  }
}

// --- National teams ---

struct NationRanks {
  const World& w;
  // The game's lookup answers with the first row for a team that is not ranked.
  int of(uint32_t team) const {
    for (const auto& [h, r] : w.nation_ranking) if (h == team) return int(r);
    return w.nation_ranking.empty() ? 0 : int(w.nation_ranking.front().second);
  }
};

int club_rank(const World& w, uint32_t club, int otherwise) {
  const auto it = std::find(w.club_ranking.begin(), w.club_ranking.end(), club);
  return it == w.club_ranking.end() ? otherwise : int(it - w.club_ranking.begin()) + 1;
}

std::vector<uint32_t> entry_list(const World& w, int key) {
  std::vector<uint32_t> out;
  if (const auto it = w.entry_keys.find(key); it != w.entry_keys.end())
    for (uint32_t id : it->second)
      if (const auto t = std::find_if(w.teams.begin(), w.teams.end(), [&](const Team& x) { return x.handle >> 14 == id; }); t != w.teams.end()) out.push_back(t->handle);
  return out;
}

// The teams that hold a World Cup place in the groups of the five qualifying competitions as they stand (0x1415463D0).
std::vector<uint32_t> world_cup_places(const World& w) {
  std::vector<uint32_t> out;
  for (int parent = 36; parent <= 40; ++parent)
    for (const auto& [id, n] : w.regs) {
      const World::RegWords* r = reg_of(w, id);
      if (!r || r->w76 != parent) continue;
      const auto table = held_standings_table(w, id);
      for (size_t i = 0; i < table.size() && i < (r->w304 >> 20 & 0xF); ++i) if (table[i].team != kNoTeam) out.push_back(table[i].team);
    }
  return out;
}

int nation_group(const World& w, uint32_t team) {  // Confederation_ByNationKind 0x142980250
  constexpr std::array<int, 5> kGroup{0, 4, 5, 1, 2};
  const Team* t = w.team_of(team);
  return t && t->kind >= 0 && size_t(t->kind) < kGroup.size() ? kGroup[size_t(t->kind)] : kOtherGroups;
}

void nation_offer(World& w, uint32_t team, uint32_t date) {
  if (team != kNoTeam) add_offer(w.manager_offers.nations, team, date, date);
}

void national_offers(World& w, uint32_t date, Xorshift128& rng) {
  const Team* club = detail::club_job_team(w);
  const NationRanks rank{w};
  const uint32_t present = w.national_job;
  const int club_place = club_rank(w, club ? club->handle : kNoTeam, 1);
  const bool cup_year = date_year(date) % 4 == 1;  // the World Cup is the season's end: only teams that hold a place ask
  const std::vector<uint32_t> places = cup_year ? world_cup_places(w) : std::vector<uint32_t>{};
  const auto may_play = [&](uint32_t team) { return places.empty() || std::find(places.begin(), places.end(), team) != places.end(); };

  std::vector<uint32_t> sure;
  if (present != kNoTeam && may_play(present)) sure.push_back(present);
  uint32_t home = kNoTeam;
  for (const Team& t : w.teams) if (t.national && t.kind != 0x7B && t.country == w.job.country) home = t.handle;
  if (home != present && may_play(home)) {
    const int limit = int(float(club_place) * 0.3f);
    // A second season and later: always. Before: always when the team ranks below his club's share, else by its rank.
    if (date_year(date) > date_year(w.season_start) + 1 || rank.of(home) > 30 || rank.of(home) > limit || int(rng.below(100)) <= 5 * (rank.of(home) - limit + 20))
      sure.push_back(home);
  }

  const auto others = [&](int key) {
    std::vector<uint32_t> l = entry_list(w, key);
    std::erase_if(l, [&](uint32_t t) { return t == present || t == home; });
    return l;
  };
  std::vector<uint32_t> drawn;  // one per confederation; the draws are made in a World Cup year too, without use
  for (int key : {1, 4}) if (const auto l = others(key); !l.empty()) drawn.push_back(l[rng.below(uint32_t(l.size()))]);
  const int middle = int(float(club_place) * 0.4f);
  const int from = std::clamp(middle - 10, 1, 30);
  const int to = middle + 10 > int(w.nation_ranking.size()) ? int(w.nation_ranking.size()) : std::max(middle + 10, 20);
  for (int key : {2, 3, 0}) {
    const auto all = others(key);
    auto l = all;
    std::erase_if(l, [&](uint32_t t) { return rank.of(t) < from || rank.of(t) > to; });
    if (l.empty()) l = all;
    if (!l.empty()) drawn.push_back(l[rng.below(uint32_t(l.size()))]);
  }

  for (uint32_t t : sure) nation_offer(w, t, date);
  if (!cup_year) {
    for (uint32_t t : drawn) nation_offer(w, t, date);
    return;
  }
  // A World Cup year: per confederation that has not asked yet, one of its teams with a place.
  std::array<std::vector<uint32_t>, 6> of_group;
  for (uint32_t t : places) {
    const int g = nation_group(w, t);
    if (g < 6 && std::none_of(sure.begin(), sure.end(), [&](uint32_t s) { return nation_group(w, s) == g; })) of_group[size_t(g)].push_back(t);
  }
  const auto one_of = [&](std::vector<uint32_t>& l) {
    if (l.empty()) return;
    pes::competition::shuffle_msvc(l, rng);
    nation_offer(w, l.front(), date);
  };
  for (int g : {4, 2, 5}) one_of(of_group[size_t(g)]);
  // Europe and South America: from the places in the ranking of their teams that suit his club's own rank.
  const auto ranked = [&](std::vector<uint32_t>& l, int first, int last) {
    pes::competition::msvc_sort(l, [&](uint32_t a, uint32_t b) { return rank.of(a) < rank.of(b); });
    std::vector<uint32_t> part;
    for (int i = first - 1; i < int(l.size()) && i < last - 1; ++i) part.push_back(l[size_t(i)]);
    one_of(part);
  };
  const int europe = int(float(club_place) * -0.2f), america = int(float(club_place) * -0.04f);
  ranked(of_group[0], std::clamp(-4 - europe, 1, 13), std::clamp(2 - europe, 5, 16));
  ranked(of_group[1], std::clamp(1 - america, 1, 5), std::clamp(3 - america, 3, 5));
}

// The club he asked answers (0x140FA4820): a better ranked one refuses the more often the larger the difference is.
void answer_request(World& w, uint32_t date, Xorshift128& rng) {
  auto& request = w.manager_offers.request;
  if (!request || date_before(date, request->answer_on)) return;
  const Team* own = detail::club_job_team(w);
  const uint32_t club = request->club;
  request.reset();
  const int mine = club_rank(w, own ? own->handle : kNoTeam, -1), other = club_rank(w, club, -1);
  if (mine > other && int(rng.below(100)) > std::max(10, other - mine + 100)) {
    World::Message m = new_message(msg::kRequestRefused);
    m.team = club;
    m.w2c = date;
    m.date = date;
    post_message(w, m);
    return;
  }
  club_offer(w, club, date);
}

// The manager's move is agreed (0x140F9F2D0; a post that only ends: 0x140FA5550): the coach of the new team leaves it, and the old team takes a coach
// without a team (0x14158ADE0: evenly from all of them, the manager's own second record left out).
void agree_move(World& w, uint16_t manager, uint32_t to, uint32_t from, uint32_t date, Xorshift128& rng) {
  w.coach_moves.push_back({manager, to, from, date});
  if (const Team* t = w.team_of(to)) w.coach_moves.push_back({t->coach, kNoTeam, to, date});
  if (!w.team_of(from)) return;
  std::vector<uint16_t> free;
  for (uint16_t c = 0; c < w.coaches.size(); ++c)
    if (w.coaches[c].id != kManagerCoachId && !team_of_coach(std::as_const(w), c)) free.push_back(c);
  if (!free.empty()) w.coach_moves.push_back({free[rng.below(uint32_t(free.size()))], from, kNoTeam, date});
}
}  // namespace

bool request_club(World& w, uint32_t club) {
  const Team* own = detail::club_job_team(w);
  const Team* t = w.team_of(club);
  ManagerOffers& o = w.manager_offers;
  if (!own || !t || t->non_club || t->kind == 0 || t == own || (o.request && o.request->club == club)) return false;
  std::vector<std::string> issues;
  const int64_t window = day_number(pes::scout::next_event_pair(w, 3, 6, w.date, issues));
  o.request = {club, date_from_day_number(std::max(day_number(w.date) + 10, window - 45))};
  return true;
}

void manager_offers_day(World& w, const MlTables& t, uint32_t date, Xorshift128& rng) {
  answer_request(w, date, rng);
  for (auto* list : {&w.manager_offers.clubs, &w.manager_offers.nations}) std::erase_if(*list, [&](const PostOffer& o) { return date_before(o.answer_by, date); });
  if (date_year(date) != kFirstCareerYear && calendar_has_event(w, kNationalOfferDay, date)) national_offers(w, date, rng);
  if (calendar_has_event(w, kClubOfferDay, date)) club_offers(w, t, date, rng);
}

bool choose_offer(World& w, uint32_t team) {
  ManagerOffers& o = w.manager_offers;
  for (auto [list, chosen] : {std::pair{&o.clubs, &o.chosen_club}, std::pair{&o.nations, &o.chosen_nation}})
    if (std::any_of(list->begin(), list->end(), [&](const PostOffer& x) { return x.team == team; })) {
      *chosen = team;
      return true;
    }
  return false;
}

void drop_choice(World& w, bool national) { (national ? w.manager_offers.chosen_nation : w.manager_offers.chosen_club) = kNoTeam; }

bool manager_offers_leave_day(World& w, const MlTables& t, uint32_t date, Xorshift128& rng, std::vector<std::string>* issues) {
  ManagerOffers& o = w.manager_offers;
  const Team* club = detail::club_job_team(w);
  if (w.coaches.empty() || !club) return false;
  const uint16_t at_club = club->coach, at_nation = uint16_t(at_club + 1);
  const uint32_t present[2] = {club->handle, w.national_job};
  const size_t others = w.coach_moves.size();
  for (const bool national : {false, true}) {
    auto& list = national ? o.nations : o.clubs;
    uint32_t& chosen = national ? o.chosen_nation : o.chosen_club;
    const auto offer = std::find_if(list.begin(), list.end(), [&](const PostOffer& x) { return x.team == chosen; });
    if (chosen == kNoTeam || offer == list.end() || date_before(date, offer->answer_by)) continue;
    if (chosen != present[national]) agree_move(w, national ? at_nation : at_club, chosen, present[national], date, rng);
    list.clear();
    chosen = kNoTeam;
  }
  const auto stands = [&](const PostOffer& x) { return date_before(date, x.answer_by); };
  if (!o.nations.empty() && w.national_job != kNoTeam && std::none_of(o.nations.begin(), o.nations.end(), stands)) agree_move(w, at_nation, kNoTeam, w.national_job, date, rng);
  if (w.coach_moves.size() == others) return false;
  coach_moves_day(w, t, date, rng, issues);
  return true;
}

bool manager_offers_due(const World& w, uint32_t date) {
  const ManagerOffers& o = w.manager_offers;
  const auto ended = [&](const PostOffer& x) { return date_before(x.answer_by, date); };
  return (o.request && !date_before(date, o.request->answer_on)) || std::any_of(o.clubs.begin(), o.clubs.end(), ended) ||
         std::any_of(o.nations.begin(), o.nations.end(), ended) || calendar_has_event(w, kNationalOfferDay, date) || calendar_has_event(w, kClubOfferDay, date);
}

}  // namespace pes::ml
