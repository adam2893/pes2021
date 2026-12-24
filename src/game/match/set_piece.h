// Corners, free kicks and long goal kicks: from the taker's command to the speed and spin of the ball, then the random error.
// Ports 0x140816DB0 with 0x14080E9D0 (speed of a direct shot) and 0x14081CBE0 (spin); SetPiece_ApplyError (0x140731D80) with 0x1407324B0.
// fidelity: exact against the original functions run in the emulation oracle (docs/me/slice-a.md has the numbers and the limits).
// Not ported: kicks without a chosen power (they are passes), short and rolled kicks, throw-ins, penalties.
#pragma once

#include <cstdint>

#include "match/ball_contacts.h"
#include "match/ball_path.h"
#include "match/kick_solver.h"
#include "match/match_random.h"

namespace pes::match {

// Metres from the middle of the pitch.
struct Pitch {
  float goal_line = 0, half_width = 0;
  float area_line = 0, area_half_width = 0;  // of the penalty areas
};

struct SetPieceCommand {
  float direction = 0;  // degrees: 0 along z, 90 along x
  float lift = 0;       // -1 to 1
  float power = 0;      // 0 to 1
  float curl = 0;       // -1 to 1, the stick's two axes
  float forward = 0;
  bool low = false;     // the low technique
  bool no_spin = false; // asked for; needs less than full power
  KickRecord wish;      // what else the taker wants from the kick
};

struct SetPieceTaker {
  uint8_t kicking_power = 0, place_kicking = 0, curl = 0;  // abilities
  bool left_footed = false;                                // probable: live byte +52, by its effect
  bool outside_curler = false;                             // probable: bit 15 of the skills, by its effect
  bool no_spin_skill = false;                              // skill bit 8, meaning not established
  bool dipping_skill = false;                              // skill bit 33, meaning not established
  uint8_t free_kick_style = 0;                             // live byte +14, meaning not established
  bool number_1624 = false;                                // the game gives this one player a harder shot and a stronger curl with the outside of the foot
};

struct SetPieceSetting {
  const BallPath& path;
  const BallWorld& world;
  const Pitch& pitch;
  SetPieceTaker taker;
  Vec3 spot;                         // of the restart
  int attacks = 1;                   // 1 or -1: the half with the goal the taker shoots at
  bool goal_kick = false;
  uint32_t match_frame = 0;
  int32_t set_kicking_power = -1;    // tuning: replaces the ability unless negative
  bool goal_kick_backspin = true;    // tuning
};

// `direct`: a shot at the goal.
KickRecord launch_set_piece(const SetPieceCommand& command, bool direct, const SetPieceSetting& setting);

// Only the spin, for a record whose other parts are known. Also used by shots and passes of a restart.
void set_piece_spin(KickRecord& record, const SetPieceCommand& command, bool direct, const SetPieceSetting& setting);

enum class SetPieceError : uint8_t {
  Cross,    // kick types 32, 38 and 50: corners and high free kicks
  Shot,     // 33 and 39: direct shots
  GoalKick  // 63
};

struct SetPieceErrorSetting {
  SetPieceError size = SetPieceError::Cross;
  int32_t place_kicking = 0;  // the ability as it is at this moment of the match
  bool left_footed = false;
  const BallPath& path;
  const BallConstants& constants;
  const BallWorld& world;
  const GoalFrame& goal;
};

// Bends the kick away from the aim. A direct shot whose error takes it in just beside a post can be drawn a second time: likely for a poor taker.
// Velocity in metres per frame, spin as in the kick record.
void add_set_piece_error(Vec3& velocity, Vec3& spin, const SetPieceCommand& command, const SetPieceErrorSetting& setting, MatchRandom& random);

}  // namespace pes::match
