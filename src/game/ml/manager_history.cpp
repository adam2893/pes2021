#include "ml/manager_history.h"

#include <algorithm>
#include <utility>

#include "ml/awards.h"
#include "ml/calendar.h"
#include "ml/date.h"
#include "ml/messages.h"
#include "ml/ml_day.h"
#include "ml/ml_day_internal.h"
#include "ml/regulation_queries.h"

namespace pes::ml {
namespace {

using Fate = ManagerHistory::Fate;
using Member = ManagerHistory::Member;
using ClubSeason = ManagerHistory::Season;
using Diary = ManagerHistory::Diary;
using Note = ManagerHistory::Note;
using What = ManagerHistory::Note::What;

constexpr size_t kMostSeasons = 200, kMostResults = 15, kMostMembers = 64, kMostTitles = 200 /* of one competition */, kMostNotes = 100;
constexpr int kNewSeason = 1, kFirstPrizeDay = 27;   // calendar events; 27 to 30 show the players of the year
constexpr uint32_t kNobody = 0xFFFFFFFFu;

Member* member(ClubSeason& s, uint32_t player) {
  const auto it = std::ranges::find(s.squad, player, &Member::player);
  return it == s.squad.end() ? nullptr : &*it;
}
void add(ClubSeason& s, uint32_t player, Fate fate) {
  if (!member(s, player) && s.squad.size() < kMostMembers) s.squad.push_back({player, fate});
}

Diary* diary(World& w, uint32_t player) {
  const auto it = std::ranges::find(w.history.diaries, player, &Diary::player);
  return it == w.history.diaries.end() || player == kNobody ? nullptr : &*it;
}
void open_diary(World& w, uint32_t player) {
  if (diary(w, player)) return;
  auto& l = w.history.diaries;
  const auto free = std::ranges::find(l, kNobody, &Diary::player);
  (free == l.end() ? l.emplace_back() : *free) = {.player = player};
}
void close_diary(Diary& d) {
  d.ticked = false;
  if (!d.registered) d = {};
}
// The players of the club he has now have a diary, those of the club before only when they are his favourites.
void keep_diaries(World& w) {
  if (w.history.squad_club == w.manager_club) return;
  for (Diary& d : w.history.diaries) close_diary(d);
  w.history.squad_club = w.manager_club;
  if (const Team* club = w.user_team())
    for (const uint32_t p : club->roster) open_diary(w, p);
}
void note(World& w, uint32_t player, Note n) {
  Diary* d = diary(w, player);
  if (!d) return;
  n.date = w.date;
  if (std::ranges::find(d->notes, n) != d->notes.end()) return;
  if (d->notes.size() == kMostNotes) d->notes.erase(d->notes.begin());
  d->notes.push_back(n);
}

ClubSeason new_season(const World& w, const CompetitionTables& t) {
  ClubSeason s{.began = w.date, .ends = club_season(w, t, w.manager_club).last, .club = w.manager_club};
  if (const Team* club = w.user_team())
    for (const uint32_t p : club->roster) add(s, p, w.players[p].f14a & 1 ? Fate::on_loan : Fate::stayed);
  for (const ContractRef& r : w.deals.loaned_out)
    if (const Contract* c = live(w.deals.station, r); c && c->player != kNobody) add(s, c->player, Fate::on_loan);
  return s;
}

// The squad by the places of its line-up, then those who have gone in the order they stood in.
void order_squad(const World& w, ClubSeason& s) {
  const Team* club = w.user_team();
  if (!club) return;
  std::vector<Member> sorted;
  for (const size_t place : club->slots) {
    if (place >= club->roster.size()) continue;
    const uint32_t p = club->roster[place];
    add(s, p, Fate::joined);   // the original has put him in as he joined
    if (const Member* m = member(s, p)) sorted.push_back(*m);
  }
  for (const Member& m : s.squad)
    if (std::ranges::find(sorted, m.player, &Member::player) == sorted.end()) sorted.push_back(m);
  s.squad = std::move(sorted);
}

// The match that ends the season's calendar (competition 97, at the end of June) has been played.
bool season_is_over(const World& w) {
  constexpr int kLastMatch = 97;
  return std::ranges::any_of(w.reg_words, [&](const auto& r) { return r.second.kind == kLastMatch && regulation_complete(w, r.first); });
}

bool won(int place) { return place == 0 || place == 13; }   // a cup, a league
bool known(int place) { return place != 42 && place != kNoPlace; }

// Which of the regulations decided today make a result of the season, and which a title (0x140FCE0B0). A split league's halves are results, its play-off is
// the title; without a play-off each half is one.
struct Counts { bool result = false, title = false, half = false; };   // half: one of a league whose title is the play-off's
Counts counts(const World& w, int reg) {
  const World::RegWords* r = reg_of(w, reg);
  if (!r) return {};
  bool split = false, play_off = false;
  for (const auto& [id, o] : w.reg_words)
    if (o.kind == r->kind) {
      split |= o.period() >= 6 && o.period() <= 8;
      play_off |= o.period() == 9 || o.period() == 10;
    }
  const bool half = r->period() == 7 || r->period() == 8, final_part = r->period() == 9 || r->period() == 10;
  if (split) return {half || (play_off && final_part), play_off ? final_part : half, half && play_off};
  if (r->type == 4 || r->w76 != -1 || r->next != -1 || r->period() == 4) return {};
  const bool december = date_month(w.date) == 12;   // the Club World Cup
  return {r->w230 == 0 && (reg != 1 || december), reg != 1 || december};
}

bool takes_part(const World& w, int reg) {
  const auto it = w.reg_teams.find(reg);
  return it != w.reg_teams.end() && std::ranges::find(it->second, w.manager_club) != it->second.end();
}

void note_result(World& w, ClubSeason& now, int reg, bool half) {
  const int place = competition_place(w, reg, w.manager_club);
  const bool first = won(place) && !half;
  uint8_t wins = first;
  if (first && w.history.seasons.size() > 1) {
    const auto& before = w.history.seasons[w.history.seasons.size() - 2].results;
    if (const auto it = std::ranges::find(before, reg, &ManagerHistory::Result::competition); it != before.end() && won(it->place)) wins = uint8_t(it->wins + 1);
  }
  if (first)
    for (const uint32_t p : w.user_team()->roster) note(w, p, {.what = What::title, .competition = reg});
  if (known(place)) {
    const auto it = std::ranges::find(now.results, reg, &ManagerHistory::Result::competition);
    if (it != now.results.end()) *it = {reg, wins, uint8_t(place)};
    else if (now.results.size() < kMostResults) now.results.push_back({reg, wins, uint8_t(place)});
  }

  const int period = period_of(*reg_of(w, reg));
  const auto awards = w.awards.find(reg);
  if (awards == w.awards.end() || period == 9 || period == 10) return;
  const bool league = is_league_type(period);
  for (const World::Award& a : awards->second) {
    if (!detail::squad_holds(w, a.player)) continue;
    const What what = a.kind == award::kBestPlayer ? What::best_player : a.kind == award::kTopScorer ? What::top_scorer : a.kind == award::kTopAssists ? What::top_assists : What::best_eleven;
    note(w, a.player, {.what = what, .competition = reg, .number = uint16_t(what == What::top_scorer || what == What::top_assists ? a.value : 0)});
    Member* m = league ? member(now, a.player) : nullptr;
    if (!m) continue;
    (what == What::best_player ? m->best_player : what == What::top_scorer ? m->top_scorer : what == What::top_assists ? m->top_assists : m->best_eleven) = true;
  }
  if (!league) return;
  for (const bool assists : {false, true})
    for (const ScorerRow& r : scorer_table(w, reg, assists))
      if (r.rank == 2 || r.rank == 3)
        note(w, r.player, {.what = assists ? What::assists_rank : What::goals_rank, .competition = reg, .number = uint16_t(r.value), .rank = uint8_t(r.rank)});
}

void note_title(World& w, int reg) {
  const World::RegWords& r = *reg_of(w, reg);
  const uint32_t team = r.w230 == 1 ? w.national_job : w.manager_club;
  if (r.w230 > 1 || team == kNobody || r.period() == 23 || (r.period() >= 12 && r.period() <= 15) || leader_or_winner(w, reg) != team) return;   // 23 promotion; 12 to 15 the phases of a split league
  const auto season_of = [&](uint32_t date) { return date_year(date) - (date_month(date) < w.season_month); };
  size_t held = 0;
  for (const auto& t : w.history.titles) {
    if (t.competition != reg) continue;
    if (season_of(t.date) == season_of(w.date)) return;
    ++held;
  }
  if (held < kMostTitles) w.history.titles.push_back({reg, team, w.date, true});
}

}  // namespace

void history_day_reached(World& w, const CompetitionTables& t) {
  if (!w.user_team()) return;   // a World whose clubs all run by themselves
  keep_diaries(w);
  for (Diary& d : w.history.diaries) {
    if (!d.ticked) continue;
    d.ticked = false;
    d.registered = d.fresh = true;
    note(w, d.player, {.what = What::registered});
    post_message(w, player_message(w, msg::kFavouriteRegistered, d.player));
  }
  if (!is_invalid_date(w.season_start) && date_before(w.date, w.season_start)) return;
  auto& all = w.history.seasons;
  const bool first = all.empty();   // the career's first day of play, or a save from before this record
  if (first || calendar_has_event(w, kNewSeason, w.date) || all.back().club != w.manager_club) {
    ClubSeason s = new_season(w, t);
    if (first) s.began = std::max(club_season(w, t, s.club).first, w.season_start, date_before);
    else if (all.back().club == s.club) s.in_a_row = uint8_t(all.back().in_a_row + 1);
    all.push_back(std::move(s));
    if (all.size() > kMostSeasons) all.erase(all.begin());
  }
  if (!first && !season_is_over(w)) order_squad(w, all.back());
}

void history_day_ends(World& w) {
  if (!w.user_team()) return;
  keep_diaries(w);
  if (w.history.seasons.empty()) return;
  ClubSeason& now = w.history.seasons.back();
  std::vector<int> decided;
  for (const Match* m : detail::todays_matches(w))
    if (std::ranges::find(decided, m->reg) == decided.end() && regulation_complete(w, m->reg)) decided.push_back(m->reg);
  for (const int reg : decided) {
    const Counts c = counts(w, reg);
    if (c.result && takes_part(w, reg)) note_result(w, now, reg, c.half);
    if (c.title) note_title(w, reg);
  }
  for (uint8_t kind = 0; kind < w.players_of_year.size(); ++kind) {
    if (!calendar_has_event(w, kFirstPrizeDay + kind, w.date)) continue;
    const auto& best = w.players_of_year[kind].published[0];
    if (!best.valid()) continue;
    note(w, best.player, {.what = What::prize, .number = kind});
    if (!detail::squad_holds(w, best.player)) continue;
    if (Member* m = member(now, best.player)) m->prize = kind;
  }
}

void history_player_moved(World& w, const UserMoveRecord& m) {
  keep_diaries(w);
  const bool leaves = m.from == w.manager_club;
  if (!leaves) open_diary(w, m.player);
  if (m.type == 5) note(w, m.player, {.what = What::retired});
  else if (m.type == 1) note(w, m.player, {.what = What::on_loan_to, .team = m.to});
  else {
    if (m.from != kNobody) note(w, m.player, {.what = What::left, .team = m.from});
    if (m.to != kNobody && m.type != 2) note(w, m.player, {.what = What::signed_for, .team = m.to});
  }
  if (Diary* d = diary(w, m.player); d && leaves) close_diary(*d);

  if (w.history.seasons.empty()) return;
  ClubSeason& now = w.history.seasons.back();
  if (!leaves) {
    add(now, m.player, Fate::joined);
    if (Member* come = member(now, m.player); come && m.type <= 1) come->fate = m.type ? Fate::on_loan : Fate::joined;
  } else if (Member* gone = member(now, m.player)) {
    switch (m.type) {
      case 0: gone->fate = Fate::left; break;
      case 1: gone->fate = Fate::on_loan; break;
      case 4: gone->fate = Fate::contract_over; break;
      case 5: gone->fate = Fate::retired; break;
      case 6: gone->fate = Fate::released; break;
      default: break;
    }
  }
}

void history_role_changed(World& w, uint32_t player, int role) { note(w, player, {.what = What::role, .number = uint16_t(role)}); }

bool favourite_ticked(const World& w, uint32_t player) {
  return std::ranges::any_of(w.history.diaries, [&](const Diary& d) { return d.player == player && (d.ticked || d.registered); });
}
bool favourite_registered(const World& w, uint32_t player) {
  return std::ranges::any_of(w.history.diaries, [&](const Diary& d) { return d.player == player && d.registered; });
}
size_t favourites_ticked(const World& w) {
  return size_t(std::ranges::count_if(w.history.diaries, [](const Diary& d) { return d.ticked || d.registered; }));
}

bool tick_favourite(World& w, uint32_t player) {
  keep_diaries(w);
  Diary* d = diary(w, player);
  if (!d || d->registered || !detail::squad_holds(w, player) || (!d->ticked && favourites_ticked(w) >= kMostFavourites)) return false;
  d->ticked = !d->ticked;
  return true;
}

void forget_favourite(World& w, uint32_t player) {
  Diary* d = diary(w, player);
  if (!d) return;
  d->registered = d->fresh = false;
  if (!detail::squad_holds(w, player)) close_diary(*d);
}

void titles_seen(World& w) { for (auto& t : w.history.titles) t.fresh = false; }
void favourites_seen(World& w) { for (Diary& d : w.history.diaries) d.fresh = false; }

}  // namespace pes::ml
