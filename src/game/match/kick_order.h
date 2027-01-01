// From a command to kick to the request of the kick: which action, with what power, and where the ball is to go.
// Source: PES2021.exe 1.01.00, the table of tasks 0x1426468F0, the flags of 0x140519010 and the places of 0x14051A550, 0x140A50620 and their neighbours
// (docs/me/slice-b.md, B6).
// fidelity: exact for commands without a receiver, checked against the requests of the original in play. Not ported, because they need the team mates'
// intentions: crosses, long passes out of the zone beside the penalty area, and receivers (`missing`).
#pragma once

#include <array>
#include <cstdint>
#include <span>

#include "match/kick_situation.h"
#include "match/pitch_measures.h"

namespace pes::match {

// Flags of a command to kick, numbered as in the original. What each kind of kick makes of them is in `order_kick`.
enum KickFlag : int32_t {
  kKickManual = 1,         // nobody helps
  kKickSteady = 8,         // a controlled shot; a pass while he looks elsewhere
  kKickLifted = 0x10,      // higher: a chip, a pass through the air
  kKickLow = 0x20          // a low cross
};

struct AskedKick {
  int32_t task = 0;           // the original's number of the task, which is the kind of aim too
  float direction = 0;        // degrees: 0 along z, 90 along x
  float stick = 0, power = 0; // 0 to 1
  int32_t flags = 0;          // of KickFlag
};
enum KickTask : int32_t { kTaskLongPass = 18, kTaskCross = 19, kTaskClearance = 21, kTaskShortPass = 22, kTaskThroughPass = 24, kTaskShot = 25 };

// The one who is to kick, and the opponents he sees.
struct KickSide {
  Vec3 place, ball;
  float facing = 0;
  bool owner = false;         // of the ball
  float side = 1;             // 1 or -1: the end of the pitch he attacks
  float to_goal = 0;          // the way from him to the middle of that goal, as the match keeps it
  const PitchMeasures& pitch;
  Vec3 next;                  // where the ball is played next (NextPlay::place)
  struct Opponent { Vec3 place, soon; };  // `soon`: in 0.22 seconds
  std::span<const Opponent> opponents;
};

struct OrderedKick {
  KickOrder order;
  bool missing = false;       // the original would look for a receiver or a spot in the penalty area; the order goes the plain way
};
OrderedKick order_kick(const AskedKick& asked, const KickSide& from);

// A place outside the pitch becomes the one where the way there leaves it, so many metres before the line. 0x140A54560
Vec3 inside_pitch(Vec3 place, const Vec3& from, const PitchMeasures& pitch, float metres);

// Away with the ball: far to the side, less far straight on, and never across his own goal. `manual`: nobody corrects his way. 0x140979F50
Vec3 aim_of_clearance(const AskedKick& asked, const KickSide& from, bool manual);

}  // namespace pes::match
