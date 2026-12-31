// What a career takes from a match (match/match_interface.h): every kind of wrong report is refused with its reason, the text form in a session's log gives
// back the same report, and the injury draw follows the original's rule. Made-up teams, no game files.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <stdexcept>
#include <string>

#include "match/match_interface.h"
#include "match_log.h"
#include "ml/messages.h"
#include "ml/played_match.h"

using namespace pes::match;
using pes::platform::report_from;
using pes::platform::report_text;

static int bad = 0;
static void expect(bool ok, const std::string& what) {
  if (!ok) ++bad, std::printf("FAIL %s\n", what.c_str());
}

static Setup league_match() {
  Setup s;
  s.match = {812, 0x11082021};
  for (uint32_t side = 0; side < 2; ++side) {
    s.sides[side].team = side + 1;
    for (uint32_t k = 0; k < 20; ++k) s.sides[side].squad.push_back({.player = 100 * (side + 1) + k});
  }
  return s;
}

// 2:1, all goals of play by place 9 and 10.
static Report two_one(const Setup& s) {
  Report r;
  r.match = s.match;
  r.goals = {.home = 2, .away = 1};
  for (size_t side = 0; side < 2; ++side)
    for (size_t k = 0; k < 11; ++k) r.players[side].push_back({.player = s.sides[side].squad[k].player, .played = true, .minutes = 90, .rating = 60});
  r.players[0][9].goals = r.players[0][10].goals = r.players[1][9].goals = 1;
  r.players[0][8].assists = 1;
  return r;
}

static void add_list(Report& r) {
  r.goal_list = {{{{12, 0}, 0, 109, 108u}, {{45, 2}, 1, 209, {}}, {{88, 0}, 0, 110, {}, false, 3, std::array<float, 2>{-1.25f, 50.1f}}}};
}

int main() {
  const Setup league = league_match();
  const Report good = two_one(league);
  expect(report_fault(league, good).empty(), "a correct report: " + report_fault(league, good));
  Report with_list = good;
  add_list(with_list);
  expect(report_fault(league, with_list).empty(), "a correct report with minutes: " + report_fault(league, with_list));

  const auto refused = [&](const Setup& s, Report r, const std::string& part, const std::function<void(Report&)>& change) {
    change(r);
    const std::string why = report_fault(s, r);
    expect(why.find(part) != std::string::npos, "expected \"" + part + "\", got \"" + why + "\"");
  };
  refused(league, good, "version 2", [](Report& r) { r.version = 2; });
  refused(league, good, "another match", [](Report& r) { r.match.record = 813; });
  refused(league, good, "another match", [](Report& r) { r.match.date += 1; });
  refused(league, good, "broken off", [](Report& r) { r.finished = false; });
  refused(league, good, "below zero", [](Report& r) { r.goals.pen_away = -1; });
  refused(league, good, "decided after 90", [](Report& r) { r.goals.et_home = 1; r.players[0][3].goals = 1; });
  refused(league, good, "decided after 90", [](Report& r) { r.goals.pen_home = 4; });
  refused(league, good, "not in the squad", [](Report& r) { r.players[0][4].player = 204; });   // a player of the other side
  refused(league, good, "not in the squad", [](Report& r) { r.players[0][4].player = 9999; });
  refused(league, good, "twice", [](Report& r) { r.players[0][4].player = 103; });
  refused(league, good, "of 18 players", [](Report& r) { while (r.players[1].size() < 18) r.players[1].push_back({.player = 200 + uint32_t(r.players[1].size())}); });
  refused(league, good, "of which 6 played", [](Report& r) { for (size_t k = 0; k < 5; ++k) r.players[1][k].played = false; });
  refused(league, good, "of which 0 played", [](Report& r) { r.players[1].clear(); });
  refused(league, good, "without playing", [](Report& r) { r.players[0][9].played = false; });
  refused(league, good, "cannot be", [](Report& r) { r.players[0][2].minutes = 91; });
  refused(league, good, "cannot be", [](Report& r) { r.players[0][2].rating = 101; });
  refused(league, good, "length the career cannot draw", [](Report& r) { r.players[0][2].harm = Harm{.injured = true, .kind = 1}; });
  refused(league, good, "do not add up", [](Report& r) { r.goals.home = 3; });
  refused(league, good, "do not add up", [](Report& r) { r.players[1][9].goals = 2; });
  refused(league, with_list, "does not add up", [](Report& r) { r.goal_list->pop_back(); });
  refused(league, with_list, "than the list gives", [](Report& r) { r.players[0][8].assists = 0; });
  refused(league, with_list, "did not play for that side", [](Report& r) { (*r.goal_list)[0].scorer = 209; });
  refused(league, with_list, "assist", [](Report& r) { (*r.goal_list)[0].assistant = 109; });
  refused(league, with_list, "assist", [](Report& r) { (*r.goal_list)[0].assistant = 201; });
  refused(league, with_list, "no side", [](Report& r) { (*r.goal_list)[0].side = 2; });

  // An own goal explains the difference between a side's scorers and its score, and nothing else does.
  Report own = with_list;
  (*own.goal_list)[2] = {{88, 0}, 0, 203, {}, true};
  own.players[0][10].goals = 0;
  expect(report_fault(league, own).empty(), "an own goal: " + report_fault(league, own));
  refused(league, own, "did not play for that side", [](Report& r) { (*r.goal_list)[2].scorer = 103; });

  // A tie that needs a winner.
  Setup cup = league;
  cup.rules = {.leg = 2, .extra_time = true, .penalties = true};
  expect(report_fault(cup, good).empty(), "a cup tie decided after 90 minutes");
  Report level = good;
  level.goals = {.home = 1, .away = 1, .et_home = 1, .et_away = 1, .pen_home = 3, .pen_away = 4};
  level.players[1][10].goals = 1;
  expect(report_fault(cup, level).empty(), "a cup tie decided on penalties: " + report_fault(cup, level));
  refused(cup, level, "without a winner", [](Report& r) { r.goals.pen_home = 4; });
  refused(cup, level, "without a winner", [](Report& r) { r.goals.pen_home = r.goals.pen_away = 0; });
  refused(cup, level, "extra time had decided", [](Report& r) { r.goals.et_away = 0; r.players[1][10].goals = 0; });
  Setup no_extra = cup, no_penalties = cup;
  no_extra.rules.extra_time = no_penalties.rules.penalties = false;
  refused(no_extra, level, "extra time, which", [](Report&) {});
  refused(no_penalties, level, "penalties, which", [](Report&) {});
  // A second leg: 1:1 after 1:2 for the home side of this one (from its view) is decided; after 1:1 it is not. A goal away in extra time may count double.
  Setup second = cup;
  second.rules.leg = 1, second.rules.first_home = 1, second.rules.first_away = 2;
  refused(second, level, "decided after 90", [](Report&) {});
  second.rules.first_away = 1;
  expect(report_fault(second, level).empty(), "a second leg decided on penalties: " + report_fault(second, level));
  second.extra_time_away_goals = true;
  refused(second, level, "extra time had decided", [](Report&) {});

  // The text form: every field, also those only a match engine fills, bit by bit; and damaged texts.
  Report full = with_list;
  full.goals = level.goals;
  full.players[0][0].energy = 37, full.players[0][0].came_on = Minute{45, 0}, full.players[0][0].went_off = Minute{90, 3};
  full.players[1][3].harm = Harm{false, 0, true, false, true, 0.1f};
  const std::string text = report_text(full);
  const Report back = report_from(text);
  expect(report_text(back) == text, "the text of a report read back");
  expect(back.goals.pen_away == 4 && back.players[0].size() == 11 && back.players[0][0].went_off == Minute{90, 3} && back.players[1][3].harm->strain == 0.1f && back.players[1][3].harm->second_mark &&
             !back.players[1][4].harm && back.goal_list->size() == 3 && (*back.goal_list)[2].place->at(1) == 50.1f && *(*back.goal_list)[0].assistant == 108,
         "the values of a report read back");
  const auto unreadable = [&](const std::string& t, const std::string& part) {
    try {
      report_from(t);
      expect(false, "read although damaged: " + part);
    } catch (const std::invalid_argument& e) { expect(std::string(e.what()).find(part) != std::string::npos, "expected \"" + part + "\", got \"" + e.what() + "\""); }
  };
  unreadable("2" + text.substr(1), "version 2");
  unreadable("", "too early");
  unreadable(text.substr(0, text.size() / 2), "");
  unreadable(text + " 5", "after its end");
  unreadable("1 x" + text.substr(3), "place of a number");

  // The injury draw (0x14134AA50): how often of 100,000, days and message, for each of its ways. resistance 1 to 3, two others injured.
  struct Way { Harm harm; int resistance, injured; double percent; int most; uint32_t message; };
  using namespace pes::ml;
  const Way ways[] = {{{.injured = true, .kind = 3}, 1, 0, 80, 19, msg::kInjuryMatchLight}, {{.injured = true, .kind = 3}, 3, 0, 60, 19, msg::kInjuryMatchLight},
                      {{.left_hurt = true}, 2, 5, 70, 12, msg::kInjuryMatch},          {{.first_mark = true}, 1, 5, 20, 12, msg::kInjuryMatch},
                      {{.first_mark = true}, 3, 0, 0, 0, 0},                             {{.second_mark = true}, 2, 0, 10, 12, msg::kInjuryMatchSecond},
                      {{.strain = 1.0f}, 1, 2, 34, 12, msg::kInjuryMatch},              {{.strain = 0.5f}, 2, 0, 5, 12, msg::kInjuryMatch},
                      {{.strain = 0.1f}, 1, 0, 0, 0, 0}};
  pes::competition::Xorshift128 rng;
  rng.s = {123456789u, 362436069u, 521288629u, 88675123u};
  for (const Way& way : ways) {
    int hurt = 0, least = 999, most = 0;
    for (int k = 0; k < 100000; ++k)
      if (const auto i = match_injury(way.harm, way.resistance, way.injured, rng)) {
        ++hurt, least = std::min(least, i->days), most = std::max(most, i->days);
        expect(i->message == way.message, "message " + std::to_string(i->message));
      }
    expect(std::abs(hurt / 1000.0 - way.percent) < 0.7 && (hurt == 0 || (least == 7 && most == way.most)),
           "injury of " + std::to_string(way.percent) + " in 100: " + std::to_string(hurt / 1000.0) + ", days " + std::to_string(least) + " to " + std::to_string(most));
  }
  bool threw = false;
  try { match_injury({.injured = true, .kind = 1}, 2, 0, rng); } catch (const std::invalid_argument&) { threw = true; }
  expect(threw, "an injury whose length is not built is refused");

  std::printf("%s\n", bad ? "match report: FAILED" : "match report: ok");
  return bad ? 1 : 0;
}
