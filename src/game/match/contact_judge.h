// What a collision does to a player: nothing, a stagger, or a fall.
// Source: PES2021.exe 1.01.00, 0x140842D20 (how hard), 0x140843C50 (depth), 0x140843A20 (speed), 0x140844540 (falls at once), nine cancelling rules from the
// table 0x14348CAB0; 0x1408440F0 (whether he notices it), 0x140A6DD30 (room between two); the limits come from the section contact.o of the game's constant_player.bin.
#pragma once

#include <array>
#include <cstdint>
#include <span>

#include "match/pitch_math.h"

namespace pes::match {

// Limits: first index 0 the other one does neither, 1 he tackles standing, 2 he slides; second index 0 a leg was hit, 1 the body.
struct ContactLimits {
  bool falls_at_once = false;
  float rush = 0;                                      // km/h from which a hit on the body counts as deepest
  std::array<std::array<float, 2>, 3> stagger{}, fall{};  // depth, metres
  float bent_in_air = 0, bent = 0, bent_body = 0, bent_by_tackle = 0;  // metres a joint may be carried off before he falls
  float fall_speed = 0, stagger_speed = 0;             // closing speed, km/h
};
ContactLimits decode_contact_limits(std::span<const uint8_t> section);

// One of the two. Marks and numbers are the original's; names of the marks come from their use (guess).
struct Collider {
  int32_t action = 2, action_before = 2;
  int32_t clip = -1, frame = 0;
  int32_t touch = 0;                     // frame of the touch this action is about; 0: none
  int32_t last_touch = -1;               // of the clip; -1: none
  int32_t jumps_from = -1, lands = -1;   // of the clip; -1: none
  int32_t limb = 0;                      // joint he reaches with
  int32_t phase = 0;                     // of a tackle
  int32_t duel_frames = 0, duel_form = 0;
  int32_t brought_down_by = 255;         // who made him stagger
  int32_t stagger_side = 2;              // leg the stagger in progress belongs to; 2: none. No stagger of the original's names another one (0x14072FF20, 0x140730225)
  int32_t work = 0;                      // PlayerPace::work
  int32_t strength = 0;                  // Physical Contact, as it is now
  bool reaches = false, lunges = false, let_go = false, held = false;  // 0x8000, 0x10000, 0x200, 0x100000
  bool in_air = false;                   // his body is being lifted, BodyLift
  bool still_mixing = false, keeper = false, owns_ball = false;
  float facing = 0, speed = 0;           // speed: km/h, of his movement
  float head = 0;                        // height in this clip, metres
  Vec3 place, run, reaches_to;           // run: metres in this frame, without what others pushed
};

constexpr bool stumbles(int32_t clip) { return clip >= 4377 && clip <= 4381; }  // his clip: held back from behind while he runs with the ball

struct Collision {
  int32_t other = 255;                   // number of the other player
  int32_t own_part = 7, other_part = 7;  // joints; 1 to 3 and 4 to 6: the legs, 12, 13, 16, 17: the hands
  bool shin_3 = false, shin_6 = false;   // parts 2 and 5 of his were touched in this frame
  float depth = 0;                       // as recorded, metres
  Vec3 place;
  bool touched = false;                  // the bodies met, not only their surroundings
  bool pushed = false;                   // he was moved by it
  Vec3 shift;                            // by how much, metres
  std::array<float, 4> bent{};           // how far others carried off pelvis, both feet and head, metres; the pelvis without the push itself, 0x140842BE0
  float towards_other = 0, from_other = 0;  // direction from him to the other one, and back
  bool finer = false;                    // his body is the finer one, the other's at least partly
};

// His joints now, metres. standing: height of the joint when he stands.
struct ColliderPose {
  float foot_3 = 0, foot_6 = 0, head = 0, pelvis = 0;
  float foot_3_ahead = 0, foot_6_ahead = 0;  // seen from his place and direction
  float size = 1;                            // of his body
  std::array<float, 9> standing{};
};

inline int32_t leg_of(int32_t part) { return part <= 0 || part > 6 ? 2 : part <= 3 ? 1 : 0; }  // 0x140843C30; 2: not a leg
float closing_speed(const Collider& own, const Collider& other, float rate);  // km/h
// Whether the collision counts for him at all.
bool notices_collision(const Collider& other, const Collision& met, bool same_team);
// The ball that has met his body in the last frame.
struct BallBlow {
  int32_t part = 0;                    // BallReport::body_detail
  Vec3 velocity;                       // before it met him, m/s
  std::array<bool, 2> at_hips{};       // BallReport::at_hips
  int32_t ball_use = 13;               // his own, as MoveNeighbour
};
bool staggers_from_ball(const Collider& own, const BallBlow& ball);
// 0 nothing, 1 and 2 a stagger, 3 a fall.
int32_t collision_result(const Collider& own, const Collider& other, const Collision& met, const ColliderPose& pose, const ContactLimits& limits, float rate);

}  // namespace pes::match
