// The part of a player's frame that takes a ball: the trap (player_trap.h) sees the match through this, and its touch goes to the solver of the ball's flight.
// fidelity: behavioural where the original looks at the posed body: whether he reaches the ball is judged from the place where the clip has the ball at its
// touch, within the reach the original allows for that part of the body; and the part itself is taken to meet the ball head-on and to move as he does.
// Not included: opponents who are about to come to the ball (TrapView::Other::frames_to_ball), and what kinds of traps player_trap.h leaves out (`missing`).
#pragma once

#include "match/player_frame.h"
#include "match/trap_touch.h"

namespace pes::match {

// How fast he is, 1 to 5, as others see it; for TrapView::gait. 0x1406D8BF0
uint8_t gait_of(const PlayerMovement& motion, float kmh);
constexpr bool gait_stands(int32_t gait) { return gait == 1 || gait == 5; }

class TrapFrame {
 public:
  // The arguments must outlive the object. `around`: the player as he is before this frame; its `action` has to follow a change.
  TrapFrame(MatchState& state, const PlayerTraits& traits, const MoveSituation& around, const PlayerSetting& setting);
  TrapFrame(const TrapFrame&) = delete;
  TrapFrame& operator=(const TrapFrame&) = delete;

  // Looks for a movement for the ball that comes. False: not now, he can be asked again in the next frame.
  bool begins(const TrapOrder& order);
  // One frame of it. `next`: how he would dribble on. In `leaves_for`: the action that takes over; a dribble does so in this very frame, and then nothing of
  // him has moved yet.
  PlayerFrame play(const DribbleSituation& dribbling, const DribbleOrder& next, const TrapOrder& order, std::optional<int32_t>& leaves_for);
  bool may_leave(int32_t action) const;
  // The trap ends because something else begins. Returns MoveSituation::speed_class for it.
  int32_t end() const;

 private:
  bool reaches_ball(int32_t touch) const;
  TouchBody body_at_touch() const;
  void touch_ball(const TrapAround& around, PlayerFrame& out);

  MatchState& state_;
  const PlayerTraits& traits_;
  const MoveSituation& s_;
  const PlayerSetting& setting_;
  const Performer performer_;
  PlayerMovement& motion_;
  PlayerBody& body_;
  PlayerAction& action_;
  MatchRandom& random_;
  TrapView view_;
};

}  // namespace pes::match
