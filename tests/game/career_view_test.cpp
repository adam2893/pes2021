// The read-only views of a career (ml/career_view.h) and what passes between it and a match (ml/match_exchange.h) on captured careers: a view says what
// the record says; the report of every recorded match, stored again, gives the same record; the setup of the manager's next match is complete.
// Skips (77) without PES_DATA / PES_PRIVATE.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <set>
#include <string>
#include <tuple>
#include <vector>

#include "ml/career_formations.h"
#include "ml/career_view.h"
#include "ml/competition_view.h"
#include "ml/match_exchange.h"
#include "ml/messages.h"
#include "ml/negotiation_view.h"
#include "ml/player_card.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"

using namespace pes::ml;

static int bad = 0;
static void expect(bool ok, const std::string& what) {
  if (!ok && ++bad < 20) std::printf("FAIL %s\n", what.c_str());
}

int main() {
  const char *data = std::getenv("PES_DATA"), *priv = std::getenv("PES_PRIVATE");
  if (!data || !priv) return 77;
  const MlTables t = pes::platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  expect(!view::day_of(kDateInvalid) && !view::day_of(0) && view::day_of(make_date(2022, 6, 29)) == view::Day{2022, 6, 29}, "days");
  for (const char* file : {"probe42/edit42_4.bin", "probe51/edit51_8.bin", "s1e/cap/r3_20230124.bin"}) {
    std::ifstream f(std::string(priv) + "/" + file, std::ios::binary);
    const std::vector<uint8_t> e{std::istreambuf_iterator<char>(f), {}};
    const World w = pes::platform::load_ml_world(e);
    const std::string at = std::string(file) + ": ";

    size_t players = 0;
    for (uint32_t i = 0; i < w.players.size(); i += 37) {
      if (!view::exists(w, i)) continue;
      ++players;
      const view::PlayerView v = view::player_view(w, t.development, i);
      const Player& p = w.players[i];
      expect(v.id == p.id30 && v.team == p.team0 && v.salary == p.wage && v.loan.has_value() == on_loan(p) && v.contract_until == view::day_of(contract_date(p)) &&
                 v.field(view::Field::Speed) == w.dev[i].f[33] && int(v.position) == w.dev[i].f[0],
             at + "player " + std::to_string(i));
    }
    const view::TeamView club = view::team_view(w, w.manager_club);
    expect(club.managed && !club.national && !club.squad.empty() && view::team_with_id(w, club.id) == w.manager_club, at + "club");
    expect(view::squad_view(w, t.development, w.manager_club).size() == club.squad.size(), at + "squad");

    // The cards of the squad: every player once, the eleven first, every value in its range; every order holds, both ways, and equal players follow by rating.
    const auto cards = view::squad_cards(w, t, w.manager_club);
    expect(cards.size() == club.squad.size() && !cards.empty(), at + "cards");
    for (size_t i = 0; i < std::min<size_t>(11, cards.size()); ++i)
      expect(cards[i].player.player == w.team_of(w.manager_club)->roster[w.team_of(w.manager_club)->slots[i]], at + "the eleven come first");
    for (const auto& c : cards) {
      const auto within = [](const auto& values, int least, int most) { return std::all_of(values.begin(), values.end(), [&](int v) { return v >= least && v <= most; }); };
      expect(within(c.positions, 0, 2) && within(c.mastery, 0, view::kMostProgress) && within(c.progress, 0, view::kMostProgress) && within(c.personality, -100, 100) &&
                 within(view::ability_graph(t.development, c.player), 0, 100) && c.impact >= 0 && c.impact <= view::kMostImpact && c.role_level >= 0 && c.role_level <= 3 &&
                 c.positions[size_t(c.player.position)] == 2 && c.playing_style && c.role,
             at + "card of player " + std::to_string(c.player.player));
    }
    const auto name = [&](uint32_t p) { return std::to_string(p % 7); };
    for (const bool up : {false, true}) {
      auto list = cards;
      view::sort_squad(list, view::SquadOrder::position, up, name);
      for (size_t i = 1; i < list.size(); ++i) {
        const auto &a = list[i - 1].player, &b = list[i].player;
        expect(a.position != b.position ? (a.position < b.position) == up : a.rating != b.rating ? a.rating > b.rating : a.player < b.player, at + "order by position");
      }
      view::sort_squad(list, view::SquadOrder::name, up, name);
      for (size_t i = 1; i < list.size(); ++i) expect(up ? name(list[i - 1].player.player) <= name(list[i].player.player) : name(list[i - 1].player.player) >= name(list[i].player.player), at + "order by name");
      expect(list.size() == cards.size(), at + "nobody is lost");
    }

    // Competitions: each stands once in a category, has clubs of this career, and the table of the manager's league is found through its page.
    std::set<std::pair<int, bool>> listed;
    size_t tables = 0;
    for (const int category : view::competition_categories(w)) {
      const auto name = view::category_name(category);
      expect((name.text != 0) != (name.country != 0), at + "name of category " + std::to_string(category));
      const auto list = view::competitions_of(w, category);
      expect(!list.empty(), at + "an empty category " + std::to_string(category));
      for (const auto& c : list) {
        expect(listed.emplace(c.competition, c.whole).second, at + "listed twice: " + std::to_string(c.competition));
        const auto teams = view::competition_teams(w, c);
        for (const uint32_t team : teams) expect(w.team_of(team) != nullptr, at + "a team of competition " + std::to_string(c.competition));
        const auto entries = view::competition_entries(w, t, c);
        for (const auto& e : entries) {
          expect(e.text != 0, at + "an entry without a text");
          if (e.page != view::CompetitionPage::rankings || !e.available) continue;
          const int reg = view::ranking_of(w, c);
          const auto table = view::table_view(w, reg).rows;
          expect(reg >= 0 && !table.empty(), at + "the table of " + std::to_string(c.competition));
          int scored = 0, won = 0;
          bool begun = false;
          for (size_t i = 0; i < table.size(); ++i) {
            const auto& r = table[i];
            scored += r.goals_for - r.goals_against, won += r.wins - r.losses, begun = begun || r.played;
            expect(r.played == r.wins + r.draws + r.losses && (!i || !r.place || table[i - 1].place <= r.place), at + "a row of the table of " + std::to_string(c.competition));
          }
          for (const auto& r : table) expect(begun == (r.place > 0), at + "places in the table of " + std::to_string(c.competition));
          if (view::manager_view(w).league == reg) expect(scored == 0 && won == 0, at + "goals and wins of the manager's league");
          ++tables;
        }
      }
    }
    const int league = *view::manager_view(w).league;
    // The page of negotiations: what the squad did this season is no more than what the club's matches hold, and one player's grade is a mark of a match.
    int scored = 0, by_club = 0;
    for (const uint32_t p : w.team_of(w.manager_club)->roster) {
      const auto f = view::season_figures(w, t, p);
      scored += f.goals;
      expect(f.matches >= 0 && f.grade >= 0 && f.grade <= 10 && (f.matches || (!f.goals && !f.assists && f.grade == 0)), at + "season of player " + std::to_string(p));
    }
    for (const Match& m : w.matches)
      if (m.home == w.manager_club || m.away == w.manager_club) for (const auto& e : m.result[m.home == w.manager_club ? 0 : 1]) by_club += e.goals;
    expect(scored > 0 && scored <= by_club, at + "goals of the squad: " + std::to_string(scored) + " of " + std::to_string(by_club));
    for (const uint32_t p : view::youth_players(w)) expect(in_youth_pool(w.players[p]) && w.players[p].team0 == w.manager_club, at + "a youth player");
    expect(tables > 10 && listed.contains({league, false}) != listed.contains({league, true}), at + "the manager's league");

    // Rounds: every match of a competition has a title, a league's round holds each club once, and the table of its evening counts what was played by then.
    size_t rounds = 0;
    for (size_t i = 0; i < w.matches.size(); i += 53) {
      const Match& m = w.matches[i];
      const view::RoundView r = view::round_view(w, m.record);
      const auto words = w.reg_words.find(m.reg);
      if (words == w.reg_words.end()) continue;
      ++rounds;
      const bool super_cup = words->second.period() == 3 || words->second.period() == 31;
      expect(r.matches.front().match == m.record && (r.title.text != 0 || super_cup || words->second.type == 4 || words->second.kind == 103), at + "round of match " + std::to_string(m.record));
      for (const view::MatchView& other : r.matches) expect(!other.over || other.day <= r.matches.front().day, at + "a later result in the round of match " + std::to_string(m.record));
      if (words->second.type != 1) continue;
      int played = 0, by_then = 0;
      for (const auto& row : r.table.rows) played += row.played;
      for (const Match& x : w.matches) by_then += x.reg == m.reg && (x.played || x.recorded) && day_number(x.date) <= day_number(m.date);
      expect(played == 2 * by_then, at + "table of match " + std::to_string(m.record) + ": " + std::to_string(played) + " against 2 x " + std::to_string(by_then));
    }
    expect(rounds > 20, at + "rounds looked at: " + std::to_string(rounds));

    size_t reports = 0, elevens = 0;
    for (const Match& m : w.matches) {
      if (!m.has_result) continue;
      ++reports;
      Match again = m;
      again.lineup[0].clear(), again.lineup[1].clear(), again.result = {}, again.home_goals = again.away_goals = -1, again.has_result = false;
      store_report(w, again, match_report(m));
      const bool eleven = !m.lineup[0].empty() || !m.lineup[1].empty();  // a capture is loaded with the line-ups of the manager's matches only
      elevens += eleven;
      expect(again.result == m.result && (!eleven || (again.lineup[0] == m.lineup[0] && again.lineup[1] == m.lineup[1])) && again.home_goals == m.home_goals && again.away_goals == m.away_goals &&
                 again.has_result,
             at + "report of match " + std::to_string(m.record));
    }
    const auto ahead = view::manager_matches(w, false);
    expect(!ahead.empty(), at + "matches to come");
    size_t starters = 0;
    if (!ahead.empty()) {
      const auto m = std::find_if(w.matches.begin(), w.matches.end(), [&](const Match& x) { return x.record == ahead[0].match; });
      const auto s = match_setup(w, t.development, *m, 1);
      for (const auto& side : s.sides) {
        for (size_t k = 0; k < 11; ++k) starters += side.places[k] >= 0 && size_t(side.places[k]) < side.squad.size();
        expect(side.captain >= 0 && size_t(side.captain) < side.squad.size(), at + "captain");
        for (const auto& p : side.squad) expect(p.id != 0 && p.fitness >= 0 && p.fitness <= 100 && p.form >= 0 && p.form <= 4, at + "player of the setup");
      }
      expect(starters == 22, at + "elevens of the setup");
      expect(s.sides[0].managed != s.sides[1].managed, at + "the manager's side");

      // The repair of his line-up on the day of a match: the captured one, already repaired by the game, stays as it is; a starter who is injured is replaced,
      // the ten others keep their places, and once he is back he stays on the bench.
      const auto& his = s.sides[s.sides[0].managed ? 0 : 1];
      expect(his.places == view::team_view(w, his.team).places, at + "the repair changed a line-up of the game");
      for (size_t hurt = 0; hurt < 11; ++hurt) {
        World x = w;
        Team& team = *x.team_of(his.team);
        const uint8_t man = team.slots[hurt];
        x.players[team.roster[man]].days_out = 8;
        const auto y = match_setup(x, t.development, *m, 1);
        const auto& places = y.sides[s.sides[0].managed ? 0 : 1].places;
        for (size_t k = 0; k < 11; ++k) expect((places[k] == his.places[k]) == (k != hurt) && places[k] != man && places[k] >= 0, at + "place " + std::to_string(k) + " with an injured man in place " + std::to_string(hurt));
        repair_team_lineup(x, team, t.development.rating);
        expect(view::team_view(x, his.team).places == places, at + "the setup and the career repair alike");
        x.players[team.roster[man]].days_out = 0;
        expect(match_setup(x, t.development, *m, 1).sides[s.sides[0].managed ? 0 : 1].places == places, at + "back from his injury he takes his place again");
      }
    }
    std::printf("%s%zu players, %zu reports (%zu with line-ups), %zu starters\n", at.c_str(), players, reports, elevens, starters);
    expect(players > 100 && reports > 100 && elevens > 10, at + "too little to compare");
  }
  // What the manager has left unanswered: talks with a club count before a renewal, and only what he could still say yes to.
  for (const auto& [kind, status, round, expected] : {std::tuple{view::TalkKind::Purchase, 3, 1, view::Unanswered::transfers}, {view::TalkKind::Purchase, 1, 2, view::Unanswered::transfers},
                                                     {view::TalkKind::Purchase, 1, 1, view::Unanswered::nothing}, {view::TalkKind::Sale, 2, 1, view::Unanswered::nothing},
                                                     {view::TalkKind::Sale, 1, 1, view::Unanswered::transfers}, {view::TalkKind::Purchase, 4, 1, view::Unanswered::nothing},
                                                     {view::TalkKind::Renewal, 1, 2, view::Unanswered::renewals}, {view::TalkKind::Renewal, 1, 1, view::Unanswered::nothing}}) {
    World x;
    x.players.resize(1);
    x.teams.resize(1);
    x.teams[0].handle = x.players[0].team0 = x.manager_club = 174u << 14;
    x.teams[0].user = true;   // his own player: the renewal of another club's counts for nothing
    Contract c;
    c.id = 5, c.status = uint8_t(status), c.kind = kind == view::TalkKind::Renewal ? kContractPlayer : kContractTeam;
    x.deals.station.contracts.push_back(c);
    Round last;
    last.contract = 5, last.kind = uint8_t(round);
    x.deals.lists[size_t(kind)].push_back({{{{last}}}});
    expect(view::unanswered_talks(x) == expected, "unanswered talks, kind " + std::to_string(int(kind)) + ", status " + std::to_string(status) + ", round " + std::to_string(round));
  }
  // The words the page of negotiations has for a player, and the clubs that turned to him: the first of the five leaves when the event's days are over.
  {
    World x;
    x.players.resize(1);
    x.date = make_date(2021, 1, 10);
    expect(view::renewal_plan(x, 0) == view::RenewalPlan::open && !view::held_terms(x, 0) && view::clubs_in_contact(x, 0).empty() && !view::transfer_policy(x, 0).all_refused, "a player nobody asked about");
    x.deals.entry_state[0] = 2, x.deals.offer_policy[0] = kOffersAboveValue;
    expect(view::renewal_plan(x, 0) == view::RenewalPlan::on_hold && view::transfer_policy(x, 0).open_to_high_offers && !view::transfer_policy(x, 0).all_refused, "a renewal on hold");
    x.deals.entry_state[0] = 3, x.deals.offer_policy[0] = kRefuseOffers;
    expect(view::renewal_plan(x, 0) == view::RenewalPlan::none && view::transfer_policy(x, 0).all_refused, "no renewal");
    PendingEvent e;
    e.param = 5, e.date = make_date(2021, 1, 5), e.clubs[0] = 11u << 14, e.clubs[2] = 12u << 14;
    x.player_events.pending.push_back(e);
    expect(view::clubs_in_contact(x, 0) == std::vector<uint32_t>{11u << 14, 12u << 14}, "clubs on the last day of an event");
    x.date = make_date(2021, 1, 11);
    expect(view::clubs_in_contact(x, 0) == std::vector<uint32_t>{12u << 14}, "clubs after the event");
  }
  // How talks stand: the manager's rounds are the odd ones of a purchase and the even ones of a sale.
  const auto state = [](size_t list, std::vector<std::pair<int, int>> rounds) {   // each the status of its contract and whose it is
    World x;
    x.players.resize(1);
    TrackerSlot slot;
    slot.negotiations.emplace_back();
    for (size_t i = 0; i < rounds.size(); ++i) {
      Contract c;
      c.id = uint32_t(5 + i), c.status = uint8_t(rounds[i].first), c.kind = kContractTeam, c.player = 0;
      x.deals.station.contracts.push_back(c);
      Round one;
      one.contract = c.id, one.kind = uint8_t(rounds[i].second);
      slot.negotiations[0].rounds.push_back(one);
    }
    x.deals.lists[list].push_back(slot);
    return talks_state(x, list, 0);
  };
  using S = TalksState;
  for (const auto& [list, rounds, expected] : std::vector<std::tuple<size_t, std::vector<std::pair<int, int>>, S>>{
           {0, {}, S::none}, {0, {{1, 1}}, S::sent}, {0, {{2, 1}}, S::refused}, {0, {{2, 1}, {1, 2}}, S::offered}, {0, {{2, 1}, {2, 2}, {1, 1}}, S::sent_again},
           {0, {{1, 1}, {1, 2}}, S::offered_again}, {0, {{3, 1}}, S::agreed}, {0, {{1, 1}, {3, 2}}, S::accepted}, {0, {{4, 1}}, S::agreed}, {1, {{1, 1}}, S::offered}, {1, {{2, 1}, {1, 2}}, S::sent_again}})
    expect(state(list, rounds) == expected, "talks in list " + std::to_string(list) + " after " + std::to_string(rounds.size()) + " rounds: " + std::to_string(int(state(list, rounds))));
  Match m;
  pes::match::Report r;
  r.players[0].push_back({.player = 7});
  const auto refused = [&] {
    try { store_report(World{}, m, r); } catch (const std::invalid_argument&) { return !m.has_result; }
    return false;
  };
  expect(refused(), "a report with an unknown player is refused");
  r = {};
  r.finished = false;
  expect(refused(), "a report of a match broken off is refused");
  r = {};
  r.goals = {.home = 1, .et_away = 1};
  r.goal_list = {{.minute = {45, 2}, .side = 0}};
  expect(refused(), "a list of goals that misses one is refused");
  r.goal_list->push_back({.minute = {101}, .side = 1, .own_goal = true});
  store_report(World{}, m, r);
  expect(m.has_result && m.home_goals == 1 && m.goals.et_away == 1, "a full list of goals is taken");
  std::printf(bad ? "%d failures\n" : "ok\n", bad);
  return bad != 0;
}
