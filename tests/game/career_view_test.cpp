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
#include <utility>
#include <vector>

#include "ml/career_formations.h"
#include "ml/career_view.h"
#include "ml/club_view.h"
#include "ml/competition_view.h"
#include "ml/game_plan.h"
#include "ml/match_exchange.h"
#include "ml/messages.h"
#include "ml/negotiation_view.h"
#include "ml/player_actions.h"
#include "ml/player_card.h"
#include "ml/world_save.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"

using namespace pes::ml;

static int bad = 0, placed = 0;   // placed: careers in which the manager's league has ended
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
    if (const auto place = view::manager_view(w).place) {
      const auto rows = view::table_view(w, league).rows;
      expect(std::any_of(rows.begin(), rows.end(), [&](const auto& r) { return r.team == w.manager_club && r.place == *place; }), at + "the manager's place in his league");
      ++placed;
    }
    // The club's pages: its competitions, and what its players did in them; a match counts once in all and once in the part it belongs to.
    const auto own = view::own_competitions(w);
    expect(std::find(own.begin(), own.end(), view::ListedCompetition{league, false}) != own.end(), at + "the league is among the club's competitions");
    for (const auto& c : own) expect(listed.count({c.competition, c.whole}) == 1, at + "own competition " + std::to_string(c.competition));
    const auto results = view::player_results(w, t, w.user_team()->handle);
    expect(results.size() >= 3 && !results[0].competition, at + "results by competition");
    for (size_t i = 0; i < results[0].rows.size(); ++i) {
      const auto& all = results[0].rows[i];
      const auto f = view::season_figures(w, t, w.manager_club, all.player);
      expect(all.matches == f.matches && all.goals == f.goals && all.assists == f.assists, at + "all results of player " + std::to_string(all.player));
      int most = 0, sum = 0;
      for (size_t k = 1; k < results.size(); ++k) most = std::max(most, results[k].rows[i].matches), sum += results[k].rows[i].matches;
      expect(most <= all.matches && sum >= all.matches, at + "results by competition of player " + std::to_string(all.player));
    }
    for (size_t k = 1; k < results.size(); ++k)
      for (size_t o = 1; o < k; ++o) expect(results[k].competition != results[o].competition, at + "two pages for one competition");
    const auto& roster = w.team_of(w.manager_club)->roster;
    const auto in_squad = [&](uint32_t p) { return std::find(roster.begin(), roster.end(), p) != roster.end(); };
    for (const auto& c : view::called_up(w)) expect(in_squad(c.player) && w.team_of(c.nation)->national, at + "called up");
    for (const uint32_t p : view::absent_players(w)) expect(in_squad(p), at + "absent");
    for (const auto& m : view::movements(w, t)) expect(m.kind == view::Movement::Kind::lent || m.kind == view::Movement::Kind::joined || in_squad(m.player), at + "movement");
    std::printf("%s%zu own competitions, %zu pages of results, %zu called up, %zu absent, %zu movements\n", at.c_str(), own.size(), results.size(), view::called_up(w).size(),
                view::absent_players(w).size(), view::movements(w, t).size());
    // "Team Role List": everyone with a role stands under it once, the best first; who is in line for one has another role of a lower kind.
    size_t with_role = 0, in_line = 0;
    for (const int role : view::kRoleOrder) {
      const auto r = view::team_role(w, t, role);
      const std::string which = at + "team role " + std::to_string(role);
      expect(r.stars >= 1 && r.stars <= 5, which + ": stars");
      const bool any = role == 1 || role == 2 || role == 13 || role == 18 || role == 19;   // the game's table asks nothing of these
      expect(std::ranges::any_of(r.personality, [](const auto& scale) { return scale[0] || scale[1]; }) != any, which + ": personality");
      const auto rating = [&](uint32_t p) { return view::player_view(w, t.development, p).rating; };
      for (size_t i = 0; i < r.holders.size(); ++i) {
        const auto& h = r.holders[i];
        expect(in_squad(h.player) && w.dev[h.player].phase == role && h.level >= 0 && h.level <= 3, which + ": holder");
        expect(!i || rating(r.holders[i - 1].player) >= rating(h.player), which + ": order of the holders");
      }
      for (const uint32_t p : r.candidates) expect(in_squad(p) && w.dev[p].phase != role && role != 2, which + ": candidate");
      with_role += r.holders.size(), in_line += r.candidates.size();
    }
    expect(with_role == size_t(std::ranges::count_if(roster, [&](uint32_t p) { return w.dev[p].phase > 0 && w.dev[p].phase < 23; })), at + "players with a role");
    std::printf("%s%zu of %zu players with a team role, %zu in line for one\n", at.c_str(), with_role, roster.size(), in_line);
    // The page of negotiations: what the squad did this season is no more than what the club's matches hold, and one player's grade is a mark of a match.
    int scored = 0, by_club = 0;
    for (const uint32_t p : w.team_of(w.manager_club)->roster) {
      const auto f = view::season_figures(w, t, w.manager_club, p);
      scored += f.goals;
      expect(f.matches >= 0 && f.grade >= 0 && f.grade <= 10 && (f.matches || (!f.goals && !f.assists && f.grade == 0)), at + "season of player " + std::to_string(p));
    }
    for (const Match& m : w.matches)
      if (m.home == w.manager_club || m.away == w.manager_club) for (const auto& e : m.result[m.home == w.manager_club ? 0 : 1]) by_club += e.goals;
    expect(scored > 0 && scored <= by_club, at + "goals of the squad: " + std::to_string(scored) + " of " + std::to_string(by_club));
    {   // the same for every other club: the goals of its men come from its own matches
      int clubs = 0;
      for (const Team& other : w.teams) {
        if (other.national || other.handle == w.manager_club || other.roster.empty()) continue;
        int theirs = 0, held = 0;
        for (const uint32_t p : other.roster) theirs += view::season_figures(w, t, other.handle, p).goals;
        for (const Match& m : w.matches) if (m.home == other.handle || m.away == other.handle) for (const auto& e : m.result[m.home == other.handle ? 0 : 1]) held += e.goals;
        expect(theirs <= held, at + "goals of club " + std::to_string(other.handle));
        clubs += theirs > 0;
        if (clubs >= 40) break;
      }
      expect(clubs >= 40, at + "clubs whose players have goals: " + std::to_string(clubs));
    }
{   // the lists of the negotiations
      using L = view::NegotiationList;
      const auto mine = view::negotiation_players(w, L::my_team);
      const auto& squad = w.user_team()->roster;
      const auto lent = view::lent_view(w);
      const auto borrowed = std::count_if(squad.begin(), squad.end(), [&](uint32_t p) { return on_loan(w.players[p]); });
      expect(mine.size() == squad.size() - size_t(borrowed) + lent.size() && std::set<uint32_t>(mine.begin(), mine.end()).size() == mine.size() && mine.front() == squad[w.user_team()->slots[0]], at + "My Team");
      for (size_t i = 0; i < lent.size(); ++i) expect(mine[mine.size() - lent.size() + i] == lent[i].player, at + "the lent players come last");
      const auto others = view::negotiation_players(w, L::other_teams);
      expect(std::is_sorted(others.begin(), others.end()) && std::adjacent_find(others.begin(), others.end()) == others.end(), at + "Other Teams");
      for (const uint32_t p : view::negotiation_players(w, L::youth)) expect(in_youth_pool(w.players[p]), at + "a youth player");
    }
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
      expect((r.ties.front().teams[0] == m.home || r.ties.front().teams[1] == m.home) && (r.title.text != 0 || super_cup || words->second.type == 4 || words->second.kind == 103), at + "round of match " + std::to_string(m.record));
      size_t told = 0, over = 0;
      for (const view::TieView& t : r.ties) told += t.legs.size();
      for (const Match& x : w.matches) over += x.reg == m.reg && x.round == m.round && (x.played || x.recorded) && day_number(x.date) <= day_number(m.date);
      expect(told == over, at + "round of match " + std::to_string(m.record) + ": " + std::to_string(told) + " results against " + std::to_string(over));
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
      // A manager who has his eleven chosen for him (Support Settings, filmed as setting 2 in one of these captures) gets a new one; the repair is what the others get.
      World v = w;
      Team* own = v.team_of(w.manager_club);
      const uint8_t chosen = std::exchange(own->tactics.support.lineup, uint8_t{0});
      const auto s = match_setup(v, t.development, *m, 1);
      if (chosen) {
        World x = v;
        Team& team = *x.team_of(own->handle);
        team.tactics.support.lineup = chosen;
        const auto y = match_setup(x, t.development, *m, 1);
        choose_team_lineup(x, team, t.development.rating, lineup_cap(x, *m), true);
        expect(view::team_view(x, team.handle).places == y.sides[y.sides[0].managed ? 0 : 1].places, at + "the setup and the chosen eleven alike");
      }
      std::printf("%shis eleven is chosen by setting %d\n", at.c_str(), chosen);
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
      expect(his.places == view::team_view(v, his.team).places, at + "the repair changed a line-up of the game");
      {  // A changed game plan, saved and loaded, is the one the match gets (UI-5).
        World x = v;
        Team plan = *x.team_of(his.team);
        expect(plan::choose_style(plan.tactics.blocks[0], 2) && plan::set_joins(plan, 0, plan.slots[5]) && plan::set_captain(plan, plan.slots[6]) &&
                   plan::exchange_places(plan.tactics.blocks[0], 0, 7, 8), at + "a changed plan");
        plan.tactics.support.substitutions = 2;
        plan.tactics.support.offside_trap = 1;
        expect(set_game_plan(x, plan), at + "the plan is taken");
        const auto y = match_setup(load_world(save_career(x)).world, t.development, *m, 1).sides[s.sides[0].managed ? 0 : 1];
        expect(y.tactics == plan.tactics.blocks && y.formation == plan.tactics.positions() && y.support == plan.tactics.support && y.joins[0] == y.places[5] &&
                   y.captain == y.places[6] && y.places == his.places, at + "the changed plan in the setup");
      }
      for (size_t hurt = 0; hurt < 11; ++hurt) {
        World x = v;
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
  // The menu of a player: what is offered at each state of the talks (0x140B52380, 0x140B52770, 0x140B52990, 0x140B52DA0, 0x140B51ED0).
  {
    using L = view::NegotiationList;
    using A = view::PlayerAction;
    using List = std::vector<A>;
    struct Of { int tracker = -1; std::vector<std::pair<int, int>> rounds; int entry = 0; uint32_t w13c = 0, f14a = 0; int32_t fee = 50; bool window = true; int phase = 0; int loan = 0; uint32_t hours = 0; bool deadline = false; };
    const auto career = [](const Of& c) {   // loan: 1 borrowed without an option to buy, 2 with it, 3 with it used, 4 lent out with it used
      World x;
      x.players.resize(1), x.dev.resize(1), x.teams.resize(1);
      x.date = make_date(2021, 1, 10);
      x.teams[0].handle = x.manager_club = 174u << 14, x.teams[0].user = true;
      if (c.loan != 4) x.teams[0].roster = {0};
      x.players[0].w13c = c.w13c, x.players[0].f14a = c.f14a | (c.loan ? 1u : 0u), x.dev[0].phase = c.phase;
      x.contract_gate = c.window, x.deals.entries_known = true, x.deadline_hours = c.hours, x.deadline_started = c.deadline;
      if (c.entry) x.deals.entry_state[0] = uint8_t(c.entry);
      const auto contract = [&](uint8_t kind, int status) {
        Contract k;
        k.id = uint16_t(5 + x.deals.station.contracts.size()), k.kind = kind, k.status = uint8_t(status), k.player = 0, k.subject = 0, k.fee = k.fee_first = c.fee;
        x.deals.station.contracts.push_back(k);
        return k.id;
      };
      if (c.tracker >= 0) {
        Negotiation n;
        for (const auto& [status, whose] : c.rounds) { Round one; one.contract = contract(c.tracker == 2 ? kContractPlayer : kContractTeam, status), one.kind = uint8_t(whose); n.rounds.push_back(one); }
        x.deals.lists[size_t(c.tracker)].push_back({{n}});
      }
      if (c.loan) {
        const uint16_t id = contract(kContractTeam, 5);
        Contract& k = x.deals.station.contracts.back();
        k.loan_date = make_date(2021, 7, 1), k.serial = 1;
        if (c.loan > 1) k.buyout.emplace().byte_10 = c.loan > 2;
        (c.loan == 4 ? x.deals.loaned_out : x.deals.loaned_in).push_back({id, 1});
      }
      return x;
    };
    const auto check = [&](const std::string& what, L list, const Of& c, const List& renewal, const List& transfer, const List& management) {
      const auto a = view::player_actions(career(c), t, list, 0);
      expect(a && a->renewal == renewal && a->transfer == transfer && a->management == management, "menu: " + what);
    };
    const List all{A::list, A::transfer_policy, A::release}, kept{A::list, A::transfer_policy}, one{A::list}, young{A::list, A::loan_list}, answers{A::accept, A::renegotiate, A::end_talks};
    check("nobody talks", L::my_team, {}, {A::renew}, {}, all);
    check("the last season of a listed player", L::my_team, {.w13c = 1u << 26 | 1u << 25}, {A::renew}, {}, {A::unlist, A::release});
    expect(!view::player_actions(career({.window = false}), t, L::my_team, 0), "without a calendar the menu is not known");

    // The lists that only show players: one menu without groups.
    using K = view::PlayerListKind;
    const auto listed = [&](const std::string& what, K kind, World x, const List& entries) { expect(view::list_actions(x, kind, 0) == entries, "menu of a list: " + what); };
    const auto elsewhere = [&](uint32_t team) { World x = career({}); x.players[0].team0 = team; x.teams[0].roster.clear(); return x; };
    World own = career({}); own.players[0].team0 = own.manager_club;
    const World other = elsewhere(300u << 14);
    listed("the squad", K::squad, own, {A::list, A::nickname, A::compare, A::end_comparison});
    listed("another club's player", K::found, other, {A::start_talks, A::borrow_year, A::borrow_half, A::list, A::compare, A::end_comparison});
    listed("the club's own player", K::listed, own, {A::list, A::compare, A::end_comparison});
    World marked = other; marked.players[0].id30 = 1; set_watched(marked.players[0], true);
    listed("a marked player with a role", K::listed, [&] { World x = marked; x.dev[0].phase = 2; return x; }(),
           {A::start_talks, A::borrow_year, A::borrow_half, A::unlist, A::team_role, A::compare, A::end_comparison});
    expect(view::listed_players(marked) == std::vector<uint32_t>{0} && view::listed_players(other).empty(), "Listed Players are the marked ones");
    check("a player with a role", L::my_team, {.phase = 3}, {A::renew}, {}, {A::list, A::team_role, A::transfer_policy, A::release});
    check("a renewal on hold", L::my_team, {.entry = 2}, {A::refuse_renewal, A::renew}, {}, all);
    check("no renewal", L::my_team, {.entry = 3}, {}, {}, all);
    check("a renewal offered", L::my_team, {.tracker = 2, .rounds = {{1, 1}}}, {A::end_renewal}, {}, all);
    check("a renewal answered", L::my_team, {.tracker = 2, .rounds = {{1, 1}, {1, 2}}}, {A::accept_renewal, A::renegotiate_renewal, A::end_renewal}, {}, all);
    check("a renewal he asked for", L::my_team, {.tracker = 2, .rounds = {{1, 1}, {3, 2}}, .entry = 1}, {A::accept_renewal, A::renegotiate_renewal, A::refuse_renewal}, {}, all);
    check("a renewal refused", L::my_team, {.tracker = 2, .rounds = {{2, 1}}}, {}, {}, all);
    check("a bid", L::my_team, {.tracker = 1, .rounds = {{1, 1}}}, {A::renew}, answers, all);
    check("a bid answered", L::my_team, {.tracker = 1, .rounds = {{1, 1}, {1, 2}}}, {A::renew}, {A::keep_offer}, all);
    check("a sale agreed", L::my_team, {.tracker = 1, .rounds = {{4, 1}}}, {}, {}, one);
    check("a bid of nothing as his contract runs out", L::my_team, {.tracker = 1, .rounds = {{1, 1}}, .entry = 3, .fee = 0}, {}, {A::accept}, kept);
    check("lent out, bought there", L::my_team, {.loan = 4}, {A::renew}, {A::receive_fee}, one);
    check("our offer", L::other_teams, {.tracker = 0, .rounds = {{1, 1}}}, {}, {A::end_talks}, one);
    check("their answer", L::other_teams, {.tracker = 0, .rounds = {{1, 1}, {3, 2}}}, {}, answers, one);
    check("their answer after the last hour", L::other_teams, {.tracker = 0, .rounds = {{1, 1}, {3, 2}}, .deadline = true}, {}, {A::accept, A::end_talks}, one);
    check("borrowed", L::other_teams, {.loan = 1}, {}, {A::start_talks}, one);
    check("borrowed with an option", L::other_teams, {.loan = 2}, {}, {A::exercise_option}, one);
    check("borrowed, the option used", L::other_teams, {.loan = 3}, {}, {}, one);
    check("a youth player", L::youth, {}, {}, {A::sign_youth}, young);
    check("a youth player on the loan list", L::youth, {.f14a = 4}, {}, {A::sign_youth}, {A::list, A::unloan_list});
    check("a bid for a youth player", L::youth, {.tracker = 1, .rounds = {{1, 1}}}, {}, {A::accept, A::renegotiate, A::end_talks, A::sign_youth}, young);
    check("a youth player signed", L::youth, {.tracker = 0, .rounds = {{4, 1}}}, {}, {}, young);

    const World talking = career({.tracker = 0, .rounds = {{4, 1}}});
    expect(view::negotiation_players(talking, L::other_teams) == std::vector<uint32_t>{0} && view::talks_slot(talking, 0, 0) == 0u && !view::talks_slot(talking, 1, 0), "an agreed move waits for its day");
    World done = talking;
    done.deals.station.contracts[0].status_date = done.date;
    expect(view::negotiation_players(done, L::other_teams).empty(), "a move of today is done");
  }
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
  const view::RoleEffects legend = view::role_effects(14), rookie = view::role_effects(2);   // rows of the original's table
  expect(legend.basic.size() == 4 && legend.basic[0].strength == 18154278 && legend.basic[1].text == 18154276 && legend.special.size() == 3 &&
             rookie.basic.empty() && rookie.special.size() == 2 && view::role_effects(0).special.empty() && view::role_effects(23).basic.empty(),
         "the effects of a role");
  std::printf("%d careers with a final place in the league\n", placed);
  std::printf(bad ? "%d failures\n" : "ok\n", bad);
  return bad != 0;
}
