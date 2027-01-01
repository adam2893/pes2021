// One frame of a goalkeeper who plays the ball out of his hands: a punt, a throw, or he drops it to go on with his feet.
// Source: PES2021.exe 1.01.00, actions 65, 66 and 68: 0x140749130 and 0x140744140 (may begin), 0x14074A3E0, 0x1407743F0 and 0x140749E70 (the movement), 0x140749200 with
// 0x140748550 (its frames), 0x140743AF0 (drops it), 0x140749B00 (from the hand to the foot), 0x1406EDCE0 and 0x140A18810 (the ball leaves him).
// fidelity: how the ball flies as keeper_kicks.h says; the rest is behavioural, compared with recorded punts, throws and drops (docs/me/slice-c.md).
// Not included: the row of the table for one way of playing a restart (8).
#pragma once

#include <optional>

#include "match/ball_in_hands.h"
#include "match/player_frame.h"
#include "match/player_frame_kick.h"
#include "match/player_move_rules.h"

namespace pes::match {

constexpr bool plays_from_hands(int32_t action) { return action == kPunt || action == kKeeperThrow || action == kDropsBall; }

class ReleaseFrame {
 public:
  ReleaseFrame(MatchState& state, const PlayerOrder& order, const PlayerTraits& traits, const MoveSituation& around, const PlayerSetting& setting);

  // Whether his present action lets go of him for what he is asked. `save_lets_go`: SaveFrame::lets_go_for, while he saves or picks up the ball.
  bool begins(bool save_lets_go) const;
  void takes_order();   // while it is under way: where to, as asked in this frame
  PlayerFrame play(std::optional<int32_t>& next);

 private:
  int32_t frame_of(int32_t of_30) const { return anim::match_frames(of_30, 1.0f, rate_); }
  int32_t cancel(int32_t clip, size_t n) const { return frame_of(info_.cancels.at(clip, n).frame); }
  int32_t held_until(int32_t clip, int32_t hold) const { return frame_of(info_.holds.at(clip, static_cast<size_t>(hold)).to); }
  float seconds() const { return seconds_played(body_, motion_.clip, performer_); }
  bool comes_now(int32_t frame) const { return comes_past(frame, seconds(), motion_.play_speed, rate_); }
  bool throws() const { return action_.kind == kKeeperThrow; }
  const Vec3& target() const { return action_.kick.command.wish.note.aim; }
  float way_to_target() const;                 // from his front, to one side
  bool room_ahead() const;                     // for a movement that leads him forward
  bool runs_forward() const;

  void begins_to_play();
  int32_t row();                               // of the clip table; sets the style and the row to break off with
  void starts(int32_t row, bool runs);
  void goes_on(std::optional<int32_t>& next);
  bool breaks_off(std::optional<int32_t>& next);
  bool turns_throw(float way);
  int32_t last_frame() const;
  void hands();
  void leads_hand(int32_t part, int32_t left);
  void lets_go(int32_t touch);
  void turns(float way);
  void begins_to_drop();
  void drops(std::optional<int32_t>& next);
  void change_clip(int32_t clip, float fade, float from = 0.0f);
  void plays_ball();

  MatchState& state_;
  const PlayerOrder& order_;
  const PlayerTraits& traits_;
  const MoveSituation& s_;
  const PlayerSetting& setting_;
  const anim::MotionInfo& info_;
  const Performer performer_;
  const float rate_;
  PlayerMovement& motion_;
  PlayerBody& body_;
  PlayerAction& action_;
  CaughtBall& caught_;
  ReleaseMemory& release_;
  BodyOrder asked_;
  ArmsOrder arms_;
  bool touches_ = false;                       // his hand lets the ball go in this frame, or his foot meets it
  std::optional<FromHands::Falls> to_foot_;
};

}  // namespace pes::match
