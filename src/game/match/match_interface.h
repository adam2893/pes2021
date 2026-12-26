// What passes between a career and a match (docs/ml-me-interface.md): the setup it receives and the one report it gives back, the same for a simulated and
// for a played match. Plain values; neither side knows how the other stores its records. What nobody knows yet is an empty optional, never a guess.
#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <vector>

#include "competition/match_sim.h"

namespace pes::match {

// ---- the setup

struct SetupPlayer {
  uint32_t player = 0;                 // the career's number of the player; the report names him by it
  uint32_t id = 0;                     // Player.bin number: names, faces, movements of his own
  std::array<int, 108> fields{};       // Player_GetField by number, before the form of the day: abilities, positions, body, skills, styles
  int form = 2;                        // 0 to 4
  int fitness = 100;                   // at kick-off, 0 to 100, apart from the ability "stamina"
  bool available = true;               // not injured
};

struct SetupSide {
  uint32_t team = 0;                   // the career's number of the team
  uint32_t id = 0;                     // Team.bin number: kits, crest, stadium
  bool managed = false;                // the manager's own team
  std::vector<SetupPlayer> squad;      // in the team's order
  std::array<uint8_t, 11> formation{}; // position code per place (0 GK to 12 CF)
  std::array<int, 40> places{};        // index in `squad` per place, -1 empty: eleven starters, then the bench
  int captain = -1;                    // index in `squad`
  std::optional<std::array<int, 6>> takers;  // set pieces, index in `squad`; not in the career yet (register row S1E-4), as the tactics
};

struct Setup {
  std::array<SetupSide, 2> sides;      // home, away
  int competition = 0, round = 0;
  pes::competition::TieRules rules;    // legs, extra time, penalties
  int hour = -1, minute = -1;          // kick-off; -1: not set
  int stadium = 0;
  bool night = false;
  std::optional<int> weather;          // the original rolls it before the match; not in the career yet
  std::optional<bool> wet_pitch;
  std::optional<std::array<int, 5>> officials;
  uint64_t seed = 0;                   // every random start value of the match comes from it; taken from outside the career's own generator
};

// ---- the report

struct ReportPlayer {
  uint32_t player = 0;                 // SetupPlayer::player
  bool played = false;
  int minutes = 0;
  int goals = 0, assists = 0;
  int rating = 0;                      // times 10
  int role = 0;                        // the position group the original stores with it
  std::optional<int> energy;           // what is left at the end, 0 to 100
  std::optional<int> came_on, went_off;  // minute of the substitution
  // Cards and injuries: where the original's match keeps them is not known yet; they get their fields when it is (S1b-M1).
};

struct ReportGoal {
  int minute = 0;
  int side = 0;                        // for whom it counts
  uint32_t scorer = 0;
  std::optional<uint32_t> assistant;
  bool own_goal = false;
};

struct Report {
  pes::competition::MatchGoals goals;  // after 90 and 120 minutes, and the penalties
  std::array<std::vector<ReportPlayer>, 2> players;  // at most 17 a side, those of the final eleven first, by place
  std::optional<std::vector<ReportGoal>> goal_list;  // empty: the match knows the scorers only (a simulated one)
};
inline constexpr size_t kReportPlayers = 17;  // places the original's match record has for a side

}  // namespace pes::match
