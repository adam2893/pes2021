// From what a player wants to do with the ball to the speed and spin it leaves with. The game has no formula for this: it tries a kick,
// runs the ball ahead, and corrects speed and angle until the ball does what was asked, or until it runs out of tries.
// Ports the choice of the method (0x140865D70), the default spin (0x14086C100) and the methods 0x140868500, 0x140868AD0, 0x140866B60,
// 0x140865F20 (with 0x140865BD0 and 0x14086B520), 0x14086A3F0, 0x140869D10, 0x14086B690, 0x14086AB90 and 0x140869500.
// fidelity: exact against the original functions run in the emulation oracle (docs/me/slice-a.md has the numbers and the limits).
#pragma once

#include <cstdint>

#include "match/ball_launch.h"

namespace pes::match {

// What a kick has to achieve. Each method reads its own part of the record.
enum class KickMethod : int32_t {
  ReachInTime = 0,     // passes: at the target after so many frames
  BounceInTime = 1,    // the same with a number of bounces on the way
  ArriveWithSpeed = 2, // speed and rise within limits, with a wanted speed at the target
  FixedSpeed = 3,      // the rise alone is free
  Given = 4,           // the velocity is known
  Falls = 5,           // out of the hands, without any speed
  ShotAtHeight = 6,    // over the target at a wanted height and speed
  Lob = 7,             // a wanted height of the peak, down at the target
  DropAtTime = 8,      // at the target's place and height after so many frames, bouncing once at most
  None = 9,
};

// The kick a player's action asks for; without values an empty one, as the match sets it up for every frame (0x14058F0F0). Speeds in km/h and angles in degrees unless a name says otherwise.
struct KickRecord {
  static constexpr int32_t kPass = 2;       // the kind with methods of its own
  static constexpr int32_t kLowShot = 3;
  static constexpr int32_t kNoKickType = 151;
  static constexpr uint8_t kUsualSpin = 3;

  bool touches = false;             // the player meets the ball in this frame
  bool contested = false;           // the ball was only drawn to him (BallTouch::drawn): counts when no part of anybody has really met it
  bool holds = false;               // has the ball in the hands or otherwise fixed to the body
  bool no_spin = false;

  int32_t kind = 0;                 // of the kick: pass along the ground, shot...
  int32_t aim_kind = 0, action = 0; // of the player who made it (kick_choice.h, kick_motion.h)
  std::array<uint32_t, 2> of_action{5, 2};  // from actions that wait with the ball. Meaning not established
  int32_t kick_type = kNoKickType;  // the movement; only noted for aim kind 27 and feints
  int32_t shot_kind = 4;            // of a pass: 0 to 2 for special movements (FootKick::pass)
  int32_t receiver = kNoPlayer;
  float asked_speed = 0;            // km/h, of a through pass
  int32_t asked_bend = 0;           // of a shot: 0 free, 1 or 2 one side
  bool flag_21 = false;             // of a shot: a flag of the command, meaning not established. Of a pass: nobody helped
  bool chip = false;                // of a shot
  uint8_t low_loft = 2;             // 0: a lofted pass goes high. 1: a low one was chosen; 2: nobody decided
  bool with_backspin = false;       // of a through pass along the ground: it leaves the ground a little and stops soon
  float flatness = 0;               // of a lofted pass, 0 to 1
  bool clears_opponent = false;     // a lofted pass that has to pass over somebody
  bool low_cross = false;           // a cross with strong forward roll. What asks for it is not established
  int8_t bounces = 1;               // for BounceInTime
  bool rising_arrival = false;      // for BounceInTime: at the target after the last bounce on the way up, not down
  KickMethod method = KickMethod::None;

  // ReachInTime
  float rise = 0;
  float most_arrival_speed = 0;
  int32_t frames = 0;
  float arrival_height = 0;         // metres; above 0 the pass is lofted
  float final_rise = 0;             // when not 0, replaces the rise at the end
  float most_speed = 0;
  // BounceInTime
  int32_t bounce_frames = 0;
  // ArriveWithSpeed
  float least_start_speed = 0, most_start_speed = 0, least_rise = 0, most_rise = 0, arrival_speed = 0;
  // FixedSpeed
  float fixed_speed = 0, fixed_least_rise = 0, fixed_most_rise = 0;
  // Given: metres per frame
  Vec3 given_velocity;
  // ShotAtHeight: metres per second
  float shot_most_speed = 0, shot_least_speed = 0, shot_arrival_speed = 0, shot_rise = 0, shot_least_rise = 0, shot_height = 0;
  // Lob
  float lob_peak = 0, lob_least_speed = 0, lob_most_speed = 0;
  // DropAtTime
  int32_t drop_frames = 0;

  // Spin in revolutions per second, relative to the flight; without a value of its own the kind decides.
  bool has_roll = false, has_side_spin = false;
  uint8_t no_spin_kind = kUsualSpin;
  uint8_t unused = 0;               // no padding: the record is part of the match state
  float roll = 0, side_spin = 0, spin_about_flight = 0;

  BodyContact contact;
  KickNote note{.aim = {0.0f, -1.0f, 0.0f}, .second = {0.0f, -1.0f, 0.0f}};  // its aim is the target
};
static_assert(sizeof(BodyContact) == 36 && sizeof(KickRecord) == 4 * 4 + 43 * 4 + sizeof(BodyContact) + sizeof(KickNote));  // groups of flags, numbers

// What the methods read besides the record.
struct KickSetting {
  const BallPath& path;
  const BallConstants& constants;
  const BallWorld& world;
  float receiver_height = 0;              // metres
  bool low_lofted_pass = false;       // two properties of the kicker (bits 17 and 13 of their live data +64); probably player skills
  bool weighted_pass = false;
};

struct Kick {
  Vec3 velocity;  // metres per frame
  Vec3 spin;      // as launch_ball takes it
};
Kick solve_kick(const KickRecord& record, const KickSetting& setting);
KickRecord as_given(KickRecord record, const Kick& kick);  // the solved kick as the ball takes it

}  // namespace pes::match
