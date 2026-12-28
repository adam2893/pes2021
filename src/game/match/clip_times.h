// The clip a player's movement plays, in frames of the match, with what he sees of the ball meanwhile: what the rules of all actions with the ball ask.
#pragma once

#include <optional>

#include "anim/animation_data.h"
#include "match/player_move_rules.h"

namespace pes::match {

class ClipTimes {
 public:
  ClipTimes(const PlayerMovement& motion, const MoveSituation& situation, int32_t clip) : p(motion), s(situation), info(situation.animation.info), clip(clip) {}

  const PlayerMovement& p;
  const MoveSituation& s;
  const anim::MotionInfo& info;
  int32_t clip;

  float rate() const { return s.match.rate; }
  int32_t frames(float of_60) const { return frames_of(of_60, rate()); }
  int32_t frame_of(int32_t of_30) const { return anim::match_frames(of_30, 1.0f, rate()); }
  int32_t played() const { return s.clip_frames; }
  int32_t touches() const { return static_cast<int32_t>(info.touches.of(clip).size()); }
  int32_t touch_frame(int32_t number) const { return frame_of(info.touches.at(clip, static_cast<size_t>(number)).frame); }
  size_t cancels() const { return info.cancels.of(clip).size(); }
  int32_t cancel_frame(size_t number) const { return frame_of(info.cancels.at(clip, number).frame); }
  int32_t blend_out() const { return frame_of(info.ends.at(clip).blend_out); }
  int32_t turn_from() const { return frame_of(info.turns.at(clip).from); }
  int32_t turn_to() const { return frame_of(info.turns.at(clip).to); }
  float turn_angle() const { return static_cast<float>(info.turns.at(clip).angle) * (p.mirrored ? -1.0f : 1.0f); }
  bool owner() const { return s.match.ball_owner == s.player; }  // 0x1406EC5F0
  Vec3 ball_in(int32_t match_frames) const { return s.ball.point(match_frames).position; }
  Vec3 last_step() const { return p.position - p.position_before; }
};

// The ball lies a little to one side: the direction in which he turns now, so that it comes to his foot, or away from an opponent close by. `ball`: where
// he expects it; `per_second`: degrees he turns at most, less from 10 km/h on, a quarter of it from `fast` km/h on. Nothing when he runs away from the ball.
std::optional<float> facing_for_ball(const ClipTimes& now, bool left_footed, const Vec3& ball, float per_second, float fast);

}  // namespace pes::match
