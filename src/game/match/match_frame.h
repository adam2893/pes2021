// One frame of a match, as far as it is ported: the ball, everything it runs into, and the kicks of the players. The order is the original's
// (watched in a running match, docs/me/slice-a.md "Order of a frame for the ball").
// fidelity: each part as its own header says; the search for obstacles is behavioural (ball_collision.h).
#pragma once

#include <optional>
#include <span>

#include "match/ball_collision.h"
#include "match/match_state.h"

namespace pes::match {

// What stays the same during a match.
struct Stadium {
  const BallConstants& ball;
  const PitchMeasures& pitch;
  const GoalNet& net;
  std::span<const Solid> solids;  // goals, boards and stands
  BallWorld world;
  int8_t surface = 1;             // of the pitch in this weather
};

// What the ball needs to know about the players and the state of play in this frame. Later slices compute it.
struct AroundBall {
  PitchSituation situation;
  std::array<PlayerAtBall, kPlayers> players;
  std::array<Limbs, kPlayers> limbs;
  std::array<Hips, kPlayers> hips;
  std::span<const BodyPart> rods;     // of the players near the ball (rods_at_ball), the newest last
  std::span<const Contact> bodies;    // contacts found elsewhere, with players and corner flags, the newest first
  int holder = kNoPlayer;             // the first player whose action holds the ball
  LastTouch last_touch;
  int first_team = 0;                 // see TouchSetting
  bool late_touches = false;
  uint8_t play_step = kLastPlay;      // see PlayStep; contacts only from kPlay on
  bool scene_moves_ball = false;      // a running scene gives `in_scene`
  bool stopped = false;               // the match stands still
  bool controlled = false;            // a player has the ball: its landings do not matter
  float pace = 1;                     // points of the path per frame, less in slow motion
  bool ball_hidden = false;           // not drawn in this frame
  std::optional<Vec3> in_scene;       // see BallFrameSetting
};

// The first half: everybody now reads what the last frame wrote, and nobody has kicked yet.
void begin_frame(MatchState& state);

// In between the players kick. They read the published path and leave a record in `state.kicks` (play_kick in kick_choice.h) or take the ball in
// their hands (`state.held_ball`).

// The second half: the ball moves on, meets obstacles, bodies and feet, and its new path is ready.
void finish_ball_frame(MatchState& state, const Stadium& stadium, const AroundBall& around);

// What the match calls the touch when the ball has met a part of a player's body: he slid, tackled or blocked with the leg it met, or was only in its way. In the numbers of
// MoveMatch::touch_kind; `limb` is the one his movement plays the ball with (limb_at_ball). 0x140A18690
int32_t kind_of_contact(int32_t part, int32_t action, int32_t limb);

// The part of the one who has touched the ball that it met in this frame; 0 when his movement drew the ball to it without. Of a kick that did not have the ball cleanly the
// original notes the number of his action here (Ball::body_detail). 0x140A18940, 0x140A18690, 0x140A19120
int32_t touched_part(const Ball& ball, const BallControl& control);

}  // namespace pes::match
