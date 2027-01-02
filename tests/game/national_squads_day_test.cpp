// The call-up day (ml/national_squads.h national_squads_day) on captured careers: the squads of the stop before, named anew with the players as they
// stand on the call-up day, must be the squads captured on it: players in order, line-up, captain and shirt numbers of all 102 national teams.
// The last six pairs belong to a manager who has a national team beside his club. Then the friendlies he gets on 5 August (season_build.h
// national_friendlies), in both captured careers: the opponents, days and kick-offs captured, from the one point of the game's own draws that gives
// this list of opponents (found by a search over 1.2 and 6 million draws). Skips (77) without PES_DATA / PES_PRIVATE.
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <map>
#include <sstream>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "match/match_day.h"
#include "ml/career_view.h"
#include "ml/date.h"
#include "ml/messages.h"
#include "ml/ml_day.h"
#include "ml/national_squads.h"
#include "ml/regulation_queries.h"
#include "ml/season_build.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"

using namespace pes::ml;

static World load(const std::string& path) {
  std::ifstream f(path, std::ios::binary);
  const std::vector<uint8_t> e{std::istreambuf_iterator<char>(f), {}};
  return pes::platform::load_ml_world(e);
}

int main() {
  const char *data = std::getenv("PES_DATA"), *priv = std::getenv("PES_PRIVATE");
  if (!data || !priv) return 77;
  const MlTables t = pes::platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  const std::string dir = std::string(priv) + "/";
  int bad = 0;
  size_t named = 0;
  const std::pair<const char*, const char*> days[] = {
      {"probe43/edit43_18.bin", "probe43/edit43_19.bin"}, {"probe43/edit43_36.bin", "probe43/edit43_37.bin"}, {"probe47/edit47_2.bin", "probe47/edit47_3.bin"},
      {"probe49/edit49_11.bin", "probe49/edit49_12.bin"}, {"s1e/cap/r3_20220816.bin", "s1e/cap/r3_20220820.bin"}, {"s1e/cap/r3_20220919.bin", "s1e/cap/r3_20220921.bin"},
      {"s1e/cap/r3_20221028.bin", "s1e/cap/r3_20221029.bin"}, {"s1e/cap/r1_20230307.bin", "s1e/cap/r1_20230315.bin"},
      {"s1e/cap/r1_20230523.bin", "s1e/cap/r1_20230525.bin"}, {"s1e/cap/r1_20230613.bin", "s1e/cap/r1_20230622.bin"}};
  for (const auto& [before, after] : days) {
    const World old = load(dir + before), ref = load(dir + after);
    World w = ref;
    size_t teams = 0, changed = 0, rosters = 0, lineups = 0, numbers = 0, in_order = 0;
    for (size_t i = 0; i < w.players.size() && i < old.players.size(); ++i) w.players[i].nation_shirt = old.players[i].nation_shirt;
    for (size_t i = 0; i < w.teams.size(); ++i)
      if (w.teams[i].national) {
        w.teams[i].roster = old.teams[i].roster, w.teams[i].slots = old.teams[i].slots, w.teams[i].captain = old.teams[i].captain;
        ++teams, changed += old.teams[i].roster != ref.teams[i].roster;
      }
    w.job.squad_nation = old.job.squad_nation;
    std::vector<std::string> issues;
    national_squads_day(w, t.development.rating, &issues);
    for (size_t i = 0; i < w.teams.size(); ++i) {
      const Team &a = w.teams[i], &b = ref.teams[i];
      if (!a.national) continue;
      rosters += a.roster != b.roster;
      for (size_t k = 0; k < b.roster.size() && a.roster == b.roster; ++k)
        numbers += w.players[b.roster[k]].nation_shirt != ref.players[b.roster[k]].nation_shirt, in_order += ref.players[b.roster[k]].nation_shirt == k + 1;
      lineups += a.slots != b.slots || a.captain != b.captain;
      if ((a.roster != b.roster || a.slots != b.slots || a.captain != b.captain) && rosters + lineups < 4) {
        std::printf("   team %#x kind %d user %d: captain %d / %d;", a.handle, a.kind, a.user, a.captain, b.captain);
        for (size_t k = 0; k < std::max(a.roster.size(), b.roster.size()); ++k)
          if (k >= a.roster.size() || k >= b.roster.size() || a.roster[k] != b.roster[k]) std::printf(" [%zu] %d / %d", k, k < a.roster.size() ? int(a.roster[k]) : -1, k < b.roster.size() ? int(b.roster[k]) : -1);
        std::printf("\n");
      }
    }
    const bool ok = teams == 102 && !rosters && !lineups && !numbers && issues.empty() && w.job.squad_nation == ref.job.squad_nation;
    named += changed, bad += !ok;
    std::printf("%s %s: %zu of %zu squads changed in the game; port: %zu squads, %zu line-ups and %zu numbers differ (%zu in order)\n", ok ? "ok  " : "BAD ", after, changed, teams, rosters, lineups, numbers, in_order);
  }
  // The manager's own choice ("National Team selection", 25 May 2023): a goalkeeper and a midfielder taken out of Spain's squad in the running original, the
  // career's state before and after each.
  const std::pair<const char*, const char*> choices[] = {{"ui9/cap/sw1.bin", "ui9/cap/sw2.bin"}, {"ui9/cap/sw2.bin", "ui9/cap/sw3.bin"}};
  for (const auto& [before, after] : choices) {
    World w = load(dir + before);
    const World ref = load(dir + after);
    const Team &old = *w.team_of(w.national_job), &want = *ref.team_of(ref.national_job);
    const auto missing = [](const Team& from, const Team& in) {
      std::vector<uint32_t> out;
      std::copy_if(from.roster.begin(), from.roster.end(), std::back_inserter(out), [&](uint32_t p) { return std::find(in.roster.begin(), in.roster.end(), p) == in.roster.end(); });
      return out;
    };
    const auto leaves = missing(old, want), comes = missing(want, old);
    const size_t candidates = national_candidates(w).size();   // the page shows "1/964"
    bool ok = leaves.size() == 1 && comes.size() == 1 && candidates == 964;
    ok = ok && !change_national_player(w, t.development.rating, comes[0], leaves[0]) && change_national_player(w, t.development.rating, leaves[0], comes[0]);
    const Team& got = *w.team_of(w.national_job);
    size_t numbers = 0;
    for (size_t i = 0; i < ref.players.size(); ++i) numbers += w.players[i].nation_shirt != ref.players[i].nation_shirt;
    ok = ok && got.roster == want.roster && got.slots == want.slots && got.captain == want.captain && got.tactics.takers == want.tactics.takers && got.tactics.joins == want.tactics.joins && !numbers;
    bad += !ok;
    std::printf("%s %s: %zu candidates, %zu numbers differ\n", ok ? "ok  " : "BAD ", after, candidates, numbers);
  }
  {  // The page "Schedule" of the nation, as shown by the running original in the winter of 2022/23: days and opponents; then which competition a call-up is for
    World w = load(dir + "s1e/cap/r3_20221029.bin");
    const auto all = view::national_schedule(w, t.competitions);
    const std::tuple<view::Day, uint32_t> shown[] = {{{2023, 4, 2}, 31}, {{2023, 4, 5}, 9}, {{2023, 6, 6}, 45}, {{2023, 6, 9}, 8}, {{2023, 7, 17}, 5}, {{2023, 7, 23}, 14}};
    bool ok = all.size() == 2 + std::size(shown);
    for (size_t i = 0; ok && i < std::size(shown); ++i) {
      const auto& x = all[i + 2];   // the two of November were over
      const Team* opponent = w.team_of(x.opponent);
      ok = x.day == std::get<0>(shown[i]) && x.competition == kNationalFriendlies && opponent && opponent->national && (x.opponent >> 14) == std::get<1>(shown[i]);
    }
    ok = ok && call_up_competition(w, w.date) == 56 && !call_up_competition(w, make_date(2022, 10, 28));
    // No captured call-up is for a competition: his next match made one of Europe's qualifying round counts for a European nation.
    constexpr int kQualifying = 36;
    for (Match& m : w.matches) if (m.reg == kNationalFriendlies && m.date == make_date(2022, 11, 11)) m.reg = kQualifying;
    w.reg_words[kQualifying].w230 = 1;
    ok = ok && call_up_competition(w, w.date) == kQualifying;
    w.national_job = pes::competition::kInvalidTeamHandle;
    ok = ok && call_up_competition(w, w.date) == 56 && view::national_schedule(w, t.competitions).empty();
    bad += !ok;
    std::printf("%s the nation's schedule: %zu matches\n", ok ? "ok  " : "BAD ", all.size());
  }
  {  // March 2021, the year after a leap year: only European teams name a squad (seen from 7 to 16 March; the 15th itself was not captured)
    const World old = load(dir + "probe33/edit33.bin"), ref = load(dir + "probe42/edit42_1.bin");
    size_t europe = 0, others = 0;
    for (size_t i = 0; i < ref.teams.size(); ++i)
      if (ref.teams[i].national && old.teams[i].roster != ref.teams[i].roster) ++(nation_group(ref, ref.teams[i].handle) == 0 ? europe : others);
    World day = ref;
    day.date = 0x0F0307E5;
    const bool ok = europe > 30 && others == 0 && names_squad(day, 0xFFFFFFFF, day.date) == false;
    bad += !ok;
    std::printf("%s March 2021: %zu European squads and %zu others changed\n", ok ? "ok  " : "BAD ", europe, others);
  }
  struct Friendlies { const char *before, *after; uint32_t nation; std::array<uint32_t, 4> rng; };
  const Friendlies careers[] = {{"r3_20220804", "r3_20220805", 0x1C25C, {0x7B36338F, 0x5298B60F, 0x1C6A58D9, 0xF9CE6F50}},
                                {"r1_o", "r1_20220816", 0xB4278, {0x69124B76, 0x5247E4EB, 0x83F30B8C, 0xFBEA581D}}};
  for (const auto& c : careers) {
    World w = load(dir + "s1e/cap/" + c.before + ".bin");
    const World ref = load(dir + "s1e/cap/" + c.after + ".bin");
    w.national_job = c.nation;
    pes::competition::Xorshift128 rng;
    rng.s = c.rng;
    build_include_keys(w, t, {9}, 2022, rng);
    const auto of = [](const World& x) {
      std::vector<std::array<int64_t, 13>> v;
      for (const Match& m : x.matches)
        if (m.reg == kNationalFriendlies)
          v.push_back({m.record, m.round, m.date, m.home, m.away, m.hour, m.minute, m.night, m.venue, m.rules.leg, m.rules.extra_time, m.rules.penalties, m.rules.away_goals});
      return v;
    };
    const auto got = of(w), want = of(ref);
    const auto words = [](const World& x) { const auto& r = x.reg_words.at(kNationalFriendlies); return std::array{r.w300, r.w304, r.w308}; };
    const bool ok = got.size() == 12 && got == want && w.reg_teams.at(kNationalFriendlies) == ref.reg_teams.at(kNationalFriendlies) && words(w) == words(ref);
    bad += !ok;
    std::printf("%s friendlies %s: %zu and %zu matches\n", ok ? "ok  " : "BAD ", c.after, got.size(), want.size());
    for (size_t k = 0; !ok && k < std::min(got.size(), want.size()); ++k)
      for (size_t f = 0; f < 13; ++f) if (got[k][f] != want[k][f]) std::printf("   match %zu field %zu: %lld / %lld\n", k, f, (long long)got[k][f], (long long)want[k][f]);
    w.national_job = pes::competition::kInvalidTeamHandle;  // the post is over: the next 5 August takes the matches away
    build_include_keys(w, t, {9}, 2023, rng);
    const bool gone = of(w).empty() && !w.reg_teams.contains(kNationalFriendlies);
    bad += !gone;
    std::printf("%s friendlies end with the post\n", gone ? "ok  " : "BAD ");
  }
  {  // the original's own routine in the emulator (private-reference/s1e/emu/friendlies.py): six years, national teams of every kind and rank
    World w = load(dir + "s1e/cap/r3_20230101.bin");
    std::ifstream f(dir + "s1e/emu/friendlies.tsv");
    int year = 0, cases = 0, differ = 0;
    std::map<std::pair<int, size_t>, int> sizes;
    std::string nation, before, after, list;
    const auto state = [](const std::string& hex) {
      std::array<uint32_t, 4> s{};
      for (size_t i = 0; i < 16; ++i) s[i / 4] |= uint32_t(std::stoul(hex.substr(2 * i, 2), nullptr, 16)) << 8 * (i % 4);
      return s;
    };
    while (f >> year >> nation >> before >> after >> list) {
      w.national_job = uint32_t(std::stoul(nation, nullptr, 16));
      pes::competition::Xorshift128 rng;
      rng.s = state(before);
      std::vector<uint32_t> want;
      if (list != "-") for (std::stringstream s(list); std::getline(s, list, ',');) want.push_back(uint32_t(std::stoul(list, nullptr, 16)));
      const auto got = national_friendlies(w, t.competitions, year, rng);
      ++cases, ++sizes[{year, want.size()}];
      if (got != want || rng.s != state(after)) if (++differ < 5) std::printf("   %d %s: %zu teams / %zu\n", year, nation.c_str(), got.size(), want.size());
    }
    bad += cases < 90 || differ || sizes.size() < 7;
    std::printf("%s friendlies in the emulator: %d cases, %d differ;", cases >= 90 && !differ && sizes.size() >= 7 ? "ok  " : "BAD ", cases, differ);
    for (const auto& [k, n] : sizes) std::printf(" %d: %zu teams x%d", k.first, k.second, n);
    std::printf("\n");
  }
  for (const char* day : {"20221017", "20230321"}) {  // every team's line-up as the original's own Team_AutoSelectLineup chooses it (private-reference/s1e/spec_as_nation.py)
    const World w = load(dir + "s1e/cap/r1_" + day + ".bin");
    std::ifstream f(dir + "s1e/emu/lineups_" + day + ".tsv");
    size_t teams = 0, differ = 0, by_nation = 0;
    World alone = w;
    alone.national_job = pes::competition::kInvalidTeamHandle;
    for (std::string line; std::getline(f, line);) {
      std::istringstream row(line);
      uint32_t handle = 0;
      std::array<int, 11> want{};
      row >> std::hex >> handle >> std::dec;
      for (int& k : want) row >> k;
      const Team& team = *w.team_of(handle);
      const auto got = pes::match::auto_lineup(sim_team(w, team), t.development.rating);
      ++teams, differ += !std::equal(want.begin(), want.end(), got.begin());
      by_nation += got != pes::match::auto_lineup(sim_team(alone, team), t.development.rating);
    }
    const bool ok = teams > 650 && !differ && by_nation >= 2;
    bad += !ok;
    std::printf("%s line-ups %s: %zu teams, %zu differ; his national team decides %zu\n", ok ? "ok  " : "BAD ", day, teams, differ, by_nation);
  }
  {  // the notice of a cup's last rounds asks for his club or his national team (ML_DayDriver 0x141305A24, 0x141305A59)
    World w = load(dir + "s1e/cap/r1_20221017.bin");
    size_t cups = 0, told = 0, silent = 0;
    for (const auto& [reg, words] : w.reg_words) {
      const auto last = std::find_if(w.matches.begin(), w.matches.end(), [&, r = reg](const Match& m) { return m.reg == r && m.round == 0x35 && m.date; });
      if (words.type != 3 || words.w76 != -1 || filed_rounds(w, reg) < 2 || last == w.matches.end() || lists_team(w, reg, w.club_job)) continue;
      World with = w;
      with.date = last->date, with.day = day_of_year(last->date);
      const auto notices = [&, r = reg](World x) {
        messages_driver_day(x);
        return std::count_if(x.messages.begin(), x.messages.end(), [&](const World::Message& m) { return m.id == msg::kCupQuarterFinal + 2 && m.w30 == uint16_t(r); });
      };
      ++cups, silent += notices(with) == lists_team(w, reg, w.national_job);  // his nation has played in one of them
      with.reg_teams[reg].push_back(w.national_job);
      told += notices(with) == 1;
    }
    const bool ok = cups > 0 && told == cups && silent == cups;
    bad += !ok;
    std::printf("%s cup notices: %zu cups without his club, %zu silent, %zu told once his national team is in\n", ok ? "ok  " : "BAD ", cups, silent, told);
  }
  if (named < 200) ++bad, std::printf("BAD  only %zu changes seen\n", named);
  return bad != 0;
}
