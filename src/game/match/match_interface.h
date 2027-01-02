// What passes between a career and a match (docs/ml-me-interface.md): the setup it receives and the one report it gives back, the same for a simulated and
// for a played match. Plain values; neither side knows how the other stores its records. What nobody knows yet is an empty optional, never a guess.
#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "team/tactics.h"
#include "competition/match_sim.h"

namespace pes::match {

// Which match of the career this is. The report carries it back, so that it cannot be given to another one.
struct MatchId {
  uint32_t record = 0xFFFF;            // number of the match record; a later season uses it again
  uint32_t date = 0;                   // so the day belongs to it
  bool operator==(const MatchId&) const = default;
};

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
  std::optional<std::array<int, 6>> takers;  // set pieces, index in `squad`, by the original's role number; -1 nobody
  pes::team::TacticBlocks tactics{};   // the coach's, as the original holds them (team/tactics.h); block 0 holds `formation` and its places on the pitch
  std::array<int, 3> joins{-1, -1, -1};  // who joins the attack at set pieces, index in `squad`; -1 nobody
  pes::team::SupportSettings support;  // what the side does by itself in the match: all 0 for a computer's
  std::optional<int> strip;            // what its players wear: 0 the first, 1 the second, ... (UniColor.bin's own number); empty: nobody chose
  std::vector<int> pads;               // the controllers that play for it, 0 the main one
  bool coached = false;                // its user gives the orders only
};

struct Setup {
  MatchId match;
  std::array<SetupSide, 2> sides;      // home, away
  int competition = 0, round = 0;
  pes::competition::TieRules rules;    // legs, extra time, penalties
  bool extra_time_away_goals = false;  // a level tie goes to the away side when it has scored in extra time (0x144ADC450)
  int hour = -1, minute = -1;          // kick-off; -1: not set
  int stadium = 0;
  bool night = false;
  std::optional<int> weather;          // 0 fine, 1 rain, 2 snow
  int weather_strength = 0;            // of rain, 0 to 2; of snow 2
  std::optional<bool> wet_pitch;
  std::optional<int> grass;            // 0 longer, 1 normal, 2 shorter
  std::optional<int> ball;             // Ball.bin number
  std::optional<std::array<int, 5>> officials;
  std::optional<int> length;           // minutes the player plays for 90: the energy store grows with it
  std::optional<int> level;            // of the match
  std::optional<bool> injuries;        // whether the match can hurt anybody
  std::optional<int> substitutions, bench;  // how many a side may have; not in the career yet
  uint64_t seed = 0;                   // every random start value of the match comes from it; taken from outside the career's own generator
};

// ---- the report

struct Minute {
  int minute = 0;                      // 45 with 2 added is not 47
  int added = 0;
  bool operator==(const Minute&) const = default;
};

// What the match did to a player's body, for the draw the career makes after it (0x14134AA50, the manager's club only). Read on the career's side; which
// blow sets which mark is the match engine's to say (its last writers: 0x140A23C10, 0x140A23288, 0x140A23380).
struct Harm {
  bool injured = false;                // slot +0x1B70: he ended the match hurt
  int kind = 0;                        // +0x1B74: 3 the lighter kind, he may be fit again the next day
  // Names of ours, meaning guessed; what each does to the draw is read:
  bool left_hurt = false;              // +0x1B78
  bool first_mark = false;             // +0x1B79
  bool second_mark = false;            // +0x1B81
  float strain = 0;                    // +0x1B7C: the greater, the likelier an injury without any of the marks
};

struct ReportPlayer {
  uint32_t player = 0;                 // SetupPlayer::player
  bool played = false;
  int minutes = 0;
  int goals = 0, assists = 0;          // without own goals and without the penalty shoot-out
  int rating = 0;                      // times 10
  int role = 0;                        // the position group the original stores with it
  std::optional<int> energy;           // what is left at the end, 0 to 100
  std::optional<Minute> came_on, went_off;
  std::optional<Harm> harm;            // empty: the match does not know, the career then draws no injury
  // Cards: where the original's match keeps them is not known yet; they get their fields when it is (S1b-M1).
};

struct ReportGoal {
  Minute minute;
  int side = 0;                        // for whom it counts
  uint32_t scorer = 0;
  std::optional<uint32_t> assistant;
  bool own_goal = false;               // `side` is still the side it counts for
  std::optional<int> kind;             // the original's number of it (volley, header and so on); no list of them is read yet
  std::optional<std::array<float, 2>> place;  // where the last touch was, on the pitch
};

inline constexpr int kReportVersion = 1;  // raised with every change of what a report says; a logged report of another version is refused

struct Report {
  int version = kReportVersion;
  MatchId match;                       // Setup::match
  bool finished = true;                // false: broken off. What the original does then is not read; the career refuses such a report
  pes::competition::MatchGoals goals;  // after 90 and 120 minutes, and the penalties
  std::array<std::vector<ReportPlayer>, 2> players;  // at most 17 a side, those of the final eleven first, by place
  // Every goal of play, in order: per side as many as `goals` says for 90 minutes and extra time. The kicks of a shoot-out are not in it. Empty: the match
  // knows the scorers only (a simulated one).
  std::optional<std::vector<ReportGoal>> goal_list;
};
inline constexpr size_t kReportPlayers = 17;  // places the original's match record has for a side

// Why the career cannot take this report of this match, in words; empty when it can. Everything the setup can tell: the match, the version, who may stand
// on which side, goals against the score, extra time and penalties against the rules of the tie.
std::string report_fault(const Setup& setup, const Report& report);

}  // namespace pes::match
