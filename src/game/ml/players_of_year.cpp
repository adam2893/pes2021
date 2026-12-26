#include "ml/players_of_year.h"

#include <algorithm>
#include <array>
#include <iterator>
#include <map>

#include "competition/club_ranking.h"
#include "ml/awards.h"
#include "ml/calendar.h"
#include "ml/creation_entrants.h"
#include "ml/date.h"
#include "ml/regulation_queries.h"
#include "ml/standings_world.h"
#include "ml/team_slots.h"
#include "ml/user_offer.h"

namespace pes::ml {
namespace {

using Candidates = std::vector<YearCandidate>;
using Kind = World::PlayerOfYear::Kind;

constexpr int kNoReg = 0xFFFF;
constexpr float kDefenderFactor = 0.9f;  // goalkeepers and defenders (positions 0 to 3)
constexpr int kMostVotes = 300;          // CONMEBOL
constexpr int kVotesToShare = 53;        // AFC: all places together
constexpr size_t kMostStars = 30;        // World: the best rated players kept, and the least number of deserving stars that replaces them

namespace event {
constexpr int kSeasonStart = 1, kWorldDecision = 41, kWorld = 42, kUefa = 43, kConmebol = 44, kConmebolNote = 45, kAfc = 46;
}

int region_of(Kind k) { return k == Kind::Conmebol ? 5 : k == Kind::Afc ? 2 : 1; }  // of a regulation (conf_of)

World::PlayerOfYear& record_of(World& w, Kind k) { return w.players_of_year[size_t(k)]; }

float position_factor(const World& w, uint32_t player) { return w.dev[player].f[0] <= 3 ? kDefenderFactor : 1.0f; }

// The region's leagues (0x140FD32B0).
std::vector<int> leagues(const World& w, int region) {
  std::vector<int> out;
  for (const auto& [id, n] : w.regs) {
    const World::RegWords* r = reg_of(w, id);
    const auto teams = w.reg_teams.find(id);
    if (r && is_league_type(period_of(*r)) && conf_of(*r) == region && teams != w.reg_teams.end() && !teams->second.empty()) out.push_back(id);
  }
  return out;
}

// The best players of a competition's last finished season: more than one when they are level.
// shortcut: the World's step reads the last season that ended with all its parts (0x14157C550), the World keeps only the newest award table; they
// differ for a part of a split season. Upgrade when World::awards keeps two tables per competition (S1D-9).
std::vector<World::Award> best_players_of(const World& w, int reg) {
  std::vector<World::Award> out;
  if (const auto it = w.awards.find(reg); it != w.awards.end())
    std::copy_if(it->second.begin(), it->second.end(), std::back_inserter(out), [](const World::Award& a) { return a.kind == award::kBestPlayer; });
  return out;
}

bool is_best_player_of(const World& w, int reg, uint32_t player) {
  const auto best = best_players_of(w, reg);
  return std::any_of(best.begin(), best.end(), [&](const World::Award& a) { return a.player == player; });
}

// The best players of the leagues, by his average rating (0x140FD34F0): the noted ones first, then those of the leagues that are complete now. A
// player with two leagues counts for the better one.
Candidates best_of_leagues(const World& w, const std::vector<int>& regs, const std::vector<YearCandidate>& noted) {
  Candidates out;
  std::vector<int> open;
  for (const int reg : regs) {
    const auto n = std::find_if(noted.begin(), noted.end(), [&](const YearCandidate& c) { return c.reg == reg; });
    if (n != noted.end()) out.push_back(*n); else open.push_back(reg);
  }
  for (const int reg : open) {
    if (!regulation_complete(w, reg)) continue;
    const std::vector<World::Award> best = best_players_of(w, reg);
    for (const World::Award& a : best) {
      const int points = int(position_factor(w, best.front().player) * 10.0f * float(best.front().value) / 10.0f);  // 0x140FD33D0: the first one's for all
      const auto old = std::find_if(out.begin(), out.end(), [&](const YearCandidate& c) { return c.player == a.player; });
      if (old == out.end()) out.push_back({a.player, points, reg});
      else if (old->points < points) { old->points = points; old->reg = reg; }
    }
  }
  return out;
}

// Worst first; players level on points in the order of a draw for each pair met (0x140FD46D0).
void sort_with_draws(Candidates& l, pes::competition::Xorshift128& rng) {
  for (size_t i = 0; i < l.size(); ++i) {
    size_t least = i;
    for (size_t j = i + 1; j < l.size(); ++j)
      if (l[least].points > l[j].points || (l[least].points == l[j].points && rng.below(2) != 0)) least = j;
    if (least != i) std::swap(l[i], l[least]);
  }
}

int afc_rest(const World::PlayerOfYear& r, size_t place) {
  const int first = r.decided[0].votes, second = r.decided[1].votes;
  if (place == 1) return first < kVotesToShare ? int(float(kVotesToShare - first) * 6.0f / 10.0f) : 0;
  return first + second < kVotesToShare ? kVotesToShare - first - second : 0;
}

// The votes of a place (class slots 6 and 7). `by_rating`: the points are a rating and a class, not a match rating.
int votes(Kind k, const World::PlayerOfYear& r, size_t place, int points, bool by_rating) {
  const float p = float(points);
  switch (k) {
    case Kind::World: return std::array{9, 6, 4}[place] * points;
    case Kind::Uefa:
      if (by_rating) return int(p * std::array{4.6f, 1.5f, 1.1f}[place]);
      return place == 2 ? int(p * 17.0f / 10.0f) : std::array{70, 30}[place] * points / 10;
    case Kind::Conmebol:
      return std::min(kMostVotes, by_rating ? int(p * std::array{1.25f, 0.55f, 0.28f}[place]) : std::array{18, 8, 4}[place] * points / 10);
    case Kind::Afc: {
      const int least = by_rating ? 70 : 40;
      if (place == 0) return points < least ? 23 : std::clamp(points - least, 23, 50);
      const int rest = afc_rest(r, place);
      return place == 1 && !by_rating ? std::max(2, rest) : rest;
    }
  }
  return 0;
}

// The first players of the first squads, when there are not three candidates (0x140FD29E0).
Candidates any_three(const World& w) {
  constexpr int kNoTeamKind = 0x7B;
  Candidates out;
  for (const Team& t : w.teams) {
    if (t.kind == kNoTeamKind) continue;
    for (const uint32_t idx : t.roster) {
      if (out.size() >= 3) return out;
      if (std::none_of(out.begin(), out.end(), [&](const YearCandidate& c) { return c.player == idx; })) out.push_back({idx, 10 * int(out.size()) + 1, kNoReg});
    }
  }
  return out;
}

// The last three of the list become the first three places (0x140FD2CB0).
void decide(World& w, Kind k, Candidates l, bool by_rating) {
  World::PlayerOfYear& r = record_of(w, k);
  r.decided = {};
  if (l.size() < 3) l = any_three(w);
  const TeamSlots slots(w);
  for (size_t place = 0; place < r.decided.size() && !l.empty(); ++place, l.pop_back()) {
    const YearCandidate& c = l.back();
    const uint32_t club = slots.get(c.player, 0);
    r.decided[place] = {c.player, club != TeamSlots::kInvalid ? club : slots.get(c.player, 1), votes(k, r, place, c.points, by_rating)};
  }
}

void publish(World& w, Kind k) {  // 0x140FD30F0
  World::PlayerOfYear& r = record_of(w, k);
  for (size_t i = 0; i < r.decided.size(); ++i) if (r.decided[i].valid()) r.published[i] = r.decided[i];
  r.noted.clear();
}

// Every player of the region's leagues by rating and class (0x140FD41A0), when no season has been played.
void decide_by_rating(World& w, const DevelopmentTables& t, Kind k, pes::competition::Xorshift128& rng) {
  Candidates l;
  std::vector<bool> seen(w.players.size());
  for (const int reg : leagues(w, region_of(k)))
    for (const uint32_t h : w.reg_teams.at(reg)) {
      const Team* team = w.team_of(h);
      if (!team) continue;
      for (const uint32_t idx : team->roster) {
        if (seen[idx]) continue;
        seen[idx] = true;
        l.push_back({idx, offer_rating13(w, t, idx) + player_class(w, idx), reg});
      }
    }
  sort_with_draws(l, rng);
  decide(w, k, std::move(l), true);
  publish(w, k);
}

// AFC (0x140FD4ED0): the best players of the leagues, before them the three best average ratings of the other players with half of their club's matches.
// shortcut: a player of the league's teams stands for one that holds the league in his competition entries, as in ml/awards.cpp.
void decide_afc(World& w, pes::competition::Xorshift128& rng) {
  struct Played { uint32_t matches = 0, ratings = 0; };
  std::vector<Played> played(w.players.size());
  for (const Match& m : w.matches) {
    const World::RegWords* r = m.played || m.recorded ? reg_of(w, m.reg) : nullptr;
    if (!r || (r->type == 4 && m.reg != 56)) continue;  // 0x140FD4130
    for (const auto& side : m.result)
      for (const Match::ResultEntry& e : side) {
        const uint32_t idx = uint32_t(e.ref);
        if (!e.played || (e.ref >> 32) == 0 || idx >= played.size()) continue;
        ++played[idx].matches;
        played[idx].ratings += uint32_t(e.rating);
      }
  }
  const std::vector<int> regs = leagues(w, region_of(Kind::Afc));
  Candidates best = best_of_leagues(w, regs, record_of(w, Kind::Afc).noted);
  sort_with_draws(best, rng);

  const TeamSlots slots(w);
  Candidates others;
  for (const int reg : regs)
    for (const uint32_t h : w.reg_teams.at(reg)) {
      const Team* team = w.team_of(h);
      if (!team) continue;
      for (const uint32_t idx : team->roster) {
        const Played& p = played[idx];
        if (p.matches == 0 || std::any_of(best.begin(), best.end(), [&](const YearCandidate& c) { return c.player == idx; })) continue;
        const Team* own = w.team_of(slots.get(idx, reg_of(w, reg)->w230));
        const auto* entry = own ? competition_slot(*own, reg) : nullptr;
        if (!entry || 100 * int(p.matches) < 50 * entry->played) continue;
        const int average = int(float(p.ratings) / float(p.matches) + 0.5f);
        others.push_back({idx, int(position_factor(w, idx) * float(average)), reg});
      }
    }
  sort_with_draws(others, rng);
  Candidates l;
  for (; l.size() < 3 && !others.empty(); others.pop_back()) l.push_back(others.back());
  sort_with_draws(l, rng);
  l.insert(l.end(), best.begin(), best.end());
  decide(w, Kind::Afc, std::move(l), false);
}

// The last round day of the Champions League (0x140FC7080).
bool last_day_of_champions_league(const World& w, const CompetitionTables& t) {
  constexpr int kChampionsLeague = 4;
  const World::RegWords* r = reg_of(w, kChampionsLeague);
  if (!r || (r->w304 & 0x100u) == 0) return false;
  return !t.rounds(4).empty() && t.rounds(4).back().day == calendar_row(w.date);
}

// One of the World's candidates with his matches since 1 September.
struct Star {
  uint32_t player = 0, team = 0;
  int points = 0, rating = 0;
  int ratings = 0, matches = 0, club_matches = 0;
  bool deserving() const { return matches != 0 && ratings >= 60 * matches; }
};

void count_matches(const World& w, std::vector<Star>& stars) {
  std::map<uint32_t, const Match*> by_record;
  for (const Match& m : w.matches) by_record[m.record] = &m;
  uint32_t day = w.date;
  const uint32_t first = make_date(date_year(day), 9, 1);
  for (; !calendar_has_event(w, event::kSeasonStart, day) && !date_before(day, first); day = date_from_day_number(day_number(day) - 1))
    for (const int record : w.day_matches[size_t(calendar_row(day))]) {
      const auto it = by_record.find(uint32_t(record));
      if (it == by_record.end()) continue;
      const Match& m = *it->second;
      for (Star& s : stars) {
        s.club_matches += m.home == s.team || m.away == s.team;
        for (const auto& side : m.result)
          for (const Match::ResultEntry& e : side)
            if ((e.ref >> 32) != 0 && uint32_t(e.ref) == s.player) { ++s.matches; s.ratings += e.rating; }  // on the bench too
      }
    }
}

}  // namespace

std::vector<YearCandidate> world_candidates(const World& w, const DevelopmentTables& t) {
  constexpr int kLeagueBonus = 3, kContinentalBonus = 2, kContinentalGroups = 3;
  std::vector<Star> stars, top;  // class 6 or more; the best rated, best first
  for (uint32_t idx = 0; idx < w.players.size(); ++idx) {
    const uint32_t team = w.players[idx].team0;
    if (!w.dev[idx].present || team == TeamSlots::kInvalid) continue;
    const int rating = offer_rating13(w, t, idx);
    Star s{idx, team, rating, rating};
    if (const int league = first_league_regulation(w, team); league >= 0) {
      const World::RegWords& r = *reg_of(w, league);
      bool best = false;
      if (period_of(r) == 6) {
        for (const auto& [id, n] : w.regs)
          if (const World::RegWords* o = reg_of(w, id); o && o->kind == r.kind) best = best || is_best_player_of(w, id, idx);
      } else best = is_best_player_of(w, league, idx);
      if (best) s.points += kLeagueBonus;
      if (lists_team(w, kContinentalGroups, team)) s.points += kContinentalBonus;
    }
    if (player_class(w, idx) >= 6) stars.push_back(s);
    if (top.empty() || rating > top.back().rating) {
      if (top.size() >= kMostStars) top.pop_back();
      top.insert(std::upper_bound(top.begin(), top.end(), s, [](const Star& a, const Star& b) { return a.rating > b.rating; }), s);
    }
  }
  count_matches(w, stars);
  count_matches(w, top);

  std::vector<Star> chosen;
  for (Star s : stars)
    if (s.club_matches != 0 && 100 * s.matches >= 60 * s.club_matches) { s.points += s.deserving(); chosen.push_back(s); }
  if (chosen.size() < kMostStars) {
    chosen = top;
    for (Star& s : chosen) s.points += s.deserving();
  }
  pes::competition::msvc_sort(chosen, [](const Star& a, const Star& b) { return a.points < b.points; });
  std::vector<YearCandidate> out;
  for (const Star& s : chosen) out.push_back({s.player, s.points, kNoReg});
  return out;
}

void players_of_year_day(World& w, const MlTables& t, pes::competition::Xorshift128& rng) {
  const auto today = [&](int type) { return calendar_has_event(w, type, w.date); };
  const int year = date_year(w.date);
  const auto by_leagues = [&](Kind k) {
    Candidates l = best_of_leagues(w, leagues(w, region_of(k)), record_of(w, k).noted);
    sort_with_draws(l, rng);
    decide(w, k, std::move(l), false);
  };
  // The first award of a career goes by rating, unless the user's club is of the region's zone.
  const auto first_time = [&](Kind k) {
    const Team* user = w.user_team();
    return !(user && creation_detail::reg106_eligible(w, t.competitions, user->handle)) && !record_of(w, k).published[0].valid();
  };

  if (last_day_of_champions_league(w, t.competitions)) by_leagues(Kind::Uefa);
  if (today(event::kUefa) && reg_of(w, 4)) {
    World::PlayerOfYear& r = record_of(w, Kind::Uefa);
    if (std::all_of(r.decided.begin(), r.decided.end(), [](const auto& p) { return p.valid(); })) publish(w, Kind::Uefa);
    else decide_by_rating(w, t.development, Kind::Uefa, rng);
    r.year = year - 1;
  }
  if (today(event::kConmebolNote)) {  // leagues that begin their next season before December
    World::PlayerOfYear& r = record_of(w, Kind::Conmebol);
    const std::vector<int> regs = leagues(w, region_of(Kind::Conmebol));
    for (const YearCandidate& c : best_of_leagues(w, regs, r.noted)) if (icc_zone(w, t.competitions, c.reg)) r.noted.push_back(c);
  }
  for (const auto [type, k] : {std::pair{event::kConmebol, Kind::Conmebol}, std::pair{event::kAfc, Kind::Afc}}) {
    if (!today(type)) continue;
    if (first_time(k)) decide_by_rating(w, t.development, k, rng);
    else {
      if (k == Kind::Afc) decide_afc(w, rng); else by_leagues(k);
      publish(w, k);
    }
    record_of(w, k).year = year;
  }
  if (today(event::kWorldDecision)) {
    World::PlayerOfYear& r = record_of(w, Kind::World);
    r.noted = world_candidates(w, t.development);  // not read again; the publishing clears them
    decide(w, Kind::World, r.noted, false);
  }
  if (today(event::kWorld)) {
    publish(w, Kind::World);
    record_of(w, Kind::World).year = year;
  }
}

int player_of_year_terms(const World& w, uint32_t player) {
  int terms = 0;
  for (size_t k = 0; k < w.players_of_year.size(); ++k) {
    const auto& p = w.players_of_year[k].published[0];
    if (p.valid() && p.player == player) terms += Kind(k) == Kind::World ? 30 : 15;
  }
  return terms;
}

}  // namespace pes::ml
