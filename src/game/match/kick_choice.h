// What a player's touch does to the ball: the action and its aim choose the kick, the solver makes speed and spin of it, the error spoils it.
// Ports the choice (0x1406E47A0 without its statistics), the first touch of a movement with several (0x1407198E0) and the step that solves and
// spoils the kick (0x1406E2EA0 without the rumble of the controller).
// fidelity: exact against the original functions run in the emulation oracle (docs/me/slice-a.md).
// Not ported: goalkeepers, tackles and dribbling. They stop with UnsupportedKick.
#pragma once

#include <optional>
#include <span>
#include <stdexcept>

#include "match/ground_pass.h"
#include "match/kick_error.h"
#include "match/lofted_pass.h"
#include "match/restart_kicks.h"
#include "match/shot.h"
#include "match/through_pass.h"

namespace pes::match {

// All from the game's constant files.
struct KickTuning {
  GroundPassConstants ground;
  LoftedPassConstants lofted;
  CrossConstants cross;
  ThroughPassConstants through;
  ShotConstants shot;
  PenaltyConstants penalty;
  ThrowInConstants throw_in;
  bool goal_kick_own_power = false;  // see goal_kick
};

// The kind of aim, as far as it chooses the kick. The numbers are the game's.
enum AimKind : int32_t {
  kAimCross = 19,
  kAimClearance = 21,
  kAimThroughPass = 24,
  kAim27 = 27,        // meaning not established
  kAimPush = 28,
  kAimFreeKick = 93,  // a shot that takes the rules of a direct free kick
  kAimLowCross = 97,  // meaning not established; the same rules as a cross
};

// The second touch of a movement with several, from the animation.
struct NextTouch {
  Vec3 way;             // metres, from this touch to that one, seen by a player who faces 0 degrees
  float turn = 0;       // degrees: the player's own turn until then
  int32_t frames = 0;   // of the animation
  float pace = 1;       // frames of the animation per frame of the match
};

// A goalkeeper who plays the ball out of his hands (keeper_kicks.h).
struct FromHands {
  struct Falls { Vec3 place; int32_t frames = 0; };
  int32_t style = 0;      // of the punt, 0 to 3, or of the throw, 0 to 10
  int32_t limb = 0;       // Contact::part that meets the ball
  bool in_play = true;    // MoveMatch::phase is 1
  std::optional<Falls> to_foot;   // of a punt: his hand lets go of the ball, and his foot is to meet it there
};

// Everything that a touch reads. Views on the match, owned by the caller.
struct KickScene {
  int32_t player = 0;  // who kicks
  const Kicker& kicker;
  int32_t aim_kind = 0;
  const KickCommand& command;
  const KickErrorSetting& error;  // holds the settings for the speed and the spin of the kick
  const BallConstants& ball;
  const GoalFrame& goal;
  const PitchView& pitch;
  const SetPieceSetting& set_piece;
  const KickTuning& tuning;

  // Passes
  int32_t help_level = 0;            // of the user who steers the player, see PassHelp
  bool to_nearest_mate = false;      // see GroundPassSetting
  float receiver_distance_squared = 0;
  float least_power = 0;             // see LoftedPassSetting
  // Shots
  ShotStyle style;
  std::optional<float> keeper_distance;
  float distance_to_goal = 0;
  std::span<const ShotOpponent> opponents;
  bool may_move_aim = true;  // see ShotSetting
  // Restarts
  bool taker_by_user = false;        // a user steers one of the two takers of a free kick
  bool set_play = false;             // match phase 3. Which one is not established

  FromHands from_hands;
  std::optional<NextTouch> next_touch;  // set at the first of a movement's touches: the player plays the ball to himself
  bool staged = false;                  // the kick belongs to a staged scene and goes as planned (probable)
  std::optional<int16_t> kick_type;     // see KickRecord
  uint8_t weak_foot_use = 0;            // 0 to 3
  std::array<uint32_t, 2> of_action{};  // see KickRecord
};

struct UnsupportedKick : std::runtime_error {
  using std::runtime_error::runtime_error;
};

struct ChosenKick {
  KickChoice kick;
  bool request_done = false;    // the pass to the nearest mate has taken place: to_nearest_mate ends
  bool with_left_next = false;  // see draw_next_foot
};
ChosenKick choose_kick(const KickScene& scene, MatchRandom& random);

// Every touch of a player draws anew from his stronger foot and the use of the weak one: true is the left foot. What it is for is not established.
bool draw_next_foot(uint8_t weak_foot_use, bool left_footed, MatchRandom& random);

struct PlayedKick {
  KickRecord record;               // the result as a given velocity, ready for the ball (take_touches)
  bool with_the_ball = false;      // see kick_speed.h
  std::optional<FootKick> foot;    // of a kick in open play: what went wrong
};
// `balance`: see add_kick_error.
PlayedKick play_kick(const KickScene& scene, const KickChoice& choice, const Touch& touch, const LosesBalance& balance, MatchRandom& random);

}  // namespace pes::match
