// How a kick goes wrong. The game first works out the perfect launch and spoils it when the foot meets the ball: the situation and the ability
// give each of direction, height and speed a limit, a spread and a likely side, and there are three ways to hit the ball badly.
// Ports the size of the error (0x14083CC30, with 0x1408413C0, 0x1408414A0 and 0x140840570), Kick_ApplyError (0x1408397A0) without the choice
// of the animation for a stumble, the limits that hold after it (0x14083C590) and the step that decides whether both take place (0x140717C50).
// fidelity: exact against the original functions run in the emulation oracle (docs/me/slice-a.md).
#pragma once

#include <optional>

#include "match/kick_ability.h"

namespace pes::match {

// What the error asks of the match beyond the spin of the kick.
struct KickErrorSetting {
  const KickSpinSetting& kick;
  float goal_half_width = 0, goal_height = 0;
  NearestOpponents opponents;
  struct Challenger {  // the nearest opponent
    uint8_t strength = 0;
    bool tackling = false;     // action code 72. Meaning probable
    uint8_t frames_since = 0;  // since his last action. Meaning not established
    float distance = 0;        // metres
  };
  std::optional<Challenger> challenger;
  std::optional<uint8_t> duel_strength;  // for a header: the strength of the opponent who jumped against the player during this movement
  bool by_user = false;                  // a person steers the player
  bool assisted = false;                 // this user's settings rule out badly met balls
  float stick_direction = 0;             // degrees, as the command holds it
  float pace = 0;                        // km/h of the movement's next step
  bool exact_direction = false;          // bit 0 of the command: the direction has no error
  bool aimed_at_height = false;          // bit 5 of the command: the height of the target counts as effort. Meaning not established
  bool to_goalkeeper = false;            // the kick goes to the goalkeeper of the own team (probable)
};

struct ErrorRange {
  float limit = 0;   // degrees, for the speed a share
  float chance = 0;  // of the positive side: right, high, fast
  float width = 0;   // of the bell curve
};
enum class Mishit : int32_t {
  BallTooFast = 0,
  AcrossTheRun = 1,
  BehindTheBody = 2,
  None = 3,
};
struct ErrorSize {
  ErrorRange direction, height, speed;
  Mishit mishit = Mishit::None;
  float share = 0;   // of the limit that the error reaches at least; 1 for a mishit
  float touch = 1;   // how much of the ball's own way the foot kills. Meaning probable
  bool with_the_ball = false;  // of the speed limits, which are worked out on the way
};
// `velocity`: the perfect launch, metres per frame.
ErrorSize kick_error_size(const Kicker& kicker, const Vec3& velocity, const KickErrorSetting& setting, MatchRandom& random);

// The kick as planned.
struct PlannedKick {
  Vec3 velocity;         // metres per frame
  Vec3 spin;             // as KickSpin::spin
  Vec3 aim;
  bool no_spin = false;  // a flight without spin was planned: the foot meets the ball in the middle
};
// A bad contact can cost the player his balance. The animation side decides that and picks the movement he goes on with; from then on that one
// counts for the kick, with clip request 15.
struct Stumble {
  uint16_t clip = 0;
  bool clip_known = false;
  uint8_t clip_touches = 0;  // see KickSpinSetting
  float pace = 0;         // see KickErrorSetting
};
struct SpoiledKick {
  Vec3 velocity;           // metres per frame
  Vec3 spin;
  Mishit mishit = Mishit::None;
  bool no_spin = false;    // the planned flight without spin takes place
  float turned = 0;        // degrees: the direction against the plan
  float raised = 0;        // degrees: the rise against the plan
  float faster = 0;        // metres per frame, against the plan
  float off_centre = 0;    // share of the ball's radius
  bool with_the_ball = false;  // see ErrorSize
};
SpoiledKick add_kick_error(Kicker kicker, const PlannedKick& plan, KickErrorSetting setting, const std::optional<Stumble>& stumble, MatchRandom& random);

// What the movement cannot do: more than 45 degrees aside of the body, or a rise and a speed out of its range.
struct LimitedKick {
  Vec3 velocity;
  bool with_the_ball = false;
};
LimitedKick limit_spoiled_kick(const Kicker& kicker, const Vec3& velocity, const KickErrorSetting& setting, MatchRandom& random);

// The foot meets the ball. Error and limits fall on the last touch of a movement only: the touches before it go as planned.
struct Touch {
  int number = 0;        // of this touch in its movement, from 0
  bool exempt = false;   // flag 0x80 of the action: spares action code 65 the error, which otherwise has it at every touch. Meaning not established
};
struct FootKick {
  SpoiledKick kick;
  bool spoiled = false;           // error and limits took place; otherwise only velocity, spin and no_spin of `kick` hold
  int next_touch = 0;             // number of the movement's next touch; it counts on only in open play and while touches are left
  std::optional<int32_t> pass;    // note for a pass: 0 kick type 31, 1 kick type 101, 2 technique 11. Meaning not established
};
FootKick kick_with_foot(const Kicker& kicker, const PlannedKick& plan, const KickErrorSetting& setting, const Touch& touch,
                        const std::optional<Stumble>& stumble, MatchRandom& random);

}  // namespace pes::match
