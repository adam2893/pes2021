#include "match/match_interface.h"

#include <algorithm>
#include <map>

namespace pes::match {
namespace {

using pes::competition::MatchGoals;
using pes::competition::TieRules;

constexpr int kFewest = 7;  // the original does not let a side with fewer players play (0x14152C730)

// Extra time and penalties happen when the tie is open after 90 minutes and its rules have them, and then somebody has won.
std::string score_fault(const MatchGoals& g, const TieRules& rules, bool extra_time_away_goals) {
  for (const int n : {g.home, g.away, g.et_home, g.et_away, g.pen_home, g.pen_away})
    if (n < 0) return "a score below zero";
  const bool more = g.et_home || g.et_away, kicks = g.pen_home || g.pen_away;
  if (pes::competition::result_allowed({.home = g.home, .away = g.away}, rules))
    return more || kicks ? "extra time or penalties although the match was decided after 90 minutes" : "";
  if (more && !rules.extra_time) return "goals in extra time, which this competition does not have";
  if (kicks && !rules.penalties) return "penalties, which this competition does not have";
  const bool level = g.et_home == g.et_away && !(rules.leg == 1 && extra_time_away_goals && g.et_away != 0);
  if (!level) return kicks ? "penalties although extra time had decided the tie" : "";
  return g.pen_home == g.pen_away ? "a tie without a winner" : "";
}

std::string players_fault(const Setup& setup, const Report& r) {
  std::map<uint32_t, int> seen;  // player, side
  for (int side = 0; side < 2; ++side) {
    const auto& squad = setup.sides[size_t(side)].squad;
    const auto& players = r.players[size_t(side)];
    if (players.size() > kReportPlayers) return "a side of " + std::to_string(players.size()) + " players";
    int played = 0;
    for (const ReportPlayer& p : players) {
      const std::string who = "player " + std::to_string(p.player);
      if (std::none_of(squad.begin(), squad.end(), [&](const SetupPlayer& s) { return s.player == p.player; })) return who + " is not in the squad of the side that names him";
      if (!seen.emplace(p.player, side).second) return who + " stands in the report twice";
      if (p.goals < 0 || p.assists < 0 || p.rating < 0 || p.rating > 100 || p.minutes < 0 || p.minutes > (setup.rules.extra_time ? 120 : 90)) return who + " has a value that cannot be";
      if (!p.played && (p.goals || p.assists)) return who + " has scored without playing";
      if (p.harm && p.harm->injured && p.harm->kind != 3) return who + " has an injury whose length the career cannot draw yet";  // S1b-M1, slice E
      played += p.played;
    }
    if (played < kFewest) return "a side of which " + std::to_string(played) + " played";
  }
  return {};
}

std::string goals_fault(const Report& r) {
  const std::array<int, 2> score{r.goals.home + r.goals.et_home, r.goals.away + r.goals.et_away};
  std::array<int, 2> scored{}, own{};
  std::map<uint32_t, std::array<int, 2>> listed;  // player: goals, assists
  std::map<uint32_t, int> side_of;
  for (int side = 0; side < 2; ++side)
    for (const ReportPlayer& p : r.players[size_t(side)]) {
      scored[size_t(side)] += p.goals;
      if (p.played) side_of[p.player] = side;
    }
  if (r.goal_list) {
    std::array<int, 2> count{};
    for (const ReportGoal& g : *r.goal_list) {
      if (g.side != 0 && g.side != 1) return "a goal for no side";
      ++count[size_t(g.side)];
      const auto scorer = side_of.find(g.scorer);
      if (scorer == side_of.end() || scorer->second != (g.own_goal ? 1 - g.side : g.side)) return "a goal of player " + std::to_string(g.scorer) + ", who did not play for that side";
      if (g.own_goal) ++own[size_t(g.side)];
      else ++listed[g.scorer][0];
      if (!g.assistant) continue;
      const auto helper = side_of.find(*g.assistant);
      if (g.own_goal || helper == side_of.end() || helper->second != g.side || *g.assistant == g.scorer) return "an assist of player " + std::to_string(*g.assistant) + " that cannot be";
      ++listed[*g.assistant][1];
    }
    if (count != score) return "a list of goals that does not add up to the score";
    for (const auto& side : r.players)
      for (const ReportPlayer& p : side)
        if (listed[p.player] != std::array<int, 2>{p.goals, p.assists}) return "player " + std::to_string(p.player) + " with other goals or assists than the list gives him";
  }
  for (size_t side = 0; side < 2; ++side)
    if (scored[side] + own[side] != score[side]) return "players whose goals do not add up to the score";
  return {};
}

}  // namespace

std::string report_fault(const Setup& setup, const Report& r) {
  if (r.version != kReportVersion) return "a report of version " + std::to_string(r.version) + ", this program reads version " + std::to_string(kReportVersion);
  if (!(r.match == setup.match)) return "the report of another match";
  if (!r.finished) return "a match that was broken off";  // what the original does then is not read
  if (std::string s = score_fault(r.goals, setup.rules, setup.extra_time_away_goals); !s.empty()) return s;
  if (std::string s = players_fault(setup, r); !s.empty()) return s;
  return goals_fault(r);
}

}  // namespace pes::match
