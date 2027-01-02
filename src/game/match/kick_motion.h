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

// Kinds of action that kick the ball (the original has a class for each group: Kick, KickoffKicker, Throwin..., FreeKick, QuickRestartKick,
// CornerKick, PenaltyKick, GoalKick...). Only the first three are kicks of open play that a player chooses freely.
enum KickAction : int32_t {
  kAirPass = 8,  // also crosses and clearances
  kGroundPass = 9,
  kShot = 10,
  kKickOff = 25,
  kThrowIn = 27,
  kLongThrowIn = 28,
  kFreeKickPass = 31,
  kFreeKickCross = 32,
  kFreeKickShot = 33,
  kSecondFreeKickPass = 37,  // what sets 37 to 39 apart from 31 to 33 is not established
  kSecondFreeKickCross = 38,
  kSecondFreeKickShot = 39,
  kQuickRestartReady = 40,
  kQuickPass = 41,
  kQuickAirPass = 42,
  kQuickShot = 43,
  kCorner = 50,
  kCornerPass = 51,
  kPenalty = 54,
  kGoalKick = 63,
  kGoalKickPass = 64,
  kPunt = 65,          // of the goalkeeper, as the next two
  kKeeperThrow = 66,
  kDropsBall = 68,     // out of his hands, to go on with his feet
};
constexpr bool is_open_play_kick(int32_t action) { return action >= kAirPass && action <= kShot; }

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
constexpr bool of_stretch(int type) { return in(type, 14, 16) || in(type, 135, 142); }
constexpr bool of_reach(int type) { return type == 17 || type == 19 || type == 20 || type == 26 || in(type, 143, 147); }
constexpr bool with_backspin(int clip_request) { return in(clip_request, 4, 6) || clip_request == 8 || clip_request == 11; }

// Numbers of the player skills that kicks ask for, with the names that the game shows. From the community's list of the bits (found by editing one
// skill at a time); the effects of all of them fit.
enum class Skill : uint8_t {
  ScissorsFeint = 0,
  FlipFlap = 1,
  MarseilleTurn = 2,
  Sombrero = 3,            // lifts the ball over an opponent
  CutBehindAndTurn = 4,
  ScotchMove = 5,
  Heading = 6,
  LongRangeDrive = 7,
  KnuckleShot = 8,
  AcrobaticFinishing = 9,  // kicks of technique 5 and 6
  HeelTrick = 10,          // technique 8
  FirstTimeShot = 11,
  OneTouchPass = 12,
  WeightedPass = 13,       // lofted passes with backspin
  PinpointCrossing = 14,
  OutsideCurler = 15,
  Rabona = 16,
  LowLoftedPass = 17,
  LowPunt = 18,
  LongThrow = 19,
  LongKeeperThrow = 20,
  AcrobaticClear = 24,     // technique 5 and 6 with clip request 8
  Interception = 36,       // the name is probable: defenders have it, and it shortens their reaction to a pass to the man whom they look after
  FightingSpirit = 27,     // headers of technique 1 below the knee
  NoLookPass = 28,
  PenaltySpecialist = 29,
  PenaltySaver = 30,
  ChipShotControl = 31,    // clip request 11
  StepOnSkillControl = 32,
  DippingShot = 33,
  RisingShot = 34,
  HighPunt = 35,
  DoubleTouch = 37,
  CrossOverTurn = 38,
  LongRangeShooting = 39,
  ThroughPassing = 40,     // clip request 3 or 4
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
