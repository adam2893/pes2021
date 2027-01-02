// The part of a player's frame that takes a ball: the trap (player_trap.h) sees the match through this, and its touch goes to the solver of the ball's flight.
// What the touch does to the ball is settled before he moves in the frame of the touch (0x14079BD10). The ball takes it as soon as one of his parts meets it, in that
// frame or a later one, or in that frame if it is near enough to where the clip has it (0x1406EDCE0).
// Not included: what kinds of traps player_trap.h leaves out (`missing`).
#pragma once

#include "match/player_frame.h"
#include "match/trap_touch.h"

namespace pes::match {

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
  // Afterwards, when he has moved: whether the ball takes his touch in this frame.
  bool meets_ball();
  bool may_leave(int32_t action) const;
  const TrapView& view() const { return view_; }
  // The trap ends because something else begins. Returns MoveSituation::speed_class for it.
  int32_t end() const;

 private:
  bool reaches_ball(int32_t touch) const;
  TouchBody body_at_touch() const;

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
  std::optional<int32_t> drawn_to_;   // the touch of the clip that this frame brings: the ball need not hit him
};

}  // namespace pes::match
