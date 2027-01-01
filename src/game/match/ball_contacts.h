// What bodies, goals and obstacles do to the ball: all contacts of a frame become one bounce.
// Ports 0x14086D6F0 with its helpers (0x14086F9B0, 0x14086FC60, 0x140A907C0, 0x144038E80).
// fidelity: exact against the original function run in the emulation oracle (docs/me/slice-a.md has the numbers and the limits).
// Not ported: finding the contacts, which the original leaves to its physics engine; the sound of the
// goal frame and the place the camera looks at.
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <span>

#include "match/ball_control.h"
#include "match/pitch_measures.h"

namespace pes::match {

// The game's numbers for what the ball touches.
enum class ContactKind : uint8_t {
  Grip = 2,         // a body that takes the ball instead of sending it back
  Body = 4,
  Boards = 6,
  OtherBody = 7,    // difference to Body not established; state 3 switches it off
  Surroundings = 9,
  Goal = 10,        // posts, bar and the frame behind
  CornerFlag = 11,
  Object13 = 13, Object14 = 14, Object16 = 16  // not seen in a match so far
};

struct Contact {
  ContactKind kind = ContactKind::Body;
  uint8_t part = 0;    // of the body: 3, 6, 7 and 8 are limbs with a direction of their own
  uint8_t state = 0;   // 1, 2 and 6: the body takes the ball
  int16_t player = kNoPlayer;
  float gap = 0;       // how far the ball is inside the surface, metres; `place` is half way
  Vec3 place;
  Vec3 normal;         // of the surface, towards the ball
  Vec3 object_place;   // where the body as a whole stands; only its x is used, for goals. Goals, boards and stands lie at 0
  Vec3 velocity;       // of the surface, metres per frame
};

struct Limbs {
  Quaternion part3, part6, part7, part8;
};

// Where the middle of a player's pelvis is and how it is turned.
struct Hips {
  Vec3 at;
  Quaternion turned;
  float size = 1;      // of his body
};
// Whether the ball touches his trunk or thighs right beside one of two points at his hips (0x1406E4290).
std::array<bool, 2> at_hips(std::span<const Contact> contacts, int32_t player, const Hips& hips);

struct ContactSetting {
  const BallPath& path;  // as it is after this frame's kicks
  const BallWorld& world;
  const GoalFrame& goal;
  std::span<const Contact> contacts;
  const std::array<Limbs, kPlayers>& limbs;
  bool match_runs = true;  // false while the match changes from one part of play to the next: no contacts then (PlayStep in ball_frame.h)
  int holder = kNoPlayer;  // the first player who holds the ball, and the part of him that has it (PlayerAtBall::limb)
  uint8_t holder_limb = 0;
};

// How hard the ball shakes the goal or a corner flag. For the presentation only.
struct Shake {
  uint8_t which = 0;  // bit 0: at positive x, bit 1: at positive z
  float height = 0;   // of the hit; a fixed one for the corner flag
  Vec3 push;
};
struct Shakes {
  std::optional<Shake> corner_flag, goal;
};

// Where on the way from `from` to `to` (0 to 1) something is `reach` away from an upright line through `centre`: twice, or never (-1). 0x140A907C0
struct Crossing {
  float first = -1.0f, second = -1.0f;
};
Crossing crossing(const Vec3& from, const Vec3& to, const Vec3& centre, float reach);

Shakes resolve_contacts(Ball& ball, const ContactSetting& setting);

}  // namespace pes::match
