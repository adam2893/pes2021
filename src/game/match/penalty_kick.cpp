#include "match/penalty_kick.h"

#include <algorithm>
#include <cmath>

#include "match/kick_motion.h"
#include "match/kick_order.h"
#include "match/pitch_math.h"
#include "match/player_move_rules.h"
#include "math/angle.h"

namespace pes::match {
namespace {

constexpr int32_t kWaitingRow = 2282, kRunUpRow = 2283, kStraight = 9;   // the clip table; the column is that of a kick straight ahead
constexpr int32_t kHardest = 2295, kHard = 2290, kMiddling = 2291, kSoft = 2293, kChipped = 2292;
constexpr float kFillsIn = 0.3f;   // seconds to hold the button for full power

int32_t own_clip(const anim::AnimationData& animation, const PenaltyTaker& taker, int32_t common) {
  using List = anim::PersonalClips::List;
  const int32_t own = animation.personal.of_player(List::penalty, common, taker.number);
  return own != common ? own : animation.personal.of_style(List::penalty, common, taker.style);
}

// How much of the stick counts along an axis that lies so many degrees from it: all of it but close to the axis' ends.
float share_across(float turn) {
  const float off = std::fabs(turn);
  if (off <= 5.0f || off >= 175.0f) return 0.0f;
  if (off < 45.0f) return (off - 5.0f) / 40.0f;
  return off > 135.0f ? (off - 175.0f) / -40.0f : 1.0f;
}

int32_t row_of(const KickCommand& command, float height) {
  const float power = command.power;
  if (command.through_air()) return kChipped;
  if (height >= 0.8f) return power < 0.3f && height < 1.2f ? kSoft : power > 0.8f ? kHardest : power > 0.55f ? kHard : kMiddling;
  return power > 0.85f ? kHardest : power > 0.65f ? kHard : power > 0.45f ? kMiddling : kSoft;
}

}  // namespace

Vec3 penalty_aim(const Stick& stick, float side, const GoalFrame& goal, const PenaltyConstants& c) {
  const float ahead = side > 0.0f ? 90.0f : 270.0f, turned = turn_between(ahead, stick.direction), risen = turn_between(ahead - 90.0f, stick.direction);
  const float range = goal.half_width - (c.aim_from_post * kBallRadius + goal.post_thickness * 0.5f);
  const float middle = (goal.height - (c.aim_from_bar * kBallRadius + goal.bar_thickness * 0.5f)) * 0.5f;
  Vec3 aim{side * goal.line, middle, 0.0f};
  aim.y = middle * stick.strength * (risen >= 0.0f ? 1.0f : -1.0f) * share_across(risen) + middle;
  aim.z = 0.0f - range * side * stick.strength * (turned >= 0.0f ? 1.0f : -1.0f) * share_across(turned);
  return aim;
}

KickCommand penalty_of_computer(const Vec3& ball, int32_t match_frame, const GoalFrame& goal) {
  KickCommand out;
  out.wish.note.aim = {(ball.x >= 0.0f ? 1.0f : -1.0f) * goal.line, 0.0f, 0.0f};
  out.direction = direction(ball, out.wish.note.aim), out.lift = 1.0f;
  out.power = static_cast<float>(static_cast<uint32_t>(match_frame) % 11u) / 10.0f * 0.5f + 0.4f;
  return out;
}

int32_t penalty_clip(const anim::AnimationData& animation, const PenaltyTaker& taker, bool runs_up) {
  return own_clip(animation, taker, animation.choices.at(runs_up ? kRunUpRow : kWaitingRow, kStraight).clip);
}

PenaltyStand penalty_stand(const anim::AnimationData& animation, const PenaltyTaker& taker, float body, const Vec3& ball, float way) {
  const int32_t clip = penalty_clip(animation, taker, true);
  const float turned = static_cast<float>(animation.info.turns.at(clip).angle) * (taker.left_footed ? -1.0f : 1.0f);
  const Vec3 to_ball = ball_from_start(animation, clip, taker.left_footed, 0, body);
  PenaltyStand out{.facing = math::wrapped_degrees(math::wrapped_degrees(way) + math::wrapped_degrees(turned))};
  out.place = math::turned(Vec3{-to_ball.x, to_ball.y, -to_ball.z}, out.facing) + ball;
  return out;
}

PenaltyStrike penalty_strike(const anim::AnimationData& animation, const KickCommand& command, int32_t style, const Vec3& ball, const ReachStart& from, bool mirrored) {
  const Vec3& aim = command.wish.note.aim;
  const int32_t row = row_of(command, aim.y - ball.y);
  PenaltyStrike out{.way = aim.y >= 0.0f ? direction(ball, aim) : math::wrapped_degrees(command.direction)};
  const int32_t column = closest_column(animation.choices, row, turn_between(from.facing, out.way));
  out.clip = animation.personal.of_style(anim::PersonalClips::List::penalty, animation.choices.at(row, column).clip, style);
  out.touch = anim::match_frames(animation.info.touches.at(out.clip).frame, 1.0f, from.rate);
  out.reaches = reach_ball({.clip = out.clip, .mirrored = mirrored, .ball = ball, .frames = out.touch, .faster = 7.5f, .backwards = 10.0f, .slower = 7.5f, .to_left = 7.0f, .to_right = 7.0f,
                            .sideways_slower = 7.0f}, from, animation).reaches;
  if (!out.reaches) return out;
  const float facing = math::wrapped_degrees(from.facing);
  out.place = place_for_ball(animation, out.clip, mirrored, 0, from, facing, ball);
  out.last_step = math::turned(step_at_touch(animation, out.clip, mirrored, 0, 1.0f, from.body, from.rate), facing);
  out.facing = math::wrapped_degrees(animation.info.touches.at(out.clip).body_angle * (mirrored ? -1.0f : 1.0f) + from.facing);
  return out;
}

// 0x1408AC500 for this button
std::optional<KickCommand> penalty_of_user(const Pad& pad, bool waits, const Vec3& aim, float rate, KickPress& press, uint32_t buttons_before) {
  if (!waits) return press = {}, std::nullopt;
  const bool holds = pad.holds(Pad::shoot);
  switch (press.phase) {
    case 1: press.phase = holds ? 2 : 3; break;
    case 2: press.phase = holds && press.gauge < 1.0f ? 2 : 3; break;
    default:
      press = {};
      if (holds && (buttons_before & Pad::shoot) == 0) press.kick = CommandKind::shoot, press.phase = 1;
  }
  if (press.phase == 0) return {};
  if (press.phase != 3) press.gauge = std::min(press.gauge + 1.0f / (rate * kFillsIn), 1.0f);
  if (pad.holds(Pad::modifier)) press.flags |= kKickLifted;
  if (press.phase != 3) return {};
  // The order names the place in whole centimetres.
  const auto sent = [](float value, float parts) { return static_cast<float>(static_cast<int32_t>(value * parts)) / parts; };
  KickCommand out{.power = sent(press.gauge, 127.0f), .through = static_cast<uint8_t>((press.flags & kKickLifted) != 0 ? 2 : 0)};
  out.wish.note.aim = {aim.x, sent(aim.y, 100.0f), sent(aim.z, 100.0f)};
  return out;
}

}  // namespace pes::match
