// The news report (ml/news.h): which of the stories found it keeps and in which order, and that the original's table of stories is read whole;
// what it finds on 21 August 2023 in a career of Manchester B, where the running original tells two stories (lab copy, 1 January 2027).
// The part with the table skips (77) without PES_DATA, that with the career without PES_PRIVATE.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "ml/awards.h"
#include "ml/calendar.h"
#include "ml/messages.h"
#include "ml/news.h"
#include "ml/regulation_queries.h"
#include "ml/date.h"
#include "ml/scenes.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"

using namespace pes::ml;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++fails; } } while (0)

namespace {

uint32_t day_before(uint32_t date) { return date_from_day_number(day_number(date) - 1); }

NewsItem story(int number, int picture) {
  NewsItem n;
  n.story = number;
  n.picture = picture;
  n.title.text = 1;
  return n;
}

// Ten stories with their number as priority; the category of each by `categories`.
NewsTables tables(const std::vector<int>& categories) {
  NewsTables t;
  for (size_t i = 0; i < categories.size(); ++i) {
    NewsTables::Row r;
    r.category = categories[i];
    r.priority = int(i);
    r.priority_again = int(100 + i);
    t.stories.push_back({r});
  }
  return t;
}

std::vector<int> kept(const NewsTables& t, std::vector<NewsItem> found, std::vector<int> told = {}) {
  pes::competition::Xorshift128 rng{{1, 2, 3, 4}};
  std::vector<int> out;
  for (const NewsItem& n : detail::select_news(t, std::move(found), told, rng)) out.push_back(n.story);
  return out;
}

void selection() {
  using P = NewsPicture;
  const NewsTables t = tables({1, 2, 3, 28, 18, 5, 6, 7, 8, 9, 10, 11});
  // Of a match day's stories and the season's end one stays, an interview only when nothing in front of it has a scene.
  CHECK(kept(t, {story(4, 5), story(1, 2), story(0, 1), story(3, 7), story(2, 3)}) == (std::vector<int>{0, 2}));
  CHECK(kept(t, {story(3, 7)}) == (std::vector<int>{3}));
  // A story told before comes after the new ones.
  CHECK(kept(t, {story(0, 1), story(1, 1)}, {0}) == (std::vector<int>{1}));
  // Two competitions at most, and they come first; then one late scene, one other, the badges, and the rest of the scenes.
  CHECK(kept(t, {story(5, 1), story(6, 1), story(7, P::kTeam), story(8, 40), story(9, 40), story(10, P::kCompetition), story(11, P::kCompetition), story(2, P::kCompetition)}) ==
        (std::vector<int>{2, 10, 8, 5, 7, 6}));
  // A story without a picture or with one of a match that nobody filmed is left out.
  CHECK(kept(t, {story(5, P::kNone), story(6, P::kMatch)}).empty());
  std::vector<NewsItem> many;
  for (int i = 0; i < 12; ++i) many.push_back(story(i, P::kTeam));
  CHECK(kept(t, many) == (std::vector<int>{0, 1, 2, 3, 4, 5, 6, 7}));
}

// What is told of a match just over, by its result: his matches of the season are written over, the last one is the one he comes from.
void after_match(const World& start, const MlTables& t) {
  World w = start;
  const Team& own = *w.user_team();
  std::vector<Match*> his;
  for (Match& m : w.matches) {
    if (m.home != own.handle && m.away != own.handle) continue;
    if (m.reg == 17) his.push_back(&m);
    else m.played = m.recorded = false;   // his runs are counted over every competition
  }
  std::ranges::stable_sort(his, {}, [](const Match* m) { return day_number(m->date); });
  CHECK(his.size() == 38);
  if (his.size() != 38) return;
  // Goals of his side and the other one in each match so far.
  const auto stories = [&](const std::vector<std::pair<int, int>>& results) {
    for (size_t i = 0; i < his.size(); ++i) {
      Match& m = *his[i];
      m.played = i < results.size();
      m.recorded = false;
      if (!m.played) continue;
      const bool home = m.home == own.handle;
      m.goals = {};
      m.goals.home = m.home_goals = home ? results[i].first : results[i].second;
      m.goals.away = m.away_goals = home ? results[i].second : results[i].first;
      m.result = {};
      for (size_t k = 0; k < 11; ++k) m.result[home ? 0 : 1][k] = {detail::record_ref(w, own.roster[k]), 90, 60, true, 0, 0, 0};
    }
    const Match& last = *his[results.size() - 1];
    w.date = last.date;
    w.job.last_match = uint16_t(last.record);
    std::set<int> out;
    for (uint32_t seed = 1; seed < 40; ++seed) {
      pes::competition::Xorshift128 rng{{seed, 2, 3, 4}};
      detail::NewsPass n{w, t, rng, kDateInvalid, {}};
      detail::news_after_match(n);
      for (const NewsItem& i : n.found) {
        CHECK(i.title.text != 0 && i.body.text != 0 && i.team == own.handle && std::ranges::find(own.roster.begin(), own.roster.begin() + 11, i.player) != own.roster.begin() + 11);
        if (i.story == 50 && i.variant < 2) CHECK(i.title.values.back() == (TextValue{TextValue::Kind::Number, 3}));
        out.insert(i.story);
      }
    }
    return out;
  };
  using Set = std::set<int>;
  const auto without_rivals = [](Set s) { for (const int i : {34, 35, 42, 43, 48, 49}) s.erase(i); return s; };
  CHECK(without_rivals(stories({{2, 0}})).empty());                                  // a win alone: only the match engine's stories speak of it
  CHECK(without_rivals(stories({{1, 0}, {1, 0}, {1, 0}})) == Set{36});               // three in a row
  CHECK(without_rivals(stories({{0, 1}, {0, 1}, {0, 1}, {1, 0}})) == Set{37});
  CHECK(without_rivals(stories({{1, 0}, {0, 1}})) == Set{47});
  CHECK(without_rivals(stories({{1, 0}, {1, 0}, {1, 0}, {0, 2}})) == (Set{45, 47}));
  CHECK(without_rivals(stories({{1, 0}, {0, 1}, {0, 1}})) == (Set{44, 47}));
  CHECK(without_rivals(stories({{0, 1}, {0, 1}, {0, 1}})) == (Set{44, 47, 164}));
  CHECK(without_rivals(stories({{0, 0}, {0, 0}, {0, 1}})) == (Set{47, 164}));
  CHECK(without_rivals(stories({{1, 0}, {1, 0}, {1, 0}, {1, 1}})) == Set{50});
  CHECK(without_rivals(stories({{1, 0}, {2, 2}})) == Set{52});
}

// The end of his competitions: the league from first to last place, and a cup's late rounds.
void titles(const World& start, const MlTables& t) {
  using Set = std::set<int>;
  constexpr int kLeague = 17, kSemiFinal = 52, kFinal = 53;
  World w = start;
  const Team& own = *w.user_team();
  const auto told = [&] {
    Set out;
    for (uint32_t seed = 1; seed < 20; ++seed) {
      pes::competition::Xorshift128 rng{{seed, 2, 3, 4}};
      detail::NewsPass n{w, t, rng, kDateInvalid, {}};
      detail::news_titles(n);
      for (const NewsItem& i : n.found) {
        CHECK(i.title.text != 0 && i.body.text != 0 && i.team == own.handle);
        if (i.story == 54 && i.variant == 2) CHECK(i.quote.values.size() == 1);
        out.insert(i.story);
      }
    }
    return out;
  };
  const auto plays = [&](Match& m, int home, int away) {
    m.played = true, m.recorded = false;
    m.goals = {};
    m.goals.home = m.home_goals = home, m.goals.away = m.away_goals = away;
    for (const int side : {0, 1})
      if (const Team* x = w.team_of(side == 0 ? m.home : m.away))
        for (size_t k = 0; k < std::min<size_t>(11, x->roster.size()); ++k) m.result[size_t(side)][k] = {detail::record_ref(w, x->roster[k]), 90, 60, true, 0, 0, 0};
  };
  // Every match goes to the better placed club, his place is the one asked for.
  const auto season = [&](size_t place) {
    std::vector<uint32_t> order = w.reg_teams.at(kLeague);
    std::erase(order, own.handle);
    order.insert(order.begin() + ptrdiff_t(place - 1), own.handle);
    const auto rank = [&](uint32_t h) { return std::ranges::find(order, h) - order.begin(); };
    const Match* last = nullptr;
    for (Match& m : w.matches) {
      if (m.reg != kLeague) { m.played = m.recorded = false; continue; }
      const bool home = rank(m.home) < rank(m.away);
      plays(m, home, !home);
      if ((m.home == own.handle || m.away == own.handle) && (!last || m.round > last->round)) last = &m;
    }
    // The table is kept with the clubs.
    for (const uint32_t h : order)
      for (auto& slot : w.team_of(h)->competitions)
        if (slot.reg == kLeague) slot.points = uint8_t(3 * (order.size() - size_t(rank(h))));
    w.job.last_match = uint16_t(last->record);
    w.date = last->date;
    return told();
  };
  w.title_races.clear();
  CHECK(season(1) == Set{53});
  CHECK(season(4) == Set{54});
  CHECK(season(5) == Set{55});
  CHECK(season(12) == Set{57});
  CHECK(season(20) == Set{56});
  w.title_races = {{kLeague, own.handle, TitleRace::Won, TitleRace::Open}};
  CHECK(season(1) == (Set{53, 241}));
  w.title_races[0].previous = TitleRace::Won;
  CHECK(season(1) == Set{53});
  // The last round is still to be played.
  const auto early = [&](size_t place, uint8_t state) {
    w.title_races = {{kLeague, own.handle, state, TitleRace::Open}};
    season(place);
    const Match* latest = nullptr;
    for (Match& m : w.matches) if (m.reg == kLeague) {
      if (m.round == 37) m.played = false;
      else if ((m.home == own.handle || m.away == own.handle) && m.round == 36) latest = &m;
    }
    w.job.last_match = uint16_t(latest->record);
    return told();
  };
  CHECK(early(1, TitleRace::Won) == Set{155});
  CHECK(early(2, TitleRace::Lost) == Set{158});
  CHECK(early(2, TitleRace::Open).empty());

  // A cup match of his, in the place of a league match.
  const int cup = national_cup(w, kLeague);
  const auto knockout = [&](int reg, int round, bool won) {
    Match& m = *std::ranges::find_if(w.matches, [&](const Match& x) { return x.record == w.job.last_match; });
    const Match before = m;
    m.reg = reg, m.round = round, m.rules = {};
    m.rules.leg = 2;
    plays(m, (m.home == own.handle) == won, (m.home == own.handle) != won);
    const Set out = told();
    m = before;
    return out;
  };
  CHECK(cup >= 0);
  CHECK(knockout(cup, kFinal, true) == Set{62});
  CHECK(knockout(cup, kFinal, false) == Set{63});
  CHECK(knockout(cup, kSemiFinal, true).empty());
  CHECK(knockout(cup, 48, false) == Set{64});
}

// What is told of the manager's club, for each thing that can happen in it. The career stands on a day without any of them.
void general(const World& start, const MlTables& t) {
  using Kind = TextValue::Kind;
  const auto told = [&](const World& w, int story, uint32_t last_stop = kDateInvalid) {
    std::vector<NewsItem> out;
    for (uint32_t seed = 1; seed < 40; ++seed) {
      pes::competition::Xorshift128 rng{{seed, 2, 3, 4}};
      detail::NewsPass n{w, t, rng, last_stop, {}};
      detail::news_general(n);
      for (const NewsItem& i : n.found) if (i.story == story) out.push_back(i);
    }
    return out;
  };
  const Team& own = *start.user_team();
  World w = start;
  w.messages.clear();
  // The club ranking, by the place before and the one now.
  for (const int s : {82, 83, 84, 85, 172, 86}) CHECK(told(w, s).empty());
  w.messages.push_back(new_message(msg::kClubRanking));
  const auto ranked = [&](size_t now, int before) {
    w.club_ranking = {1, 2, 3, 4};
    w.club_ranking[now - 1] = own.handle;
    w.user_club_old_rank = before;
    for (const int s : {82, 83, 84, 85, 172}) if (!told(w, s).empty()) return s;
    return 0;
  };
  CHECK(ranked(1, 1) == 85 && ranked(1, 3) == 84 && ranked(2, 2) == 172 && ranked(2, 3) == 82 && ranked(3, 2) == 83);
  ranked(3, 4);
  CHECK(told(w, 82).front().body.values == (std::vector<TextValue>{{Kind::Team, own.handle}, {Kind::Number, 3}}));
  // Injuries: of the first man, or of a star; none of one who is well again, and nobody is back who is hurt again.
  w = start;
  w.messages.clear();
  const auto hurt = [&](uint32_t id, uint32_t p, uint16_t type) {
    World::Message m = player_message(w, id, p);
    m.team = own.handle;
    m.w28 = type;
    w.messages.push_back(m);
    w.players[p].days_out = 15;
  };
  std::vector<uint32_t> common, stars;
  for (const uint32_t p : own.roster) (player_class(w, p) >= 6 ? stars : common).push_back(p);
  CHECK(common.size() >= 2 && !stars.empty());
  if (common.size() < 2 || stars.empty()) return;
  hurt(msg::kInjuryUser, common[0], 7);
  hurt(msg::kInjuryUser, common[1], 7);
  CHECK(told(w, 99).front().player == common[0]);
  CHECK(told(w, 99).front().body.values[2] == (TextValue{Kind::DaysOut, 15}));
  hurt(msg::kInjuryUser, stars[0], 7);
  CHECK(told(w, 99).front().player == stars[0]);
  w.messages.push_back(player_message(w, msg::kInjuryHealed, stars[0]));
  CHECK(told(w, 99).empty() && told(w, 100).empty());
  w.messages = {player_message(w, msg::kInjuryHealed, common[0])};
  CHECK(told(w, 100).size() == 39 && told(w, 100).front().player == common[0]);
  // His three best speak, both times the same one.
  w = start;
  std::set<uint32_t> men;
  const auto club = told(w, 125), press = told(w, 126);
  CHECK(club.size() == 39 && press.size() == 39);
  for (size_t i = 0; i < std::min(club.size(), press.size()); ++i) { CHECK(club[i].player == press[i].player); men.insert(club[i].player); }
  CHECK(men.size() == 3);
  w.players[*men.begin()].days_out = 3;
  for (const NewsItem& i : told(w, 125)) CHECK(i.player != *men.begin());
  // The player of the year speaks on the day the award is given.
  const auto given = calendar_event_date(w, 27);
  CHECK(given.has_value());
  if (!given) return;
  w.players_of_year[0].published[0].player = stars[0];
  CHECK(told(w, 94).empty());
  w.date = *given;
  CHECK(told(w, 94).size() == 39 && told(w, 94).front().player == stars[0]);
  // Nominees: five of one club, or else the best three of all.
  const auto named = calendar_event_date(w, 41);
  CHECK(named.has_value());
  if (!named) return;
  const uint32_t before = date_from_day_number(day_number(*named) - 2);
  w.date = date_from_day_number(day_number(*named) + 1);
  auto& noted = w.players_of_year[0].noted;
  noted.clear();
  for (size_t i = 0; i < 4; ++i) noted.push_back({own.roster[i], 0, 0xFFFF});
  CHECK(!told(w, 321, before).empty() && told(w, 320, before).empty());
  noted.push_back({own.roster[4], 0, 0xFFFF});
  CHECK(told(w, 321, before).empty() && !told(w, 320, before).empty());
  if (const auto n = told(w, 320, before); !n.empty()) CHECK(n[0].body.values.size() == 4 && n[0].body.values[3].value == 5 && n[0].team == own.handle);
  CHECK(told(w, 320, date_from_day_number(day_number(w.date) + 1)).empty());
}

// Transfers: what each message leads to, by the month, the move's kind and who he is.
void transfers(const World& start, const MlTables& t) {
  using Kind = TextValue::Kind;
  const uint32_t us = start.manager_club;
  const auto stories = [&](const World& w, uint32_t last_stop = kDateInvalid) {
    std::map<int, NewsItem> out;
    for (uint32_t seed = 1; seed < 40; ++seed) {
      pes::competition::Xorshift128 rng{{seed, 2, 3, 4}};
      detail::NewsPass n{w, t, rng, last_stop, {}};
      detail::news_transfers(n);
      detail::news_market(n);
      for (const NewsItem& i : n.found) {
        out.emplace(i.story, i);
        CHECK(n.row(i.story, i.variant) != nullptr);
      }
    }
    return out;
  };
  World quiet = start;
  quiet.messages.clear();
  quiet.transfer_news.clear();
  quiet.player_events.pending.clear();
  quiet.deals = {};
  quiet.season_start = make_date(2022, 7, 1);
  CHECK(date_month(quiet.date) == 8 && stories(quiet).empty());

  const Team& own = *start.user_team();
  std::vector<uint32_t> men = own.roster;
  pes::competition::Xorshift128 any{{1, 2, 3, 4}};
  const detail::NewsPass places{start, t, any, kDateInvalid, {}};
  std::sort(men.begin(), men.end(), [&](uint32_t a, uint32_t b) { return places.place_in_squad(own, a) < places.place_in_squad(own, b); });
  const auto other = std::find_if(start.teams.begin(), start.teams.end(), [&](const Team& x) { return !x.national && x.handle != us && x.coach != kNoCoach && x.roster.size() > 20; });
  const auto third = std::find_if(other + 1, start.teams.end(), [&](const Team& x) { return !x.national && x.handle != us && x.coach != kNoCoach && x.roster.size() > 20; });
  const uint32_t them = other->handle, last = men.back();
  const auto with = [&](uint32_t id, uint32_t p, uint32_t team = 0xFFFFFFFFu, uint16_t kind = 0, uint16_t state = 0) {
    World w = quiet;
    World::Message m = player_message(w, id, p);
    m.team = team;
    m.w28 = kind;
    m.w2a = state;
    w.messages.push_back(m);
    return w;
  };
  const auto only = [&](const World& w, int story, uint32_t player) {
    const auto s = stories(w);
    const auto at = s.find(story);
    const bool good = s.size() == 1 && at != s.end() && at->second.player == player;
    if (!good) { std::printf("wanted %d, told", story); for (const auto& x : s) std::printf(" %d", x.first); std::printf("\n"); }
    return good;
  };

  // Talk about his men.
  CHECK(only(with(msg::kIncomingOffer, men[3], them), 105, men[3]));
  CHECK(stories(with(msg::kIncomingOffer, men[10], them)).empty());       // not one of the best ten
  CHECK(only(with(msg::kTransferListed, men[4]), 115, men[4]));
  CHECK(stories(with(msg::kTransferListed, men[5])).empty());
  CHECK(only(with(0x50, men[0]), 237, men[0]));
  CHECK(only(with(msg::kRenewalSigned, men[0]), 239, men[0]));
  CHECK(only(with(msg::kRenewalSigned, last), 114, last));
  World w = with(msg::kInterestEnded, men[2], them);
  w.players[men[2]].morale = 100;
  CHECK(only(w, 104, men[2]));
  w.players[men[2]].morale = 0;
  for (auto& r : w.squad_meter.rows) r.value = 100;
  CHECK(stories(w).empty());

  // Who comes and who goes, in August: his own man, and a star between two others, but nobody of less note.
  const auto moved = [&](World x, uint32_t p, uint32_t to, uint32_t from) { x.players[p].team0 = to; x.players[p].loan_owner = from; return x; };
  w = moved(with(msg::kPlayerLeft, last, them), last, them, us);
  CHECK(only(w, 107, last));
  CHECK(stories(w)[107].title.values == (std::vector<TextValue>{detail::name_of(w, last), {Kind::Team, them}}));
  const auto star = std::ranges::find_if(other->roster, [&](uint32_t p) { return start.dev[p].f[0x30] == 6; });
  CHECK(star != other->roster.end());
  if (star == other->roster.end()) return;
  w = moved(with(msg::kBigTransfer, *star, third->handle), *star, third->handle, them);
  CHECK(only(w, 107, *star));
  w.dev[*star].f[0x30] = 5;
  CHECK(stories(w).empty());
  w = moved(with(msg::kPlayerJoined, men[1], us), men[1], us, them);
  CHECK(only(w, 110, men[1]));
  w.messages[0].w2a = 3;                                                  // from the youth team
  CHECK(stories(w).empty());
  w = moved(with(msg::kPlayerLeft, last, them, 1), last, them, us);
  CHECK(stories(w).contains(109));
  CHECK(only(with(msg::kLoanEnded, last), 111, last));

  // In October another story tells of the same move; on the deadline day a third one, and the last hours have their own.
  w = moved(with(msg::kBigTransfer, *star, third->handle), *star, third->handle, them);
  w.date = make_date(2023, 10, 5);
  CHECK(only(w, 106, *star));
  w.date = make_date(2023, 8, 31);
  CHECK(calendar_has_event(w, 5, w.date));
  CHECK(only(w, 192, *star));
  w.dev[*star].f[0x30] = 7;
  CHECK(only(w, 244, *star));
  w = moved(with(msg::kPurchaseAccepted, men[1]), men[1], us, them);
  w.deadline_hours = 12;
  CHECK(stories(w).empty());
  w.deadline_hours = 11;
  CHECK(only(w, 165, men[1]));
  w = moved(with(msg::kPurchaseAccepted, last), last, us, them);
  w.deadline_hours = 1;
  CHECK(only(w, 166, last));

  // The window and his post.
  w = quiet;
  w.messages.push_back(new_message(msg::kWindowLastDay));
  CHECK(stories(w).size() == 1 && stories(w).contains(124));
  w.messages[0] = new_message(msg::kDismissed);
  CHECK(stories(w).size() == 1 && stories(w).contains(183));
  w.messages.clear();
  w.job.dismissed = true;
  CHECK(stories(w).size() == 1 && stories(w).contains(179));
  w = quiet;
  w.messages.push_back(new_message(msg::kCoachChanged));
  w.messages[0].team = them;
  w.messages[0].w20 = uint16_t(third->coach);
  w.messages[0].w24 = w.coaches[third->coach].id;
  CHECK(stories(w)[116].body.values == (std::vector<TextValue>{{Kind::Team, them}, {Kind::Coach, w.coaches[third->coach].id}, {Kind::Team, third->handle}}));
  w.messages[0].w20 = uint16_t(own.coach);
  CHECK(stories(w).empty());

  // The list of known players' moves.
  const auto bought = [&](uint32_t p, int32_t fee) {
    World x = moved(quiet, p, us, them);
    x.transfer_news.push_back({p, them, us, fee, make_date(2023, 8, 10), 0, false});
    return x;
  };
  w = bought(last, 1000);
  CHECK(only(w, 298, last));
  w.news_moves = {last};
  CHECK(stories(w).empty());
  w.news_moves.clear();
  w.transfer_news[0].date = make_date(2023, 6, 30);
  CHECK(stories(w).empty());
  // Three matches with an average of 6.0, and a little less.
  w = bought(last, 0);
  w.players[last].joined = make_date(2023, 8, 10);
  w.squad_use = {{last, {3, 0}, {3, 0}, {3, 0}, {180, 0}}};
  CHECK(only(w, 301, last));
  w.squad_use[0].marks[0] = 179;
  CHECK(only(w, 300, last));
  w.squad_use[0].rated[0] = 4;
  CHECK(stories(w).empty());
  // The day after the deadline day: the best known of them all, also one who came in June.
  w = bought(last, 0);
  w.dev[last].f[0x30] = 6;
  w.date = make_date(2023, 9, 1);
  CHECK(stories(w, make_date(2023, 8, 31)).contains(297) && !stories(w, make_date(2023, 8, 30)).contains(297));
}

// What is told before a knockout match, by the competition, the round and the leg; and of the men to watch before one of his league.
void growth(const World& start, const MlTables& t) {
  using Kind = TextValue::Kind;
  const Team& own = *start.user_team();
  const auto stories = [&](const World& w) {
    std::map<int, NewsItem> out;
    for (uint32_t seed = 1; seed < 40; ++seed) {
      pes::competition::Xorshift128 rng{{seed, 2, 3, 4}};
      detail::NewsPass n{w, t, rng, kDateInvalid, {}};
      detail::news_growth(n);
      for (const NewsItem& i : n.found) {
        out.insert_or_assign(i.story, i);
        CHECK(n.row(i.story, i.variant) != nullptr);
      }
    }
    return out;
  };
  World quiet = start;
  quiet.messages.clear();
  for (const uint32_t p : own.roster) { quiet.dev[p].phase = 0; quiet.players[p].days_out = 0; }
  CHECK(stories(quiet).empty());

  // A new role: every one from 1 to 22 has its story; of two men the one with the higher role.
  const auto with = [&](uint32_t p, int role) {
    World w = quiet;
    w.dev[p].phase = role;
    w.dev[p].bucket = 0;
    w.messages.push_back(player_message(w, msg::kRoleChanged, p));
    return w;
  };
  const uint32_t a = own.roster[3], b = own.roster[5];
  std::vector<int> told;
  for (int role = 1; role <= 22; ++role)
    for (const auto& [story, item] : stories(with(a, role)))
      if (story >= 132 && story <= 153) { told.push_back(story); CHECK(item.player == a && item.title.values.size() == 1 && item.title.values[0].kind == Kind::Text); }
  std::sort(told.begin(), told.end());
  CHECK(told.size() == 22 && told.front() == 132 && told.back() == 153 && std::adjacent_find(told.begin(), told.end()) == told.end());
  World w = with(a, 2);
  CHECK(stories(w)[150].body.values.size() == 4);
  w.dev[b].phase = 9;
  w.dev[b].bucket = 0;
  w.messages.push_back(player_message(w, msg::kRoleChanged, b));
  CHECK(stories(w).count(140) == 1 && stories(w).count(150) == 0);
  w.dev[b].bucket = 2;   // he has outgrown it already
  CHECK(stories(w).count(140) == 0 && stories(w).count(150) == 1);

  // A young man speaks of a team-mate with a role who plays near him.
  World x = quiet;
  for (const uint32_t p : own.roster) { x.players[p].age = 30; x.dev[p].f[0] = 5; }
  x.dev[a].phase = 13;
  CHECK(stories(x).empty());
  x.players[b].age = 25;
  CHECK(stories(x).size() == 1 && stories(x)[171].player == a && stories(x)[171].other_player == b && stories(x)[171].quote.text != 0);
  x.dev[b].f[0] = 12;
  CHECK(stories(x).empty());

  // A skill.
  const auto learned = [&](int skill) {
    World y = quiet;
    World::Message m = player_message(y, msg::kSkillLearned, a);
    m.w28 = uint16_t(skill);
    y.messages.push_back(m);
    return stories(y);
  };
  CHECK(learned(73)[168].variant == 0 && learned(94)[168].variant == 15 && learned(83).empty());
}

void scenes(const World& start, const MlTables& t) {
  const auto stories = [&](const World& w, uint32_t last_stop = kDateInvalid, bool simulated = false) {
    pes::competition::Xorshift128 rng{{1, 2, 3, 4}};
    detail::NewsPass n{w, t, rng, last_stop, {}, simulated};
    detail::news_scenes(n);
    std::vector<int> out;
    for (const NewsItem& i : n.found) { out.push_back(i.story); CHECK(n.row(i.story, i.variant) != nullptr && i.team == w.manager_club); }
    return out;
  };
  using Told = std::vector<int>;
  World quiet = start;
  quiet.messages.clear();
  scenes_reset_season(quiet, t.scenes);
  CHECK(stories(quiet).empty());
  const auto news_of = [](World& w, int scene) {
    World::Message m = new_message(msg::kSceneNews);
    m.w28 = uint16_t(scene);
    w.messages.push_back(m);
  };

  // The first press conference: the second question decides, in scene 6 the only one.
  const auto said = [&](int scene, int first, int second) {
    World w = quiet;
    SceneRecord& r = w.scenes[size_t(scene)];
    r.state = SceneRecord::Shown;
    r.date = w.date;
    r.answer = uint32_t(first);
    r.second_answer = uint32_t(second);
    news_of(w, scene);
    return w;
  };
  const int clean = stories(said(2, 0, 0)).at(0);
  CHECK((clean == 248 || clean == 249) && stories(said(2, 0, 1)) == Told{250} && stories(said(2, 1, 2)) == Told{251} && stories(said(6, 1, 3)) == Told{250});
  CHECK(stories(said(2, 0, 3)).empty());   // nobody has asked him
  World w = said(2, 0, 1);
  w.messages.clear();
  CHECK(stories(w).empty());

  // His first match after he has asked for hard work.
  const auto first = [&](int own, int theirs) {
    World x = said(2, 0, 2);
    x.messages.clear();
    Match m;
    m.record = 0x7FF0;
    m.date = day_before(x.date);
    m.home = x.manager_club + 1;
    m.away = x.manager_club;
    m.home_goals = uint8_t(theirs);
    m.away_goals = uint8_t(own);
    m.played = true;
    x.matches.push_back(m);
    x.job.last_match = m.record;
    x.job.clubs = {};
    x.job.clubs[0].team = x.manager_club;
    x.job.clubs[0].played = 1;
    return x;
  };
  const uint32_t yesterday = day_before(start.date);
  CHECK(stories(first(0, 2), yesterday) == Told{254} && stories(first(3, 1), yesterday) == Told{340} && stories(first(1, 0), yesterday).empty());
  CHECK(stories(first(0, 2), yesterday, true).empty() && stories(first(0, 2), day_before(yesterday)).empty());
  w = first(0, 2);
  w.job.clubs[0].played = 2;
  CHECK(stories(w, yesterday).empty());

  // The man of the summer tournament.
  const uint32_t man = start.user_team()->roster[4];
  const auto seen = [&](World x, int scene, uint32_t date) {
    SceneRecord& r = x.scenes[size_t(scene)];
    r.state = SceneRecord::Shown;
    r.date = date;
    r.player = detail::record_ref(x, man);
    r.reg = 17;
    return x;
  };
  w = seen(quiet, 34, yesterday);
  CHECK(stories(w, yesterday).empty());
  w = seen(first(1, 0), 34, yesterday);
  w.scenes[2] = {};
  w.matches.back().result[1][0].ref = detail::record_ref(w, man);
  CHECK(stories(w, yesterday).empty());
  w.matches.back().result[1][0].goals = 1;
  CHECK(stories(w, yesterday) == Told{255} && stories(w, day_before(yesterday)).empty());
  CHECK(stories(seen(quiet, 37, start.date)) == Told{261} && stories(seen(quiet, 38, start.date)) == Told{262} && stories(seen(quiet, 38, yesterday)).empty());

  // The league's first rounds, and a young man before a cup match.
  for (const auto& [scene, story] : {std::pair{52, 292}, {53, 293}, {57, 294}, {58, 304}}) {
    World x = seen(quiet, scene, start.date);
    CHECK(stories(x).empty());
    news_of(x, scene);
    CHECK(stories(x) == Told{story});
  }
}

// The pre-season tournament and the preview of the league season.
void preseason(const World& start, const MlTables& t) {
  constexpr int kTournament = 105, kEngland = 17, kSpain = 19, kGerman = 21;
  World w = start;
  w.matches.clear();
  w.messages.clear();
  w.date = make_date(2020, 8, 10);
  const uint32_t yesterday = day_before(w.date), last_stop = make_date(2020, 8, 5), own = w.manager_club;
  std::vector<uint32_t> others;
  for (const uint32_t h : w.reg_teams.at(kEngland)) if (const Team* x = w.team_of(h); x && h != own) others.push_back(h);
  const auto team = [&](uint32_t h) { return *w.team_of(h); };
  const auto with = [&](World& x, int round, uint32_t date, uint32_t home, uint32_t away) -> Match& {
    Match m;
    m.record = uint32_t(x.matches.size());
    m.reg = kTournament;
    m.round = round;
    m.date = date;
    m.home = home;
    m.away = away;
    m.played = m.has_result = true;
    for (size_t side = 0; side < 2; ++side) {
      const Team club = team(side == 0 ? home : away);
      for (size_t i = 0; i < 11 && i < club.roster.size(); ++i) {
        auto& e = m.result[side][i];
        e.ref = detail::record_ref(x, club.roster[i]);
        e.minutes = 90;
        e.rating = 60;
        e.played = true;
      }
    }
    x.matches.push_back(m);
    return x.matches.back();
  };
  const auto found = [&](const World& x, uint32_t since) {
    pes::competition::Xorshift128 rng{{1, 2, 3, 4}};
    detail::NewsPass n{x, t, rng, since, {}};
    detail::news_preseason(n);
    return n.found;
  };
  CHECK(found(w, last_stop).empty());

  // After the first round: the teenager who has scored, told to his opponent.
  World first = w;
  {
    Match& m = with(first, 0, yesterday, others[0], others[1]);
    CHECK(found(first, last_stop).empty());
    const uint32_t boy = team(others[0]).roster[3], man = team(others[1]).roster[4];
    first.players[boy].age = 19;
    first.players[man].age = 20;
    m.result[0][3].goals = 1;
    m.result[1][4].goals = 2;
    const auto i = found(first, last_stop);
    CHECK(i.size() == 1 && i[0].story == 256 && i[0].player == boy && i[0].team == others[0] && i[0].reg == kTournament);
    CHECK(i.size() == 1 && i[0].body.values.size() == 2 && uint32_t(i[0].body.values[0].value) == others[1]);
    CHECK(found(first, w.date).empty());                                  // told at the last stop
    World league = first;
    league.matches[0].reg = kEngland;
    CHECK(found(league, last_stop).empty());
  }

  // After the second: who has scored in both, and the best mark of the others who were there twice.
  {
    World x = w;
    with(x, 0, last_stop, others[0], others[1]).result[0][3].goals = 1;
    Match& m = with(x, 1, yesterday, others[0], others[2]);
    m.result[0][3].goals = 1;
    m.result[0][5].rating = 80;
    m.result[1][2].rating = 100;   // he was not there before
    const auto i = found(x, last_stop);
    const Team club = team(others[0]);
    CHECK(i.size() == 2 && i[0].story == 257 && i[0].player == club.roster[3] && i[1].story == 258 && i[1].player == club.roster[5]);
    x.matches[1].round = 2;        // the third round of the others is not told of
    CHECK(found(x, last_stop).empty());
  }

  // After his third: no points, and a man of his with poor marks.
  {
    World x = w;
    for (int round = 0; round < 3; ++round) {
      Match& m = with(x, round, make_date(2020, 8, 3 + 3 * round), own, others[size_t(round)]);
      for (auto& e : m.result[0]) if (e.played) e.rating = 50;
    }
    x.job.last_match = 2;
    const auto i = found(x, last_stop);
    for (const NewsItem& n : i) CHECK((n.story == 259 || n.story == 260) && n.team == own && n.reg == kTournament);
    World best = x;                // the whole squad has played: one of the five weakest is told of
    for (const uint32_t p : team(own).roster) {
      Match::ResultEntry e;
      e.ref = detail::record_ref(x, p);
      e.rating = 54;
      if (p != team(own).roster[0]) { Match& m = with(best, 0, last_stop, own, others[3]); m.result = {}; m.result[0][0] = e; }
    }
    const auto j = found(best, last_stop);
    CHECK(j.size() >= 1 && j[0].story == 259 && best.dev[j[0].player].f[0] != 0);
  }

  // The preview, by the league he is in.
  const auto preview = [&](World& x) {
    pes::competition::Xorshift128 rng{{1, 2, 3, 4}};
    detail::NewsPass n{x, t, rng, last_stop, {}};
    detail::news_preview(n);
    CHECK(n.found.size() <= 1);
    return n.found.empty() ? 0 : n.found[0].story;
  };
  World x = w;
  CHECK(preview(x) == 0);
  for (const int reg : {105, 106}) with(x, 2, yesterday, others[0], others[1]).reg = reg;
  const int england = preview(x);
  CHECK(england >= 263 && england <= 265);
  const auto as = [&](int league, size_t place) {
    World y = x;
    y.manager_club = y.reg_teams.at(league).at(place);
    return preview(y);
  };
  const auto within = [&](int league, int from, int to) {
    for (size_t i = 0; i < 4; ++i) { const int s = as(league, i); if (s != 0 && (s < from || s > to)) std::printf("league %d: %d\n", league, s); CHECK(s == 0 || (s >= from && s <= to)); }
  };
  within(kEngland, 263, 266);
  within(kSpain, 267, 269);
  within(kGerman, 270, 275);
  World later = x;
  later.date = make_date(2021, 8, 10);
  CHECK(preview(later) == 0);
  std::printf("preview: %d, %d %d %d\n", england, as(kSpain, 0), as(kGerman, 0), as(kGerman, 5));
}

void before_match(const World& start, const MlTables& t) {
  constexpr int kLeague = 17;
  World w = start;
  const Team& own = *w.user_team();
  const uint32_t other = std::ranges::find_if(w.teams, [&](const Team& x) { return !x.national && x.kind != 0 && x.coach != kNoCoach && x.roster.size() > 20 && x.handle != own.handle; })->handle;
  for (Match& m : w.matches) if (m.date == w.date && (m.home == own.handle || m.away == own.handle || m.home == w.national_job || m.away == w.national_job)) m.date = kDateInvalid;
  Match first;
  first.home = other;
  first.away = own.handle;
  first.played = true;
  Match today = first;
  std::swap(today.home, today.away);
  today.played = false;
  today.date = w.date;
  w.matches.push_back(first);
  w.matches.push_back(today);
  Match &before = w.matches[w.matches.size() - 2], &now = w.matches.back();
  const auto told = [&](int from, int to) {
    std::set<std::pair<int, int>> out;
    for (uint32_t seed = 1; seed < 60; ++seed) {
      pes::competition::Xorshift128 rng{{seed, 2, 3, 4}};
      detail::NewsPass n{w, t, rng, kDateInvalid, {}};
      detail::news_before_match(n);
      for (const NewsItem& i : n.found) if (i.story >= from && i.story <= to) { out.insert({i.story, i.variant}); CHECK(i.title.text != 0 && i.body.text != 0 && !i.body.values.empty()); }
    }
    return out;
  };
  const auto knockout = [&](int reg, int round, int leg, int ours = 0, int theirs = 0) {
    before.reg = now.reg = reg;
    before.round = now.round = round;
    before.rules.leg = 0;
    now.rules.leg = leg;
    before.goals.away = ours;
    before.goals.home = theirs;
    std::set<int> out;
    for (const auto& [s, v] : told(17, 30)) out.insert(s);
    return out;
  };
  const auto find = [&](auto&& wanted) { for (const auto& [id, r] : w.reg_words) if (r.type == 3 && r.w76 == -1 && r.w230 == 0 && wanted(id, r)) return id; return -1; };
  const int cup = find([&](int id, const World::RegWords&) { return is_cup(w, id); }), super = find([&](int id, const World::RegWords&) { return is_super_cup(w, id); });
  CHECK(cup >= 0 && super >= 0);
  if (cup < 0 || super < 0) return;
  using Set = std::set<int>;
  CHECK(knockout(cup, 51, 2).empty());
  CHECK(knockout(cup, 52, 2) == Set{17} && knockout(cup, 52, 1) == Set{18} && knockout(cup, 53, 2) == Set{19} && knockout(cup, 53, 1) == Set{20});
  CHECK(knockout(super, 53, 2).empty());
  CHECK(knockout(super, 53, 1, 0, 1) == Set{27} && knockout(super, 53, 1, 2, 1) == Set{28} && knockout(super, 53, 1, 1, 1) == Set{29});
  w.reg_words[cup].w308 &= ~(0x3Fu << 23);   // as if it were the knockout rounds of a continental cup
  w.reg_words[cup].w304 &= ~(3u << 30);
  w.reg_words[cup].kind = 5;
  CHECK(knockout(cup, 51, 0) == Set{21} && knockout(cup, 51, 1) == Set{22} && knockout(cup, 52, 0) == Set{23} && knockout(cup, 52, 1) == Set{24});
  CHECK(knockout(cup, 53, 2) == Set{25} && knockout(cup, 53, 1) == Set{26} && knockout(cup, 50, 1).empty());

  // His league: who came this season and has not played yet, and who leads the scorers once half the rounds are over.
  now.reg = kLeague;
  now.round = 0;
  now.rules.leg = 2;
  before.reg = -1;
  const uint32_t man = own.roster[own.slots[3]];
  for (const uint32_t p : own.roster) w.players[p].joined = make_date(2015, 7, 1);
  CHECK(told(161, 162).empty());
  w.players[man].joined = date_from_day_number(day_number(w.season_start) + 3);
  w.squad_use.clear();
  CHECK(!told(161, 161).empty());
  w.squad_use = {{man, {1, 0}, {0, 0}}};
  CHECK(told(161, 162).empty());
  Match scored = now;
  scored.played = scored.has_result = true;
  scored.date = date_from_day_number(day_number(w.date) - 1);
  scored.result[0][0] = {detail::record_ref(w, man), 90, 60, true, 2, 0, 0};
  w.matches.push_back(scored);
  CHECK(told(162, 162).empty());
  w.matches[w.matches.size() - 2].round = 30;
  CHECK(!told(162, 162).empty());
}

// There the original tells of S. AGUERO, glad to be called up, and of a club with an eye on A. LAPORTE. Whom it picks is chance: both must be among those
// who can be told of. The list of the clubs' plans for his players is not in a capture, so Laporte's is put in.
void career(const std::string& priv, const MlTables& t) {
  constexpr uint32_t kAguero = 344, kLaporte = 347, kYesterday = make_date(2023, 8, 20);
  std::ifstream f(priv + "/ui9/cap/aug21.bin", std::ios::binary);
  const std::vector<uint8_t> e{std::istreambuf_iterator<char>(f), {}};
  CHECK(!e.empty());
  if (e.empty()) return;
  World w = pes::platform::load_ml_world(e);
  after_match(w, t);
  general(w, t);
  transfers(w, t);
  growth(w, t);
  scenes(w, t);
  preseason(w, t);
  before_match(w, t);
  titles(w, t);
  const uint32_t other = std::ranges::find_if(w.teams, [&](const Team& x) { return !x.national && x.handle != w.manager_club; })->handle;
  PendingEvent plan;
  plan.player = kLaporte;
  plan.date = w.date;
  plan.clubs[0] = other;
  w.player_events.pending = {plan};
  const auto told = [&] {
    std::set<std::pair<int, uint32_t>> out;
    for (uint32_t seed = 1; seed < 200; ++seed) {
      pes::competition::Xorshift128 rng{{seed, 2, 3, 4}};
      detail::NewsPass n{w, t, rng, kYesterday, {}};
      detail::news_general(n);
      detail::news_transfers(n);
      detail::news_growth(n);
      detail::news_scenes(n);
      for (const NewsItem& i : n.found) {
        CHECK(i.title.text != 0 && i.body.text != 0);
        // The interviews of every day, general() and growth(), come into a report only when nothing of more weight is there.
        if (i.story != 125 && i.story != 126 && i.story != 127 && i.story != 128 && i.story != 170) out.insert({i.story, i.player});
        if (i.story == 103) CHECK(i.other_team == other && i.body.values.size() == (i.variant ? 3u : 2u));
      }
    }
    return out;
  };
  const auto all = told();
  CHECK(all.size() == 4 && all.contains({88, kAguero}) && all.contains({103, kLaporte}));   // three of his best were called up; no competition begins
  // The whole report of that day, all passes and the selection: the two stories of the running original, whatever the chances.
  for (const uint32_t again : {0u, 88u}) {
    World report = w;
    if (again) report.news_told = {int(again)};
    write_news(report, t, kYesterday);
    CHECK(report.news.size() == 2 && report.news[0].story == 88 && report.news[1].story == 103);
    if (report.news.size() != 2) for (const NewsItem& i : report.news) std::printf("told %d.%d\n", i.story, i.variant);
  }
  w.player_events.pending[0].date = kYesterday;    // told at the last stop
  CHECK(!told().contains({103, kLaporte}));
  w.player_events.pending[0].date = w.date;
  w.player_events.pending[0].matured = true;
  CHECK(!told().contains({103, kLaporte}));
}

// What a story brings his club, against eight reports of the running original that told one story about it: each rise is one of the ten a story of this worth
// can bring there. Three clubs in two leagues.
void followers(const std::string& priv, const MlTables& t) {
  struct Seen { const char* file; int worth; int64_t gained; };
  constexpr Seen kSeen[] = {{"s1e/cap/r3_20221103.bin", 40, 1976}, {"s1e/cap/r3_20230124.bin", 10, 497}, {"s1e/cap/r1_20230117.bin", 20, 573}, {"s1e/cap/r1_20220923.bin", 20, 611},
                            {"probe43/edit43_38.bin", 40, 1778}, {"probe45/edit45_8.bin", 40, 1893}, {"vm_probe6_backup_2026-11-26/probe6/edit39_3.bin", 10, 377},
                            {"vm_probe6_backup_2026-11-26/probe6/edit38_4.bin", 30, 1076}};
  for (const Seen& s : kSeen) {
    std::ifstream f(priv + "/" + s.file, std::ios::binary);
    const std::vector<uint8_t> e{std::istreambuf_iterator<char>(f), {}};
    CHECK(!e.empty());
    if (e.empty()) continue;
    World w = pes::platform::load_ml_world(e);
    CHECK(int64_t(w.followers.total) - int64_t(w.followers.previous) == s.gained);
    std::set<int32_t> could;
    for (uint32_t seed = 1; seed < 100; ++seed) {
      pes::competition::Xorshift128 rng{{seed, 2, 3, 4}};
      could.insert(detail::story_followers(w, t, s.worth, rng));
    }
    CHECK(could.size() <= 10 && could.contains(int32_t(s.gained)));
    w.followers.total = 75000000;
    CHECK(followers_damped(w, 1000) == 500 && followers_damped(w, -5) == 0);
    w.followers.total = 200000000;
    CHECK(followers_damped(w, 1000) == 1);
  }
}

}  // namespace

int main() {
  selection();
  const char *data = std::getenv("PES_DATA");
  if (!data) { std::printf(fails ? "failed\n" : "SKIP: PES_DATA is not set\n"); return fails ? 1 : 77; }
  const MlTables t = pes::platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  CHECK(t.news.complete());
  size_t rows = 0;
  for (const auto& s : t.news.stories) rows += s.size();
  CHECK(rows == 671);
  if (const char* priv = std::getenv("PES_PRIVATE")) { career(priv, t); followers(priv, t); }
  std::printf(fails ? "%d failed\n" : "ok\n", fails);
  return fails != 0;
}
