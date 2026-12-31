#include "match/save_rise.h"

#include <algorithm>
#include <cmath>

#include "anim/animation_data.h"
#include "match/ball_reach.h"
#include "match/pitch_view.h"
#include "match/player_move_rules.h"
#include "match/save_clips.h"
#include "math/ramp.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
namespace {

constexpr float kFade = 0.2f;
constexpr int32_t kBeforeRestart = 2;    // MoveMatch::phase

constexpr bool within(int32_t v, int32_t from, int32_t to) { return v >= from && v <= to; }

ClipStart movement(int32_t clip, bool mirrored, float from, float speed) { return {.clip = clip, .mirrored = mirrored, .fade = kFade, .speed = speed, .from = from}; }

int32_t whole(float rate) { return static_cast<int32_t>(rate); }

class Riser {
 public:
  explicit Riser(const RiseSituation& situation) : r_(situation), s_(situation.around), p_(situation.motion), rate_(situation.around.match.rate) {}

  std::optional<ClipStart> challenged() const;
  std::optional<ClipStart> run_over() const;
  std::optional<ClipStart> gets_up_quickly(Rise& rise) const;
  std::optional<ClipStart> reaches_from_ground() const;
  std::optional<ClipStart> ends_reaching(Rise& rise) const;

 private:
  const MoveOpponent* in_front() const;
  bool head_to_left() const { return math::turn(p_.facing, direction(p_.position, s_.head_before)) < 0.0f; }   // 0x1407517F0
  float ball_kmh() const { return kmh_from(math::length(s_.ball.velocity) / rate_, rate_); }                         // 0x140A57650
  const Vec3& ball_in(int32_t frames) const { return s_.ball.point(frames).position; }
  bool may_be_quick() const;

  const RiseSituation& r_;
  const MoveSituation& s_;
  const PlayerMovement& p_;
  const float rate_;
};

const MoveOpponent* Riser::in_front() const {
  const int32_t player = nearest_opponent(s_, p_.facing, 0.0f, 0.0f, 45.0f, true);
  const auto found = std::ranges::find(s_.opponents, player, &MoveOpponent::player);
  return on_pitch(player) && found != s_.opponents.end() ? &*found : nullptr;
}

// 0x140764AF0
std::optional<ClipStart> Riser::challenged() const {
  constexpr float kNear = 2.0f, kBeside = 1.2f;   // metres
  const int32_t clip = p_.clip;
  const float now = r_.seconds;
  const MoveOpponent* const opponent = r_.changed ? nullptr : in_front();
  if (opponent == nullptr || !(std::sqrt(opponent->distance_squared) < kNear)) return {};
  if (r_.holds && ((clip == 1996 && now < 0.5f) || (one_of(clip, {1999, 2001}) && now < 0.2f) || (clip == 1380 && now > 0.5f && now < 0.7f))) {
    const Vec3 his = math::turned(s_.players[static_cast<size_t>(opponent->player)].position - p_.position, against(p_.facing));
    const bool just_met = on_pitch(r_.contact.other) && std::abs(r_.contact.frame - s_.match.frame) < whole(rate_);
    const bool from_his_side = (p_.mirrored ? his.x > 0.0f : his.x < 0.0f) && his.z < kBeside && !just_met;
    return movement(1997 + from_his_side, p_.mirrored, 0.0f, p_.play_speed);
  }
  if ((one_of(clip, {2004, 2006, 2007}) && now < 0.4f) || (clip == 1319 && now > 0.7f && now < 1.0f) || (within(clip, 1982, 1984) && now < 0.2f)) return movement(2005, p_.mirrored, 0.0f, p_.play_speed);
  return {};
}

// 0x14075C320
std::optional<ClipStart> Riser::run_over() const {
  constexpr float kHardly = 0.05f, kLittle = 0.06f, kMore = 0.08f;   // metres in a frame
  constexpr float kFootDown = 0.2f;
  const int32_t clip = p_.clip;
  if (r_.run_over) {
    if (r_.left > 0 || !one_of(clip, {1703, 1707})) return {};
    return movement(clip == 1703 ? 1996 : 2004, head_to_left(), 0.0f, 1.0f);
  }
  if (!on_pitch(r_.contact.other) || std::abs(r_.contact.frame - s_.match.frame) >= whole(rate_)) return {};
  const Vec3 moved = math::turned(r_.pelvis_moved, against(p_.facing));
  const float far = std::sqrt(square(moved.y) + square(moved.x) + square(moved.z));
  const bool catches = one_of(clip, {1361, 1362, 1374, 1375}), parries = one_of(clip, {1936, 1937, 1939, 1940, 1944, 1945, 1947, 1948});
  if (!(catches || parries) || !(far > kHardly) || r_.left > whole(rate_) / (catches ? 7 : 8)) return {};
  int32_t next = 1707;
  if (catches && r_.holds) next = 1703;
  else if (far < kLittle) next = moved.z < -kHardly ? 3243 : 3245;
  else if (far < kMore || s_.kmh < 5.0f || moved.z < 0.0f) next = moved.z < -kHardly ? 3244 : 3246;
  const bool on_foot = one_of(next, {1703, 1707}) && (r_.left_foot.y < kFootDown || r_.right_foot.y < kFootDown);
  return movement(next, math::turn(p_.facing, r_.to_other) < 0.0f, on_foot ? 0.3f : 0.0f, 1.0f);
}

// Whether the ball lies loose ahead of him, there is room, and his hands are off the ground.
bool Riser::may_be_quick() const {
  constexpr float kAhead = 80.0f, kFarBall = 2.0f, kRoom = 3.0f, kHandsUp = 0.1f;
  if (!is_down_clip(p_.clip) || !one_of(p_.clip, {1970, 1971, 1972, 1982, 1983, 1984, 2004, 2006, 2007}) || s_.match.ball_dead) return false;
  if (angle(s_.kept.to_ball(s_.player), p_.facing) > kAhead || s_.kept.metres(s_.player) < kFarBall) return false;
  if (angle(direction(p_.position, ball_in(static_cast<int32_t>(rate_ * 0.7f + 0.5f))), p_.facing) > kAhead) return false;
  Vec3 ahead = p_.position;
  go(ahead, p_.facing, kRoom);
  if (std::fabs(ahead.x) > s_.match.pitch.goal.line || r_.left_hand.y < kHandsUp || r_.right_hand.y < kHandsUp) return false;
  return one_of(static_cast<int32_t>(r_.kind), {57, 58, 60, 61}) || (r_.kind == SaveKind::catches && !r_.holds);
}

// 0x140764FA0, its first two parts
std::optional<ClipStart> Riser::gets_up_quickly(Rise& rise) const {
  constexpr int32_t kQuick = 1973, kStarts = 1350;
  if (r_.changed) return {};
  const int32_t clip = p_.clip;
  if (may_be_quick()) {
    if (r_.left < whole(rate_) / 3) {
      rise.spin = {.to = turned_towards(p_.facing, direction(p_.position, r_.target), 22.5f), .frames = whole(rate_) / 4};
      return movement(kQuick, head_to_left(), math::ramp_up(r_.belly.y / r_.size, 0.3f, 0.6f) * 0.2f + 0.5f, p_.play_speed);
    }
    if (clip == 2007 && r_.seconds < 0.5f && level(p_.position, r_.target) > 2.5f) return movement(2010, p_.mirrored, r_.seconds, p_.play_speed);
  }
  const bool calms_down = is_down_clip(clip) ? within(clip, 2008, 2010) && s_.match.phase == kBeforeRestart
                                             : clip == kStarts && !s_.match.ball_dead && s_.clip_frames >= anim::match_frames(s_.animation.info.cancels.at(clip).frame, 1.0f, rate_);
  const float from = clip == kStarts ? 0.0f : r_.seconds;
  if (!calms_down || !(from < 0.3f)) return {};
  return movement(clip == 2009 ? 2006 : clip == 2010 ? 2007 : 2004, p_.mirrored, from, p_.play_speed);
}

// He stretches for a ball that rolls past near his head or his feet.
std::optional<ClipStart> Riser::reaches_from_ground() const {
  constexpr int32_t kOverHead = 2013, kWithFeet = 1738;
  if (r_.changed || !is_down_clip(p_.clip) || s_.match.ball_dead || !(r_.seconds < 0.2f) || one_of(p_.clip, {kOverHead, kWithFeet, 2987})) return {};
  const float later = level(p_.position, ball_in(static_cast<int32_t>(rate_ * 0.7f + 0.5f)));
  const Vec3& ball = ball_in(whole(rate_) / 10 + whole(rate_) / 2);
  const float far = level(p_.position, ball), beside = angle(direction(p_.position, s_.head), direction(p_.position, ball));
  if (!(later > 1.5f && later < 3.0f && far > 1.5f && far < 2.0f)) return {};
  if (const int32_t owner = s_.match.ball_owner; on_pitch(owner) && (later > far || team_of(owner) == team_of(s_.player))) return {};
  if (ball.y > r_.size * 0.5f || ball_kmh() > 20.0f || (beside > 100.0f && beside < 135.0f)) return {};
  if (s_.match.frame % 100 > r_.gk_awareness) return {};
  return movement(beside >= 135.0f ? kWithFeet : kOverHead, p_.mirrored, r_.seconds, 1.0f);
}

// While he stretches he slides and turns after the ball; when it gets away he comes up.
std::optional<ClipStart> Riser::ends_reaching(Rise& rise) const {
  constexpr int32_t kComesUp = 1724;   // row of the clip table, with the next one for a mirrored movement
  if (!one_of(p_.clip, {2013, 1738})) return {};
  const Vec3 reach = math::turned(way_to_exit(s_.animation, p_.clip, p_.mirrored, r_.size), p_.facing);
  const float reach_way = math::direction_degrees(reach), to_ball = s_.kept.to_ball(s_.player), by = turn_between(reach_way, to_ball);
  const float far = s_.kept.metres(s_.player), kmh = ball_kmh();
  const Vec3& ball = ball_in(whole(rate_) / 2);
  const float then = level(p_.position, ball), next_way = direction(plus(p_.position, rate_ * 0.5f, r_.step), ball);
  bool over = r_.left <= 0;
  if (r_.seconds >= 0.1f) {
    if (!r_.turns) rise.spin = {.to = wrapped_sum(p_.facing, limited(by, -30.0f, 30.0f)), .frames = whole(rate_) / 6};
    over = over || std::fabs(by) > 65.0f || far < 0.5f || then > 2.3f;
    if (by < 40.0f) rise.shift = scaled(math::unit(reach), 0.3f / rate_);
  }
  const bool ahead = std::fabs(by) < 90.0f;
  over = over || (r_.seconds > 1.0f && far > 1.5f && ahead) || (r_.seconds > 0.5f && far > 2.0f && ahead && kmh > s_.kmh);
  over = over || (r_.seconds > 0.2f && (angle(reach_way, next_way) > 90.0f || ball.y > 1.0f));
  if (!over) return {};
  const int32_t row = kComesUp + p_.mirrored;
  const float turn = math::turn(p_.facing, next_way);
  int32_t next = s_.animation.choices.at(row, closest_column(s_.animation.choices, row, turn)).clip;
  if (next == 1984) next = 1982 + (std::fabs(turn) > 135.0f);
  if (far > 3.0f && ahead && angle(p_.facing + (p_.mirrored ? -90.0f : 90.0f), to_ball) < 60.0f) next = 1986;
  return movement(next, p_.mirrored, 0.0f, 1.0f);
}

}  // namespace

std::optional<ClipStart> when_challenged(const RiseSituation& situation) { return Riser(situation).challenged(); }
std::optional<ClipStart> when_run_over(const RiseSituation& situation) { return Riser(situation).run_over(); }

Rise for_loose_ball(const RiseSituation& situation) {
  const Riser riser(situation);
  Rise rise;
  if ((rise.clip = riser.gets_up_quickly(rise))) return rise;
  if ((rise.clip = riser.reaches_from_ground())) rise.ends_spin = true;
  else rise.clip = riser.ends_reaching(rise);
  return rise;
}

// In 0x140757FB0. He pushes himself off the post.
Rise round_the_post(const RiseSituation& r) {
  constexpr int32_t kPost = 358;
  const MoveSituation& s = r.around;
  const PlayerMovement& p = r.motion;
  const anim::AnimationData& animation = s.animation;
  const GoalFrame& goal = s.match.pitch.goal;
  const float rate = s.match.rate, until_touch = static_cast<float>(animation.info.touches.at(kPost).frame) / 30.0f, touched = static_cast<float>(animation.info.touches.at(p.clip).frame) / 30.0f;
  if (r.reach < 2 || r.kind == SaveKind::catches) return {};
  const auto sign = [](float v) { return v >= 0.0f ? 1.0f : -1.0f; };

  const float by = limited(turn_between(p.facing, direction(p.position, {0.0f, 0.0f, p.position.z})), -30.0f, 30.0f), turned = wrapped_sum(p.facing, by);
  const Vec3 way = math::turned(ball_from_start(animation, kPost, p.mirrored, 0, r.size), turned) - math::turned(ball_from_body(animation, kPost, p.mirrored, 0, r.size), turned);
  Vec3 post{(goal.line + 0.3f) * sign(r.meets.x), 0.0f, (goal.post_thickness * 0.5f + goal.half_width) * sign(r.meets.z)};
  const float inside = (std::fabs(post.z) - 0.4f), then = until_touch * r.step.x + p.position.x;   // the original multiplies the step of a frame by seconds
  if (sign(then) == sign(post.x))
    if (const float over = std::fabs(then) - std::fabs(post.x); over > -0.5f) post.x += sign(post.x) * std::min(1.0f, over + 0.5f);
  const Vec3 to{post.x - way.x, 0.0f, post.z - way.z};
  const auto frames = static_cast<float>(whole(rate));
  const Vec3 goes{frames * r.step.x / 10.0f + (way.x + p.position.x), 0.0f, frames * r.step.z / 10.0f + (way.z + p.position.z)};
  const float aside = angle(math::direction_degrees(r.step), direction(p.position, to));
  const float straight = aside <= 22.5f ? 1.0f : aside < 45.0f ? (aside - 45.0f) / -22.5f : 0.0f;
  if (!(straight * 0.15f + 0.1f > level(to, goes)) || !(aside < 80.0f) || !(inside > std::fabs(p.position.z)) || !(r.belly.y > r.size * 0.4f)) return {};
  if (!(r.seconds > touched) || !(touched + 0.2f > r.seconds) || r.opponent_time < 3 * whole(rate) / 2) return {};

  const float from = limited(r.seconds - touched, 0.1f, 0.2f), rest = until_touch - from;
  const auto steps = static_cast<int32_t>(rate * rest);
  Rise rise;
  rise.clip = ClipStart{.clip = kPost, .mirrored = p.mirrored, .fade = 0.4f, .speed = rest / until_touch, .from = from};
  rise.glide = BodyOrder::Glide{.to = to, .frames = steps, .first = r.step, .settle = frames_of(6.0f, rate)};
  rise.spin = {.to = p.facing + by, .frames = steps};
  return rise;
}

}  // namespace pes::match
