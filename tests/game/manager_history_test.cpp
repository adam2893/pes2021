// The manager's career record against the game's own in captured careers (EditData +0x17B59E4 and +0x1798CA8): the results and titles of the running
// season found again from its matches, day by day, and the order of the squad's list, and the notes in
// the players' diaries (+0x1719B84). The dumps are of careers of one to four seasons and two clubs.
// The rules no capture shows (favourites, players who come and go) are tried on one of them. With a list of dumps as argument: only the comparison of those.
// Skips (77) without PES_DATA / PES_PRIVATE.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>

#include "ml/awards.h"
#include "ml/calendar.h"
#include "ml/date.h"
#include "ml/manager_history.h"
#include "ml/manager_view.h"
#include "ml/ml_day.h"
#include "ml/regulation_queries.h"
#include "ml/user_tracker.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"

using namespace pes::ml;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++fails; } } while (0)

namespace {

std::vector<uint8_t> slurp(const std::string& p) {
  std::ifstream f(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), {}};
}

struct Seen { int dumps = 0, results = 0, titles = 0, players = 0, notes = 0, moved = 0, gone = 0; };

void compare(const std::string& path, const MlTables& t, Seen& seen, bool verbose) {
  const auto e = slurp(path);
  if (e.empty()) { std::printf("FAIL: dump missing: %s\n", path.c_str()); ++fails; return; }
  World w = pes::platform::load_ml_world(e);
  ManagerHistory game = w.history;
  if (game.seasons.empty()) { std::printf("FAIL: no season in %s\n", path.c_str()); ++fails; return; }
  ++seen.dumps;
  const ManagerHistory::Season& now = game.seasons.back();
  const uint32_t today = w.date;
  const int day = w.day;
  w.history.seasons.back().results.clear();
  std::erase_if(w.history.titles, [&](const auto& x) { return !date_before(x.date, now.began); });
  const auto this_season = [&](const ManagerHistory::Note& n) { return n.competition >= 0 && !date_before(n.date, now.began); };
  for (auto& d : w.history.diaries) std::erase_if(d.notes, this_season);
  std::vector<Match*> played;   // of this season: taken back, and played again on their days
  for (Match& m : w.matches)
    if ((m.played || m.recorded) && !date_before(m.date, now.began)) played.push_back(&m);
  const std::vector<Match> results = [&] { std::vector<Match> out; for (const Match* m : played) out.push_back(*m); return out; }();
  for (Match* m : played) m->played = m->recorded = false;
  for (int d = day_number(now.began); d < day_number(today); ++d) {
    w.date = date_from_day_number(d);
    w.day = day_of_year(w.date);
    for (size_t i = 0; i < played.size(); ++i)
      if (played[i]->date == w.date) { played[i]->played = results[i].played; played[i]->recorded = results[i].recorded; }
    awards_day(w, t);
    history_day_ends(w);
  }
  w.date = today;
  w.day = day;
  const auto& mine = w.history.seasons.back().results;
  // A preparation tournament is filed anew for the next season before this one ends: its matches of this season are gone, and its result cannot be found again.
  ManagerHistory::Season found = now;
  std::erase_if(found.results, [&](const auto& r) { return std::ranges::none_of(played, [&](const Match* m) { return m->reg == r.competition; }); });
  seen.gone += int(now.results.size() - found.results.size());
  for (auto* h : {&w.history, &game}) for (auto& x : h->titles) x.fresh = false;   // the mark goes at the next stop: no part of the record
  bool same = mine.size() == found.results.size() && std::ranges::is_permutation(mine, found.results) && w.history.titles == game.titles;
  seen.results += int(now.results.size());
  seen.titles += int(std::ranges::count_if(game.titles, [&](const auto& x) { return !date_before(x.date, now.began); }));
  if (!same) ++fails;
  if (!same || verbose) {
    std::printf("%s %s: %08x\n", same ? "ok  " : "FAIL", path.c_str(), today);
    for (const auto& r : now.results) std::printf("  game   %3d wins %d place %d\n", r.competition, r.wins, r.place);
    for (const auto& r : mine) std::printf("  engine %3d wins %d place %d\n", r.competition, r.wins, r.place);
    for (const auto& r : game.titles) std::printf("  game   title %3d team %u %08x %d\n", r.competition, r.team, r.date, r.fresh);
    for (const auto& r : w.history.titles) std::printf("  engine title %3d team %u %08x %d\n", r.competition, r.team, r.date, r.fresh);
  }

  int shown = 0;
  for (size_t i = 0; i < game.diaries.size(); ++i) {
    const auto &theirs = game.diaries[i].notes, &ours = w.history.diaries[i].notes;
    using What = ManagerHistory::Note::What;   // who came or went this season was not in the squad all the time, and only today's squad is known
    if (std::ranges::any_of(theirs, [&](const auto& n) { return !date_before(n.date, now.began) && (n.what <= What::retired); })) { ++seen.moved; continue; }
    seen.notes += int(std::ranges::count_if(theirs, this_season));
    if (theirs.size() == ours.size() && std::ranges::is_permutation(theirs, ours)) continue;
    ++fails;
    if (++shown > 3) continue;
    std::printf("FAIL diary of %u in %s, %zu for %zu\n", game.diaries[i].player, path.c_str(), ours.size(), theirs.size());
    for (const auto* l : {&theirs, &ours})
      for (const auto& n : *l)
        if (const auto& other = l == &ours ? theirs : ours; std::ranges::find(other, n) == other.end())
          std::printf("  %s %08x what %d competition %d team %u number %d rank %d\n", l == &ours ? "engine" : "game  ", n.date, int(n.what), n.competition, n.team, n.number, n.rank);
  }

  history_day_reached(w, t.competitions);
  const auto& squad = w.history.seasons.back().squad;
  if (!calendar_has_event(w, 1, today) && !std::ranges::equal(squad, now.squad)) {
    ++fails;
    std::printf("FAIL squad of %s: %zu for %zu\n", path.c_str(), squad.size(), now.squad.size());
    for (size_t i = 0, shown = 0; i < std::min(squad.size(), now.squad.size()) && shown < 4; ++i)
      if (!(squad[i] == now.squad[i])) {
        ++shown;
        std::printf("  %zu: game %u fate %d prize %d, engine %u fate %d prize %d\n", i, now.squad[i].player, int(now.squad[i].fate), now.squad[i].prize, squad[i].player,
                    int(squad[i].fate), squad[i].prize);
      }
  }
  seen.players += int(squad.size());
}

// What no capture holds, on a captured career with an empty record: favourites, players who come and go, a run of wins, a change of club.
void rules(const std::string& path, const MlTables& t) {
  using Fate = ManagerHistory::Fate;
  using What = ManagerHistory::Note::What;
  World w = pes::platform::load_ml_world(slurp(path));
  w.history = {};
  const std::vector<uint32_t> squad = w.user_team()->roster;
  const uint32_t club = w.manager_club, other = w.teams[0].handle == club ? w.teams[1].handle : w.teams[0].handle;
  const auto stranger = [&] { for (uint32_t p = 1;; ++p) if (w.players[p].id30 && std::ranges::find(squad, p) == squad.end()) return p; }();
  const auto notes = [&](uint32_t p) {
    std::vector<What> out;
    for (const auto& d : w.history.diaries) if (d.player == p) for (const auto& n : d.notes) out.push_back(n.what);
    return out;
  };
  const auto next_day = [&] { w.date = date_from_day_number(day_number(w.date) + 1); w.day = day_of_year(w.date); history_day_reached(w, t.competitions); };

  CHECK(!tick_favourite(w, stranger));
  for (size_t i = 0; i < kMostFavourites; ++i) CHECK(tick_favourite(w, squad[i]));
  CHECK(!tick_favourite(w, squad[kMostFavourites]));          // a twelfth
  CHECK(tick_favourite(w, squad[0]) && !favourite_ticked(w, squad[0]));   // the tick taken back
  CHECK(tick_favourite(w, squad[kMostFavourites]) && !favourite_registered(w, squad[1]));
  next_day();
  CHECK(favourite_registered(w, squad[1]) && !tick_favourite(w, squad[1]) && notes(squad[1]) == std::vector{What::registered});
  CHECK(std::ranges::count(w.messages, 0x3Au, &World::Message::id) == int(kMostFavourites));
  CHECK(w.history.seasons.size() == 1 && w.history.seasons[0].in_a_row == 1 && w.history.seasons[0].squad.size() >= squad.size());

  const auto fate = [&](uint32_t p) { return std::ranges::find(w.history.seasons.back().squad, p, &ManagerHistory::Member::player)->fate; };
  const auto leaves = [&](uint8_t type, uint32_t p, uint32_t to) {
    std::erase(w.team_of(club)->roster, p);
    history_player_moved(w, {type, p, club, to});
  };
  leaves(0, squad[1], other);                                 // a favourite is kept with his diary
  CHECK(favourite_registered(w, squad[1]) && notes(squad[1]) == (std::vector{What::registered, What::left, What::signed_for}) && fate(squad[1]) == Fate::left);
  forget_favourite(w, squad[1]);
  CHECK(!favourite_ticked(w, squad[1]) && notes(squad[1]).empty());
  leaves(1, squad[20], other);                                // any other player's diary goes with him
  CHECK(notes(squad[20]).empty() && fate(squad[20]) == Fate::on_loan);
  leaves(4, squad[21], 0xFFFFFFFFu);
  leaves(5, squad[22], 0xFFFFFFFFu);
  leaves(6, squad[23], 0xFFFFFFFFu);
  CHECK(fate(squad[21]) == Fate::contract_over && fate(squad[22]) == Fate::retired && fate(squad[23]) == Fate::released);
  w.team_of(club)->roster.push_back(stranger);
  history_player_moved(w, {0, stranger, other, club});
  CHECK(fate(stranger) == Fate::joined && notes(stranger) == (std::vector{What::left, What::signed_for}));

  history_role_changed(w, stranger, 10);
  CHECK(notes(stranger).back() == What::role);
  w.manager_club = other;
  next_day();
  CHECK(w.history.seasons.size() == 2 && w.history.seasons[1].club == other && w.history.seasons[1].in_a_row == 1);
  CHECK(notes(stranger).empty() && favourite_registered(w, squad[2]));
}

// The pages "Past Glories" and "Results and Squad List" of a captured career on the day (29 August 2022) and with the content the running original showed.
void pages(const std::string& path, const MlTables& t) {
  constexpr uint32_t kBestEleven = 39321639, kBestPlayer = 4915273, kTopAssists = 4915271, kTopScorer = 4915272, kJoined = 1704044;
  const World w = pes::platform::load_ml_world(slurp(path));
  const auto glories = view::past_glories(w, t.competitions);
  std::vector<int> order;
  for (const auto& g : glories) order.push_back(g.competition);
  CHECK(order == (std::vector{1, 4, 7, 17, 23, 86}));   // International Cup, European Championship and Super Cup, English League, Cup and Super Cup
  const auto won = [&](size_t i, std::vector<int> years) { return std::ranges::equal(glories.at(i).seasons, years, {}, &view::SeasonYears::first) && glories[i].seasons[0].two; };
  CHECK(won(0, {2020, 2021}) && won(1, {2020, 2021}) && won(2, {2020, 2022}) && won(3, {2020, 2021}) && won(4, {2020, 2021}) && won(5, {2020, 2021, 2022}));

  const auto now = view::season_record(w, t, 2), before = view::season_record(w, t, 1);
  CHECK(w.history.seasons.size() == 3 && now.in_a_row == 3 && now.years.first == 2022 && before.years.first == 2021 && now.squad.size() == 33 && before.squad.size() == 43);
  CHECK(now.results.size() == 1 && now.results[0].competition == 86 && now.results[0].wins == 3);
  CHECK(before.results.size() == 3 && std::ranges::equal(before.results, std::vector{17, 23, 86}, {}, &view::SeasonResult::competition) &&
        std::ranges::all_of(before.results, [](const auto& r) { return r.wins == 2; }));
  // The first ten of each list, as captured.
  const auto texts = [](const view::SeasonRecord& r) { std::vector<uint32_t> out; for (size_t i = 0; i < 10; ++i) out.push_back(r.squad[i].text); return out; };
  CHECK(texts(before) == (std::vector<uint32_t>{kBestEleven, 0, kBestPlayer, kTopAssists, 0, 0, 0, 0, 0, kTopScorer}));
  CHECK(texts(now) == (std::vector<uint32_t>{0, 0, 0, 0, 0, 0, 0, kJoined, 0, 0}));
}

// Of ten careers: the end of a season, a second and a third title in a row, places without a title, two clubs in one career.
constexpr const char* kDumps[] = {"probe90/out/edit90_3.bin",   "probe102/out/edit102_s2.bin", "probe71/out/edit71_180.bin", "probe77/cap/edit77_4.bin",
                                  "probe43/edit43_20.bin",      "probe105/out/edit105_d6.bin", "probe44/edit44_14.bin",      "s1e/cap/r3_20220829.bin",
                                  "s1e/cap/r3_20221229.bin",    "s1e/cap/r1_20230526.bin",     "s1e/cap/r1_20230613.bin",    "s1e/cap/r3_20230623.bin",
                                  "s1e/cap/r3_20230804.bin"};

}  // namespace

int main(int argc, char** argv) {
  const char *data = std::getenv("PES_DATA"), *priv = std::getenv("PES_PRIVATE");
  if (!data || !*data || !priv || !*priv) { std::printf("PES_DATA or PES_PRIVATE not set: skipped\n"); return 77; }
  const MlTables t = pes::platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  Seen seen;
  if (argc > 1) {
    std::ifstream list(argv[1]);
    for (std::string p; std::getline(list, p);) compare(p, t, seen, argc > 2);
  }
  if (argc == 1) {
    for (const char* d : kDumps) compare(std::string(priv) + "/" + d, t, seen, false);
    CHECK(seen.results >= 30 && seen.titles >= 25 && seen.notes >= 700);
    rules(std::string(priv) + "/" + kDumps[3], t);
    pages(std::string(priv) + "/probe102/out/edit102_s1.bin", t);
  }
  std::printf("%d dumps: %d results (%d gone), %d titles, %d players, %d notes, %d players who moved left out; %d failures\n", seen.dumps, seen.results, seen.gone, seen.titles, seen.players, seen.notes, seen.moved, fails);
  return fails ? 1 : 0;
}
