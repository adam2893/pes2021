// One frame of a dodge: whether he has to get out of somebody's way, or of the ball's, a net's or a post's; how he begins, how he turns meanwhile, and when something else may follow.
// Source: PES2021.exe 1.01.00, 0x140A06DD0 (the order in which he looks), 0x140A089E0 (of whom he takes notice), 0x14073CBC0 (may begin), 0x140734A80 with 0x14073D260 (begins; a frame), 0x14073B680 (gives way), 0x140734A30
// (the end), 0x14073B490 with 0x14073B3F0 (the other one gets the ball).
// fidelity: the choice as dodge_choice.h and dodge_aside.h say; the rest is behavioural, compared with recorded dodges (docs/me/slice-c.md). Not ported: that a player with an arm on his opponent does
// not dodge.
#pragma once

#include <optional>

#include "match/dodge_aside.h"
#include "match/dodge_choice.h"
#include "match/player_frame.h"

namespace pes::match {

// One of the last five who had the ball, nobody counted as one of them, was he, and those after him together had it for at most so many frames.
bool had_ball_lately(const BallHistory& history, int32_t player, int32_t frames);
// He has played the ball already, or his tackle or slide will before the player's own touch. `frame`: of the match.
bool gets_ball_first(const BallHistory& history, const DodgeBody& him, const DodgeBody& own, const BallPath& ball, int32_t frame, float rate);

class DodgeFrame {
 public:
  DodgeFrame(MatchState& state, const PlayerOrder& order, const PlayerTraits& traits, const MoveSituation& around, const PlayerSetting& setting);

  // When his present action lets go of him; takes random numbers. `work`: his decision of the last frame; `guards`: a goalkeeper who has other things to do (Unasked) only stops at a net.
  bool begins(int32_t work, bool guards);
  void begin();
  void play(std::optional<int32_t>& next);
  bool may_leave(int32_t action) const;   // for that one
  int32_t end() const;                    // PlayerAction::speed_class
  int32_t work() const;                   // the number of the decision that this dodge counts as, once it has begun,
  std::optional<Vec3> heads_for() const;  // and where that sends him, if anywhere new

 private:
  DodgeBody body_of(int32_t player) const;
  bool evades(int32_t player);
  bool goes_aside(int32_t work, bool guards);
  void begin_aside();
  bool turns_off_net();
  int32_t nearest_mate() const;
  int32_t row_at_start();
  void turn_and_glide(int32_t touch, bool out_of_ball_action);
  std::optional<float> faces() const;

  MatchState& state_;
  const PlayerOrder& order_;
  const PlayerTraits& traits_;
  const MoveSituation& s_;
  const PlayerSetting& setting_;
  const Performer performer_;
  PlayerMovement& motion_;
  PlayerBody& body_;
  PlayerAction& action_;
  MatchRandom& random_;
  struct AsidePlan { Aside aside; AsideStart start; };
  std::optional<AsidePlan> aside_;
  Dodge chosen_;
  int32_t other_ = kNoPlayer;
  BodyOrder asked_;
};

}  // namespace pes::match
