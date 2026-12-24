// The movement a player kicks with. An animation is chosen first; its type decides much of the kick: how fast, how high and with which spin.
// Ports the table of kick types (0x14344E380), the direction zones (0x140723DE0) and the limits of the rise (0x14071E050).
// fidelity: exact against the original functions run in the emulation oracle (docs/me/slice-a.md).
#pragma once

#include <cstdint>

#include "match/ball_path.h"

namespace pes::match {

struct KickType {
  uint8_t speed_class = 0;    // row of the speed limits (kick_speed.cpp)
  uint8_t rise_class = 0;
  uint8_t technique = 0;      // 0 and 1 headers, 2 instep, 4 shots; 3, 5 to 13: meaning not established
  uint8_t contact_group = 0;  // 3 headers; 0 to 2 the rest. Decides how easily the ball is met badly
};
inline constexpr int kKickTypes = 150;  // 1 to 150
const KickType& kick_type(int type);    // a number outside gives the row of type 42

// Kinds of action. Only these three are kicks of open play that a player chooses freely.
inline constexpr int32_t kShortPass = 8, kLongPass = 9, kShot = 10;  // 8 and 9: probable
constexpr bool is_open_play_kick(int32_t action) { return action >= kShortPass && action <= kShot; }

struct KickMotion {
  int16_t type = -1;       // -1: no movement chosen
  int8_t height_step = 0;  // probable: how high the ball is met, 0 on the ground to 6
  int8_t zone = 0;         // where the kick goes, seen from the body: 9 ahead, 13 to one side, 4 to the other, 0 and 17 behind
  int8_t swing = 0;        // 0 short, 1 full
};
// What the kick rules use when no movement is chosen.
KickMotion or_default(const KickMotion& motion, int32_t action);

// `angle`: from the body's direction to the kick's, -180 to 180. `ball_from`: the same for the ball's way.
int8_t kick_zone(float angle, int type, float ball_from);
constexpr bool behind(int zone) { return zone == 0 || zone == 2 || zone == 15 || zone == 17; }

// Groups of kick types.
constexpr bool in(int value, int least, int most) { return value >= least && value <= most; }
constexpr bool special_header(int type) { return in(type, 10, 13) || in(type, 121, 134); }  // a group of its own in several rules; what its headers have in common is not established
constexpr bool with_backspin(int clip_request) { return in(clip_request, 4, 6) || clip_request == 8 || clip_request == 11; }

// Numbers of the player skills that kicks ask for. The names follow from the effect of each: probable.
enum class Skill : uint8_t {
  Heading = 6,
  LongRangeCurler = 7,
  ChipShotControl = 8,
  Backheel = 9,             // kicks of technique 5 and 6
  KnuckleShot = 10,         // technique 8
  FirstTimeShot = 11,
  OneTouchPass = 12,
  PinpointCrossing = 14,
  AcrobaticBackheel = 24,   // technique 5 and 6 with clip request 8. Meaning not established
  LowDrivenShot = 31,       // clip request 11. Meaning not established
  LongRangeShooting = 39,
  WeightedPass = 40,        // clip request 3 or 4. Meaning not established
};

// What the kick rules read of the player.
struct KickAbilities {
  uint8_t finishing = 0, low_pass = 0, lofted_pass = 0;
  uint8_t heading = 0, curl = 0, weak_foot = 0, strength = 0, kicking_power = 0;  // weak_foot 0 to 3. strength: probable
  bool left_footed = false;
  uint64_t skills = 0;  // one bit each
  bool has(Skill skill) const { return (skills >> static_cast<int>(skill) & 1) != 0; }
};
struct Kicker {
  KickMotion motion;
  int32_t action = 0;
  uint16_t clip = 0;            // number of the animation
  uint8_t clip_request = 0;     // meaning not established
  bool with_left = false;       // the foot of this kick
  bool clip_known = false;      // the animation table has a clip for this kick
  Vec3 position, last_position;
  Vec3 run;                     // metres per frame
  float run_direction = 0;      // degrees
  float facing = 0;             // of the body, at the start of the movement
  float facing_at_kick = 0;
  float approach = 0;           // from 0.2 on every kick has a full swing. Meaning not established
  float turned_from = 0;        // degrees
  float turned_share = 0;
  float stance = 720;           // degrees; the zone of the kick is counted from here. From 360 on: not set. Meaning not established
  float run_kmh = 0;            // of the movement
  float run_effort = 0;         // 0 to 100: how much of a run above 11 km/h counts. Meaning not established
  uint8_t state = 0;            // of the movement; up to 1 the player stands or walks (probable)
  bool short_hop = false;       // the ball is met right after a bounce (probable)
  bool with_the_ball = false;   // from an earlier look at this kick's speed (kick_speed.h)
  KickAbilities abilities;
};
// A header that the animation table knows.
inline bool is_header(const Kicker& k) { return k.clip_known && is_open_play_kick(k.action) && kick_type(k.motion.type).technique <= 1; }

struct RiseLimits {
  float least = 0, most = 0;  // degrees
};
RiseLimits rise_limits(const Kicker& kicker, const BallPath& path, const BallWorld& world);

}  // namespace pes::match
