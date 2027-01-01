// One frame of a goalkeeper who saves: the step before it, the movement with its steering to the ball, what follows the touch, and how he gets up with the ball.
// Source: PES2021.exe 1.01.00, 0x14076ECB0 (begins) with 0x1407550E0, 0x14075C7C0 and 0x140747210; 0x14074AD00 (first step), 0x140755C50 (movement), 0x140757FB0 with
// 0x14081FC20 and 0x140763560 (after the touch), 0x14074DAC0 (has pulled out), 0x14074DD30 with 0x140759970 (gets up), 0x140754C20 (gives up); 0x1407556C0 (may begin); 0x1406EDCE0 (meets the ball).
// fidelity: the choice as save_choice.h says; the rest is behavioural, compared with recorded saves (docs/me/slice-c.md). What is not ported is listed there and marked below.
#pragma once

#include <optional>

#include "match/ball_pick_up.h"
#include "match/player_frame.h"
#include "match/save_change.h"
#include "match/save_choice.h"
#include "match/save_rise.h"
#include "match/save_touch.h"

namespace pes::match {

bool may_begin_save(const MatchState& state, int32_t player, SaveKind kind, const Performer& performer);   // his present action lets go of him for it
// The situation as the search for a save wants it: all but the order and SaveSituation::seen.
SaveSituation save_situation(const MatchState& state, const MoveSituation& around, const PlayerTraits& traits, const PlayerSetting& setting);

// The same for a ball that he bends down for. player_frame_pick_up.cpp
PickUpSituation pick_up_situation(const MatchState& state, const MoveSituation& around, const PlayerTraits& traits, const PlayerSetting& setting);

// The target, or the same distance straight aside when it lies further back towards the own goal than he. 0x14074ABD0
Vec3 not_back(const Vec3& place, const Vec3& target);

class SaveFrame {
 public:
  SaveFrame(MatchState& state, const PlayerOrder& order, const PlayerTraits& traits, const MoveSituation& around, const PlayerSetting& setting);

  bool begins() const;                         // whether his present action lets go of him for what he is asked
  void begin(std::optional<int32_t>& next);
  void play(std::optional<int32_t>& next);
  bool begins_pick_up() const;                 // the same three for a ball that he bends down for: player_frame_pick_up.cpp
  void pick_up(std::optional<int32_t>& next);
  bool lets_go_for(int32_t action) const;      // once he holds the ball: whether the save or pick-up is far enough for a punt (65) or a throw (66)
  bool begins_ready() const;                   // and to get ready for a shot: player_frame_ready.cpp
  void gets_ready(std::optional<int32_t>& next);
  PlayerFrame meets_ball();                    // last of all: whether he plays the ball in this frame, and what comes of it
  bool holds_ball() const;                     // in his hands
  int32_t opponent_time() const;               // first_at_ball() of the others

 private:
  int32_t frame_of(int32_t of_30) const { return anim::match_frames(of_30, 1.0f, rate_); }
  int32_t frames(float of_60) const { return frames_of(of_60, rate_); }
  int32_t part_of_second(int32_t part) const { return static_cast<int32_t>(rate_) / part; }
  int32_t played() const { return frames_played(body_, motion_.clip, performer_); }
  float seconds() const { return seconds_played(body_, motion_.clip, performer_); }
  int32_t blend_out(int32_t clip) const { return frame_of(info_.ends.at(clip).blend_out); }
  float clip_turn(int32_t clip, bool mirrored) const { return static_cast<float>(info_.turns.at(clip).angle) * (mirrored ? -1.0f : 1.0f); }
  Vec3 on_pitch_at(const Vec3& of_body) const { return motion_.position + math::turned(of_body, motion_.facing); }
  float to(const Vec3& place) const { return direction(motion_.position, place); }
  bool new_touch() const { return s_.match.touch_frame > save_.touched; }

  // The first frame.
  float cut(const SaveChoice& c, bool out_of_step_1886) const;
  void start_step(int32_t other, float speed = 1.0f, float from = 0.0f);   // `other`: what he plays, or is to play after it
  void turn_with_step(const SaveChoice& c);
  void turn_without_step();
  void start_movement(float speed);
  void lift_hands();
  void crouches();                             // while the ball is on its way: SaveCrouch
  // Of getting ready.
  void hops();
  void waits_for_shot(std::optional<int32_t>& next);
  void waits_thrown(std::optional<int32_t>& next);   // the movement in which he has thrown himself at a penalty plays out
  Vec3 shot_goes(int32_t since, int32_t reaction, float quick) const;
  void starts_aside(int32_t since, int32_t reaction);
  void starts_ready(int32_t code, bool mirrored, float speed = 1.0f, float from = 0.0f);   // step_clip()
  // Later ones.
  void first_step(std::optional<int32_t>& next);
  void movement(std::optional<int32_t>& next);
  void steer();
  void follow_through(float now);              // `now`: seconds of the movement that was playing at the beginning of the frame
  ChangeSituation changing(float now) const;
  bool takes(const SaveChange& change);        // whether another movement does
  void after_pulling_out(std::optional<int32_t>& next);
  void after_touch(std::optional<int32_t>& next);
  void gets_up(int32_t ending);
  void up_with_ball(std::optional<int32_t>& next);
  void lies(std::optional<int32_t>& next);
  SaveInTime timing() const;
  void times_touch() { parts_in_time(timing(), action_.parts); }
  void lets_own_touch_pass();
  void catches_ball();
  void plays_ball_away(bool drawn);
  void slides_on(int32_t frames);
  Vec3 slows_to(float kmh, int32_t frames) const;   // where he comes to when he goes over to that speed in so many frames
  void restart();                              // the movement he gets up with
  RiseSituation rising(int32_t left) const;
  bool takes_over(const Rise& rise);           // whether another movement does
  bool challenged(int32_t left);               // an opponent comes at him, and he gets up another way
  void plays_at(float speed, int32_t frames);  // goes over to it
  void turn_to_target(int32_t frames);
  void plays_on(int32_t last, int32_t left);
  struct BallOut { bool leaves = false, calm = false; };   // it leaves the pitch within half a second and nobody has to stop it; he watches it go
  BallOut ball_runs_out() const;
  int32_t ball_leaves_in() const;              // frames, as far as he sees it coming; 249: it does not
  bool may_watch(int32_t leaves_in) const;     // the ball leaves the pitch by itself, and he could not reach it before that
  bool ball_meets_frame(int32_t frames) const;
  void gets_up_without_ball(int32_t ending, const BallOut& out);
  int32_t stays_down(const Vec3& post, bool left, float& slides);
  bool rests_at_post(const Vec3& post, bool left);
  bool slides_backwards() const;
  bool ball_runs_past_all() const;
  bool goes_beside(int32_t leaves_in) const;   // the ball that leaves the pitch then is of a shot that he has turned aside, or of a penalty
  bool gives_up(bool only_away) const;         // `only_away`: only when the ball flies away from his goal
  RecoilSituation recoil() const;
  bool shot_passes() const;
  HandsSituation hands(const RecoilSituation& save) const;
  bool leaves_ball() const;                    // another player has played it, and his movement has no more to do
  int32_t ending() const;                      // how the present movement ends, 0 to 5
  std::optional<float> way_to_go() const;      // where he is sent, not back past the goal; none: nowhere
  float out_of_goal() const { return direction({motion_.position.x, 0.0f, 0.0f}, {}); }
  bool head_to_left() const;
  int32_t cancel(int32_t clip, size_t n) const { return frame_of(info_.cancels.of(clip)[n].frame); }
  void stops(std::optional<int32_t>& next);
  void finish(std::optional<int32_t>& next);

  MatchState& state_;
  const PlayerOrder& order_;
  const PlayerTraits& traits_;
  const MoveSituation& s_;
  const PlayerSetting& setting_;
  const anim::MotionInfo& info_;
  const Performer performer_;
  const float rate_, size_;
  PlayerMovement& motion_;
  PlayerBody& body_;
  PlayerAction& action_;
  SaveMemory& save_;
  BodyOrder asked_;
};

}  // namespace pes::match
