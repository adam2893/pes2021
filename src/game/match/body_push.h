// Two players run into each other: how deep their trunks overlap, who gives way, and how far.
// Source: PES2021.exe 1.01.00, 0x1408C31C0 (push), 0x140A6D670 (share); the shape of the trunk from the table that 0x1408C4740 uses. The original lets a general
// physics engine find the overlap; here it is worked out from the two shapes.
// fidelity: exact for share and push; the overlap within 0.1 mm of the original's in the scene that was compared (docs/me/slice-c.md).
#pragma once

#include <optional>
#include <span>

#include "formats/anim/rotation.h"
#include "match/pitch_math.h"

namespace pes::match {

inline constexpr float kTrunkRadius = 0.405f, kTrunkLength = 0.6f;  // metres

struct Trunk {
  Vec3 middle;
  anim::Rotation turned;  // its long way is y
};
struct Overlap {
  float depth = 0;  // metres
  Vec3 away;        // from the other one, length 1
};
std::optional<Overlap> overlap(const Trunk& own, const Trunk& other);

// How he stands in a contact, and what counts in it. The numbers are the original's (0x1406F6CE0); names are given where the meaning is read.
enum class Footing : int32_t { usual = 0, unsteady = 4, begins_run = 5, shields = 6 };  // 1 to 3 without a name
struct BodyInContact {
  Footing footing = Footing::usual;
  int32_t team = 0;
  int32_t strength = 0;       // Physical Contact, as it is now
  int32_t frame = 0;          // of his movement
  bool in_touch = false;      // (action state +60; name from its use, a guess)
  bool off_balance = false;   // dives, staggers or falls
  bool dodges = false;        // action 21 while he does not own the ball
  bool gives_no_way = false;  // a flag of the action that only one kick-off action has
  bool at_ball = false;       // owns the ball, or is the one of his team who goes for it
  bool owns_ball = false;
  float radius = 0.25f;       // how much room he takes at present; the rest of an opponent's trunk may overlap with it
  Vec3 step;                  // metres in this frame
  Vec3 expected;              // MovingPlayer::expected_step
  Vec3 shifted;               // by others, in the frame before
};
// The part of the push that `own` takes, 0 to 1.
float share_of_push(const BodyInContact& own, const BodyInContact& other, float rate);

struct TrunkContact {
  BodyInContact other;
  Overlap with;
};
// How far all contacts of this frame together push him. `early`: in the first five seconds of play, or in phase 3 of the match (without a name yet).
std::optional<Vec3> pushed_by(const BodyInContact& own, std::span<const TrunkContact> contacts, bool early, float rate);

}  // namespace pes::match
