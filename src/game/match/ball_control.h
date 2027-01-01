// The players' touches of one frame and what they do to the ball: whose kick counts, the launch, and the new path.
// Ports the touches of a frame (0x140425010), the kick itself (0x140870A40), putting the ball somewhere (0x1408722C0), the new path
// (0x140872570) and the start of a frame (0x140871DA0).
// fidelity: exact against the original functions run in the emulation oracle (docs/me/slice-a.md has the numbers and the limits).
// What comes before and after them in a frame: ball_frame.h. Not ported: the ball's body in the physics engine.
#pragma once

#include <array>
#include <cstdint>

#include "match/kick_solver.h"

namespace pes::match {

inline constexpr int kPlayersPerTeam = 11, kPlayers = 2 * kPlayersPerTeam;

// Of a player on the pitch, what a touch depends on. Players 0 to 10 are the first team.
struct PlayerAtBall {
  bool may_touch = true;
  int32_t squad_place = 0;       // tells two players of a team apart, also after a substitution
  float x = 0, z = 0;
  float height = 0;              // metres
  bool low_lofted_pass = false, weighted_pass = false;  // see KickSetting
  uint8_t action = 0;            // kind of what he does
  int16_t trick = 151;           // of a skill move, 151: none
  uint16_t action_frame = 0;
  int16_t action_contact = 0;    // the frame of the action in which it meets the ball, 0 for none
  uint8_t limb = 19;             // limb_at_ball(), 19: none
};

struct LastTouch {
  int32_t kind = 0;
  int32_t team = 2, squad_place = 255;  // nobody
  uint32_t frame = 0;
};

struct TouchSetting {
  const BallPath& path;  // as published
  const BallConstants& constants;
  const BallWorld& world;
  const std::array<KickRecord, kPlayers>& kicks;
  const std::array<PlayerAtBall, kPlayers>& players;
  LastTouch last;
  uint32_t match_frame = 0;
  int first_team = 0;                    // whose touches are looked at first
  bool late_touches = false;             // also players who may not touch the ball, when they are at it and about to
};

// The start of a frame.
void begin_ball_frame(Ball& ball);
// Applies the touches of this frame. False when there is none that counts.
bool take_touches(Ball& ball, const TouchSetting& setting);
// The kick of one player. `velocity` in metres per second. `shared`: it is the mean of several players' kicks.
void apply_kick(Ball& ball, int player, const Vec3& velocity, const Vec3& spin, const KickRecord& record, bool shared, const TouchSetting& setting);
// The ball lies still at a place, turned by `rotation`.
void place_ball(Ball& ball, const Vec3& position, const Quaternion& rotation);

struct PitchSituation {
  float half_length = 0, half_width = 0;  // metres
  int32_t phase = 0;                      // match information +4456
  int32_t play = 0;                       // match information +4460: 1 in play (probable)
  uint32_t restart_step = 0;
};
// After a kick or a placing: runs the ball ahead.
void rebuild_path(Ball& ball, BallPath& path, const BallConstants& constants, const BallWorld& world, const PitchSituation& pitch);

}  // namespace pes::match
