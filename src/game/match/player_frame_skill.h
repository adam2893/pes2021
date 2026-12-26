// The part of a player's frame that does a skill move: the movement (player_skill.h) sees the match through this, and its touches go to the solver of the
// ball's flight.
// fidelity: behavioural where the original looks at the posed body: whether he reaches the ball is judged from the place where the clip has the ball at its
// touch. What player_skill.h leaves out comes back as `missing`.
#pragma once

#include "match/player_frame.h"

namespace pes::match {

class SkillFrame {
 public:
  // The arguments must outlive the object. `around`: the player as he is before this frame; its `action` has to follow a change.
  SkillFrame(MatchState& state, const PlayerTraits& traits, const MoveSituation& around, const PlayerSetting& setting);
  SkillFrame(const SkillFrame&) = delete;
  SkillFrame& operator=(const SkillFrame&) = delete;

  // The movement for what he is asked to do, if there is one in this frame.
  SkillDecision decide(const SkillOrder& order) { return choose_skill(order, motion_, view_, action_.skill.draw, random_); }
  // Begins it. False: he goes on as he is.
  bool begins(const SkillOrder& order);
  // One frame of it. `next`: how he would dribble on. `asked_again`: he is asked for a skill move in this frame. In `leaves_for`: the action that takes over;
  // a dribble does so in this very frame, and then nothing of him has moved yet.
  PlayerFrame play(const DribbleSituation& dribbling, const DribbleOrder& next, bool asked_again, std::optional<int32_t>& leaves_for);
  bool may_leave(int32_t action) const;
  // The skill move ends. Returns MoveSituation::speed_class for what follows.
  int32_t end();

 private:
  bool reaches_ball(int32_t touch) const;
  void touch_ball(const KickRecord& planned);

  MatchState& state_;
  const PlayerTraits& traits_;
  const MoveSituation& s_;
  const PlayerSetting& setting_;
  const Performer performer_;
  PlayerMovement& motion_;
  PlayerBody& body_;
  PlayerAction& action_;
  MatchRandom& random_;
  SkillView view_;
};

}  // namespace pes::match
