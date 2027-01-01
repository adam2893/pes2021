#include "ml/manager_view.h"

#include <algorithm>
#include <array>
#include <iterator>
#include <span>

#include "ml/career_contracts.h"
#include "ml/career_view.h"
#include "ml/date.h"
#include "ml/dev_phase.h"
#include "ml/money_view.h"
#include "ml/player_card.h"
#include "ml/regulation_queries.h"

namespace pes::ml::view {
namespace {

using Fate = ManagerHistory::Fate;
using What = ManagerHistory::Note::What;

constexpr int kPhaseOne = 7, kPhaseTwo = 8, kFinalOne = 9, kFinalTwo = 10;   // periods of a season split in two and of the play-offs over it

// The first regulation of the same competition with this period; -1: none.
int sibling(const World& w, int reg, int period) {
  const World::RegWords* r = reg_of(w, reg);
  if (r)
    for (const auto& [id, o] : w.reg_words) if (o.kind == r->kind && o.period() == period) return id;
  return -1;
}
bool competition_has(const World& w, int reg, auto period) {
  const World::RegWords* r = reg_of(w, reg);
  return r && std::ranges::any_of(w.reg_words, [&](const auto& o) { return o.second.kind == r->kind && period(o.second.period()); });
}
int period_or_none(const World& w, int reg) {
  const World::RegWords* r = reg_of(w, reg);
  return r ? r->period() : -1;
}

SeasonYears years_of(uint32_t date, bool two) { return {date_year(date) - (two && date_month(date) < 7), two}; }

// The order of the page (0x1426AD010): seven groups of periods, the third by country as well (0x1427D56F0).
constexpr std::array kClubsOfWorld{35}, kFourth{48}, kFifth{39}, kSixth{36}, kSeventh{32};
constexpr std::array kContinental{22, 30, 31};
constexpr std::array kOfCountry{1, 6, 11, 2, 16, 17, 7, 8, 9, 10, 17, 3};
constexpr std::array<std::span<const int>, 7> kGroups{kClubsOfWorld, kContinental, kOfCountry, kFourth, kFifth, kSixth, kSeventh};
constexpr size_t kByCountry = 2;
constexpr std::array kCountries{8, 12, 2, 3, 5, 7, 14, 11, 6, 9, 15, 4, 13, 10, 27, 22, 20, 17, 16, 18, 19, 23, 21, 28, 24};

size_t place_in(std::span<const int> list, int value) { return size_t(std::ranges::find(list, value) - list.begin()); }

}  // namespace

// What a finished league means for one of its clubs (0x1415141C0): it goes up, or it is among the last three, or two of one league.
Outlook league_outlook(const World& w, const CompetitionTables& t, int league, uint32_t club) {
  constexpr int kLastTwo = 20;
  const auto words = w.reg_words.find(league);
  if (words == w.reg_words.end() || !regulation_complete(w, league)) return Outlook::none;
  const World::RegWords& r = words->second;
  if (is_promoted(w, t, league, club)) return Outlook::promoted;
  const auto below = w.reg_words.find(r.below);
  const bool goes_down = r.division() == 1 ? r.below != -1 : r.division() == 2 && below != w.reg_words.end() && below->second.division() == 3;
  if (!goes_down) return Outlook::none;
  const auto table = reg_table(w, league);
  const auto at = std::find_if(table.begin(), table.end(), [&](const auto& row) { return row.team == club; });
  return at != table.end() && table.end() - at <= (league == kLastTwo ? 2 : 3) ? Outlook::relegated : Outlook::none;
}

SeasonYears season_years(const World& w, const CompetitionTables& t, uint32_t club, uint32_t date) { return years_of(date, icc_eligible(w, t, club)); }

std::vector<Glory> past_glories(const World& w, const CompetitionTables& t) {
  struct Won { Glory glory; int period, area; std::vector<ManagerHistory::Title> titles; };
  std::vector<Won> won;   // in the order of the first title of each
  for (const auto& title : w.history.titles) {
    auto it = std::ranges::find(won, title.competition, [](const Won& x) { return x.glory.competition; });
    if (it == won.end()) {
      const World::RegWords* r = reg_of(w, title.competition);
      if (!r) continue;
      it = won.insert(won.end(), {{title.competition, title.competition, {}}, r->period(), r->area(), {}});
      const int phase = r->period() == kFinalOne ? kPhaseOne : r->period() == kFinalTwo ? kPhaseTwo : -1;
      if (const int named = phase < 0 ? -1 : sibling(w, title.competition, phase); named >= 0) it->glory.named_after = named;
    }
    it->titles.push_back(title);
  }
  std::vector<Glory> out;
  for (size_t g = 0; g < kGroups.size(); ++g) {
    std::vector<const Won*> group;
    for (const Won& n : won) {
      const size_t place = place_in(kGroups[g], n.period);
      if (place == kGroups[g].size()) continue;
      auto at = group.begin();
      if (g == kByCountry) at = std::ranges::find_if(group, [&](const Won* o) { return place_in(kCountries, n.area) <= place_in(kCountries, o->area); });
      while (at != group.end() && place >= place_in(kGroups[g], (*at)->period) && (g != kByCountry || (*at)->area == n.area)) ++at;
      group.insert(at, &n);
    }
    for (const Won* n : group) {
      auto titles = n->titles;
      std::ranges::stable_sort(titles, [](const auto& a, const auto& b) { return date_before(a.date, b.date); });
      out.push_back(n->glory);
      for (const auto& x : titles) out.back().seasons.push_back(season_years(w, t, x.team, x.date)), out.back().fresh |= x.fresh;
    }
  }
  return out;
}

SeasonRecord season_record(const World& w, const MlTables& t, size_t season) {
  const ManagerHistory::Season& s = w.history.seasons.at(season);
  SeasonRecord out{.years = season_years(w, t.competitions, s.club, s.began), .club = s.club, .in_a_row = s.in_a_row};

  const auto known = [](const ManagerHistory::Result& r) { return r.place != 42 && r.place != 43; };
  const auto with = [&](int period) {
    const auto it = std::ranges::find_if(s.results, [&](const auto& r) { return period_or_none(w, r.competition) == period; });
    return it == s.results.end() ? nullptr : &*it;
  };
  const auto decided = [&](int period) { const auto* r = with(period); return r && known(*r); };
  const bool play_off_one = decided(kFinalOne), play_off_two = decided(kFinalTwo);
  const bool split_late = std::ranges::any_of(s.results, [&](const auto& r) { const int p = period_or_none(w, r.competition); return p >= 13 && p <= 15; });

  std::array<std::vector<SeasonResult>, 4> groups;
  for (const auto& r : s.results) {
    const int period = period_or_none(w, r.competition);
    if ((period == 1 || period == 6 || period == 11) && competition_has(w, r.competition, [](int p) { return p >= 11 && p <= 15; })) continue;
    SeasonResult line{r.competition, r.competition, r.wins, place_text(w, t, r.competition, r.place)};
    if (!known(r)) line.wins = 0, line.place = 0;
    if (competition_has(w, r.competition, [](int p) { return p >= 6 && p <= 8; })) line.wins = 0;
    size_t group;
    if (competition_has(w, r.competition, is_league_type)) {
      if (period == (play_off_one ? kPhaseOne : kFinalOne) || period == (play_off_two ? kPhaseTwo : kFinalTwo)) continue;
      if (split_late && period == 12) continue;
      const auto* phase = period == kFinalOne ? with(kPhaseOne) : period == kFinalTwo ? with(kPhaseTwo) : nullptr;
      if (phase) line.named_after = phase->competition;
      out.league = r.competition;
      group = 0;
    } else if (competition_has(w, r.competition, is_cup_period)) group = 1;
    else if (competition_has(w, r.competition, [](int p) { return p == 3; })) group = 2;
    else if (competition_has(w, r.competition, [](int p) { return p == 4; })) group = 3;
    else continue;
    groups[group].push_back(line);
  }
  for (const auto& g : groups) out.results.insert(out.results.end(), g.begin(), g.end());

  constexpr std::array<uint32_t, 4> kPrizes{42008664, 60948528, 60948576, 60948577};   // the World's, Europe's, South America's, Asia's
  constexpr uint32_t kBestPlayer = 4915273, kScorer = 4915272, kAssists = 4915271, kEleven = 39321639;
  constexpr std::array<uint32_t, 7> kFates{0, 1704044, 1900565, 1704174, 1900737, 1704117, 1704174};   // by Fate
  for (const auto& m : s.squad) {
    SeasonPlayer p{.player = m.player, .text = kFates[size_t(m.fate)]};
    if (m.prize < kPrizes.size()) p.text = kPrizes[m.prize];
    else if (m.best_player) p.text = kBestPlayer, p.of_league = true;
    else if (m.fate == Fate::retired) {}
    else if (m.top_scorer) p.text = kScorer, p.of_league = true;
    else if (m.top_assists) p.text = kAssists, p.of_league = true;
    else if (m.best_eleven) p.text = kEleven;
    out.squad.push_back(p);
  }
  return out;
}

std::vector<DiaryLine> diary_lines(const World& w, const MlTables& t, uint32_t player) {
  std::vector<DiaryLine> out;
  const auto diary = std::ranges::find(w.history.diaries, player, &ManagerHistory::Diary::player);
  if (diary == w.history.diaries.end()) return out;
  const int calendar = user_calendar_type(w, t.competitions, w.manager_club);
  using Names = DiaryLine::Names;
  for (const auto& n : diary->notes) {
    if (n.what == What::role && phase_category(t.development.dev, n.number) != 6 && phase_category(t.development.dev, n.number) != 7) continue;
    DiaryLine l{.date = n.date, .club = n.team, .competition = n.competition, .number = n.number, .rank = n.rank};
    const bool cup = is_cup_period(period_or_none(w, n.competition));
    bool of_season = true;
    switch (n.what) {
      case What::signed_for: l.text = 4915268, l.names = Names::club, of_season = false; break;
      case What::on_loan_to: l.text = 4915270, l.names = Names::club, of_season = false; break;
      case What::left: l.text = 4915274, l.names = Names::club, of_season = false; break;
      case What::retired: l.text = 1704117, of_season = false; break;
      case What::registered: l.text = 4915278, of_season = false; break;
      case What::prize: l.text = std::array<uint32_t, 4>{42008664, 60948528, 60948576, 60948577}.at(n.number), of_season = false; break;
      case What::role: l.text = 4915269, l.names = Names::role; break;
      case What::title: l.text = period_or_none(w, n.competition) == 6 ? 1638552 : 18285319; break;
      case What::best_player: l.text = cup ? 4915288 : 4915273; break;
      case What::top_scorer: l.text = 4915272; break;
      case What::top_assists: l.text = 4915271; break;
      case What::best_eleven: l.text = cup ? 4915285 : 4915280; break;
      case What::goals_rank: l.text = 4915286; break;
      case What::assists_rank: l.text = 4915287; break;
    }
    if (of_season && l.names == Names::nothing) l.names = Names::competition;
    if (of_season) l.season = years_of(n.date, calendar == 0 || calendar == 3);
    out.push_back(l);
  }
  return out;
}

std::vector<uint32_t> favourite_players(const World& w) {
  std::vector<uint32_t> out;
  for (const auto& d : w.history.diaries) if (d.registered) out.push_back(d.player);
  return out;
}

std::vector<OfferLine> offer_lines(const World& w, const CompetitionTables& t, bool national) {
  constexpr uint32_t kAsked = 1900578, kReceived = 1901202, kRenewal = 1901250, kPlanned = 1901207, kOnHold = 1900773;
  constexpr std::array<uint32_t, 5> kAreas{6684815, 6684799, 6684925, 6684825, 6684801};
  const ManagerOffers& o = w.manager_offers;
  const ManagerView me = manager_view(w);
  const uint32_t present = national ? me.nation : me.club, chosen = national ? o.chosen_nation : o.chosen_club;
  std::vector<OfferLine> out;
  const auto add = [&](uint32_t team, uint32_t until) {
    OfferLine l{.team = team, .asked = !until, .chosen = until && team == chosen, .own = team == present, .until = until};
    l.status = l.asked ? kAsked : l.chosen ? kPlanned : chosen != kNoTeam ? kOnHold : l.own && !national ? kRenewal : kReceived;
    if (national) {
      const Team* record = w.team_of(team);
      if (record && record->kind >= 0 && size_t(record->kind) < kAreas.size()) l.area = kAreas[size_t(record->kind)];
    } else {
      l.league = first_league_regulation(w, team);
      l.outlook = league_outlook(w, t, l.league, team);
    }
    out.push_back(l);
  };
  if (!national && o.request) add(o.request->club, 0);
  for (const PostOffer& p : national ? o.nations : o.clubs) add(p.team, p.answer_by);
  return out;
}

}  // namespace pes::ml::view
