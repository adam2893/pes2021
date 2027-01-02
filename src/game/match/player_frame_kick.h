// The part of a player's frame that kicks: the kick (player_kick.h) sees the match through this, and its touch goes to the solver of the ball's flight.
// fidelity: behavioural where the original looks at the posed body: whether the foot reaches the ball is judged from the place where the clip has the ball
// at its touch, and a foot counts as too fast to leave the ball its own spin.
// Not ported: a movement that touches the ball twice (`missing`).
#pragma once

#include "match/body_parts.h"
#include "match/kick_break.h"
#include "match/kick_choice.h"
#include "match/player_frame.h"

namespace pes::match {

// The players as decisions see them.
// shortcut: nobody counts as a midfielder; fill it in with the formation (slice D).
PitchView view_of(const MatchState& state, const PlayerSetting& setting, const MoveMatch& match);

class KickFrame {
 public:
  // The arguments must outlive the object. `around`: the player as he is before this frame; its `action` has to follow a change.
  KickFrame(MatchState& state, const PlayerTraits& traits, const MoveSituation& around, const PlayerSetting& setting);
  KickFrame(const KickFrame&) = delete;
  KickFrame& operator=(const KickFrame&) = delete;

  // Whether a kick of that kind is under way that the command belongs to: its touch is still to come.
  bool goes_on(const KickOrder& order) const;
  // Looks for a movement for a new kick. False: not now, he can be asked again in the next frame.
  bool begins(const KickOrder& order);
  // The same question of somebody who still decides: the match frames until his foot would be at the ball. It counts as the look of this frame.
  std::optional<int32_t> tries(const KickOrder& order);
  // One frame of the kick. `order`: the command of this frame, if there is one; `next`: where he is to go afterwards, `work` the number of that task.
  // In `leaves_for`: the action that takes over.
  PlayerFrame play(const KickOrder* order, const MoveOrder& next, int32_t work, std::optional<int32_t>& leaves_for);
  // The kick ends because something else begins. Returns MoveSituation::speed_class for it.
  int32_t end();
  // A goalkeeper plays the ball out of his hands, as his KickMemory has it, with this number of the movement's touches.
  void plays_from_hands(const FromHands& hands, int32_t touch);
  // After the pose: whether the ball is touched, and what comes of it.
  bool meets_ball();
  // The same for the strike of a penalty, with its error. `comes`: the movement has its touch in this frame.
  bool meets_penalty(bool comes);

 private:
  void look();   // brings the view up to date with what the kick has changed
  std::optional<uint8_t> pressed_by() const;
  KickAround around(const MoveOrder& next, int32_t work) const;
  KickSpoilers spoilers() const;
  Kicker kicker() const;
  Vec3 limb() const;
  bool reaches_ball() const;
  std::optional<Stumble> stumble(Mishit mishit) const;   // whether a badly met ball costs him his balance, and how he goes on
  PlayedKick play_ball(const FromHands& hands, const Touch& touch);
  void touch_ball(BallTouch touch);

  MatchState& state_;
  const PlayerTraits& traits_;
  const MoveSituation& s_;
  const PlayerSetting& setting_;
  const Performer performer_;
  PlayerMovement& motion_;
  PlayerBody& body_;
  PlayerAction& action_;
  MatchRandom& random_;
  PitchView pitch_;
  KickView view_;
  bool comes_ = false;   // the movement has its touch in this frame
};

// MoveNeighbour::ball_use of a player in that action.
int32_t ball_use(const PlayerAction& action);
// Where he means to go with the ball or sends it, as the others see it. The original keeps one way for all kinds of actions (byte 284 of the action's record).
float asked_way_of(const PlayerAction& action);

}  // namespace pes::match
