// The schedule of a captured career against what the original's page showed for it, read off its pictures on 1 January 2027: a manager with the club 173 and the
// national team 7 on 21 August 2023, from July 2023 to May 2024. The list holds every line the pictures show; on the days between them the pages were empty.
// Skips (77) without PES_DATA / PES_PRIVATE.
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <tuple>
#include <vector>

#include "ml/career_view.h"
#include "ml/competition_view.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"

namespace {
using namespace pes::ml;
using view::ScheduleDayView;
int fails = 0;
void check(bool ok, const std::string& what) { if (!ok) { ++fails; std::printf("FAIL %s\n", what.c_str()); } }

constexpr int kNone = -1, kCup = 23, kGroups = 3, kKnockout = 4, kLeague = 17, kNations = 56;
constexpr uint32_t kFirstLeg = 60948501, kSecondLeg = 60948502, kMatchday = 60948498, kGroupStage = 60948497;
constexpr uint32_t kRound2 = 1638401, kRound3 = 1639019, kFirst = 60948503, kQuarter = 60948507, kSemi = 60948508, kFinal = 60948509;

struct Expected { int month, day, competition; uint32_t text, second = 0, number = 0; };
constexpr Expected kRounds[] = {
    {9, 15, kGroups, kGroupStage, kMatchday, 1}, {9, 29, kGroups, kGroupStage, kMatchday, 2}, {10, 17, kCup, kRound2}, {10, 20, kGroups, kGroupStage, kMatchday, 3},
    {11, 3, kGroups, kGroupStage, kMatchday, 4}, {11, 24, kGroups, kGroupStage, kMatchday, 5}, {12, 8, kGroups, kGroupStage, kMatchday, 6}, {1, 10, kCup, kRound3},
    {2, 14, kCup, kQuarter}, {2, 24, kKnockout, kFirst, kFirstLeg}, {3, 17, kKnockout, kFirst, kSecondLeg}, {3, 28, kCup, kSemi},
    {4, 7, kKnockout, kQuarter, kFirstLeg}, {4, 14, kKnockout, kQuarter, kSecondLeg}, {4, 28, kKnockout, kSemi, kFirstLeg}, {5, 5, kKnockout, kSemi, kSecondLeg},
    {5, 16, kCup, kFinal}, {5, 30, kKnockout, kFinal}};

struct Line { int month, day, event, competition; };   // an event, or a match
constexpr Line kLines[] = {
    {7, 1, 3, kNone}, {7, 17, 9, kNone}, {8, 16, 0, 86}, {8, 20, 21, kNone}, {8, 21, 22, kNone}, {8, 22, 0, kLeague}, {8, 27, 28, kNone}, {8, 29, 0, kLeague},
    {9, 19, 0, kLeague}, {9, 21, 21, kNone}, {9, 22, 22, kNone}, {9, 23, 0, kLeague}, {9, 26, 0, kLeague}, {10, 3, 0, kLeague}, {10, 7, 0, kNations}, {10, 10, 0, kNations},
    {10, 24, 0, kLeague}, {10, 28, 0, kLeague}, {10, 29, 21, kNone}, {10, 30, 22, kNone}, {11, 7, 0, kLeague}, {11, 11, 0, kNations}, {11, 14, 0, kNations},
    {11, 18, 0, kLeague}, {11, 21, 0, kLeague}, {11, 28, 0, kLeague}, {12, 2, 0, kLeague}, {12, 5, 0, kLeague}, {12, 12, 0, kLeague}, {12, 23, 0, kLeague},
    {12, 26, 0, kLeague}, {12, 29, 30, kNone}, {12, 30, 0, kLeague}, {1, 3, 0, kLeague}, {1, 14, 0, kLeague}, {1, 17, 0, kLeague}, {1, 21, 0, kLeague}, {1, 24, 0, kLeague},
    {2, 4, 0, kLeague}, {2, 7, 0, kLeague}, {2, 21, 0, kLeague}, {2, 28, 0, kLeague}, {3, 7, 0, kLeague}, {3, 14, 0, kLeague}, {3, 15, 21, kNone}, {3, 16, 22, kNone},
    {3, 21, 0, kLeague}, {4, 2, 0, kNations}, {4, 5, 0, kNations}, {4, 11, 0, kLeague}, {4, 18, 0, kLeague}, {4, 25, 0, kLeague}, {5, 2, 0, kLeague}, {5, 9, 0, kLeague},
    {5, 23, 0, kLeague}, {5, 25, 21, kNone}, {5, 26, 22, kNone}};

// The days of a month the pictures show: from the 2nd to the 17th and from the 15th to the 30th.
bool seen(const view::Day& d) {
  if (d.month == 7) return d.day <= 22;
  if (d.month == 8) return d.day >= 15 && d.day <= 30;
  if (d.month == 9) return d.day >= 15 && d.day <= 30;
  return d.month != 6 && d.day >= 2 && d.day <= 30;
}

uint32_t text_of(const TextValue& v) { return uint32_t(v.value); }

void captured(const World& w, const MlTables& t) {
  std::map<std::pair<int, int>, std::tuple<int, int, int>> want;   // event, competition of a match, competition that can have a round
  for (const Line& l : kLines) want[{l.month, l.day}] = {l.event, l.competition, kNone};
  for (const Expected& e : kRounds) want[{e.month, e.day}] = {0, kNone, e.competition};
  int days = 0;
  for (const ScheduleDayView& x : view::season_schedule(w, t.competitions)) {
    if (!seen(x.day)) continue;
    ++days;
    const auto found = want.find({x.day.month, x.day.day});
    const std::tuple<int, int, int> ours{x.match ? 0 : x.event, x.match ? x.match->competition : kNone, x.expected.value_or(kNone)};
    check(ours == (found == want.end() ? std::tuple<int, int, int>{0, kNone, kNone} : found->second),
          "what " + std::to_string(x.day.year) + "-" + std::to_string(x.day.month) + "-" + std::to_string(x.day.day) + " shows");
    for (const Expected& e : kRounds) {
      if (e.month != x.day.month || e.day != x.day.day) continue;
      const bool equal = e.second == 0 ? x.round.text == e.text : x.round.values.size() == 2 && text_of(x.round.values[0]) == e.text && text_of(x.round.values[1]) == e.second && (e.number == 0 || x.round.values[1].value >> 32 == e.number);
      check(equal, "the words of " + std::to_string(e.month) + "-" + std::to_string(e.day));
    }
  }
  std::printf("%d days compared, %zu with something on them\n", days, want.size());
  check(days > 280, "days to compare");
}

// A club that has lost its tie waits for no later round of that cup, and still for those of the other.
void beaten(World w, const MlTables& t) {
  Match lost;
  for (const Match& m : w.matches) lost.record = std::max(lost.record, m.record + 1);
  lost.reg = kCup, lost.round = 46, lost.date = w.date, lost.home = w.manager_club, lost.away = w.matches.front().home == w.manager_club ? w.matches.front().away : w.matches.front().home;
  lost.rules.leg = 2, lost.home_goals = lost.goals.home = 0, lost.away_goals = lost.goals.away = 1, lost.played = true;
  w.matches.push_back(lost);
  int cup = 0, other = 0;
  for (const ScheduleDayView& x : view::season_schedule(w, t.competitions)) if (x.expected) (*x.expected == kCup ? cup : other) += 1;
  check(cup == 0 && other == 13, "after a lost tie " + std::to_string(cup) + " rounds of the cup and " + std::to_string(other) + " others");
}

// The competitions between nations on the page "Select Competition" of the same career: the order of the list, and the order behind the page of the categories.
void nations(const World& w) {
  const auto ids = [](const std::vector<view::ListedCompetition>& lines) {
    std::vector<int> out;
    for (const auto& l : lines) out.push_back(l.competition);
    return out;
  };
  const std::vector<int> categories = view::competition_categories(w);
  check(!categories.empty() && categories.back() == 25, "the nations are the last category");
  check(ids(view::competitions_of(w, 25)) == std::vector<int>{41, 46, 43, 44}, "the list of the nations' competitions");
  check(ids(view::category_preview(w, 25)) == std::vector<int>{44, 43, 41, 46}, "the nations' competitions behind the category");
}
}  // namespace

int main() {
  const char *data = std::getenv("PES_DATA"), *own = std::getenv("PES_PRIVATE");
  std::ifstream f(own ? std::string(own) + "/ui9/cap/aug21.bin" : std::string(), std::ios::binary);
  if (!data || !f) { std::printf("skipped (needs PES_DATA and the capture in PES_PRIVATE)\n"); return 77; }
  const std::vector<uint8_t> e{std::istreambuf_iterator<char>(f), {}};
  const World w = pes::platform::load_ml_world(e);
  const MlTables t = pes::platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  captured(w, t);
  beaten(w, t);
  nations(w);
  std::printf(fails ? "%d faults\n" : "ok\n", fails);
  return fails ? 1 : 0;
}
