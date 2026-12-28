#include "match/slide_aim.h"

#include <algorithm>
#include <cmath>
#include <optional>

#include "anim/animation_data.h"
#include "match/player_move_rules.h"
#include "math/ramp.h"

namespace pes::match {
namespace {

using math::direction_degrees;

constexpr int32_t kTakes = 7, kLongTouch = 5;
constexpr bool has_the_ball(int32_t action) { return action >= 4 && action <= 6; }  // 0x140A6E150
constexpr bool kicks(int32_t action) { return action >= 8 && action <= 10; }

float squared(const Vec3& a, const Vec3& b) { return level_squared(a, b); }

// Where two lines meet, each given by a point and a direction; nothing if they do not within 100 metres. 0x140A90D30
std::optional<Vec3> crossing(const Vec3& a, float a_way, const Vec3& b, float b_way) {
  constexpr float kLong = 100.0f;
  Vec3 a_end = a, b_end = b;
  go(a_end, a_way, kLong), go(b_end, b_way, kLong);
  const Vec3 u = a_end - a, v = b_end - b, w = b - a;
  const float across = u.x * v.z - u.z * v.x;
  if (std::fabs(across) < 1.1920929e-07f) return std::nullopt;
  const float s = (w.x * v.z - w.z * v.x) / across, t = (w.x * u.z - w.z * u.x) / across;
  if (s < 0.0f || s > 1.0f || t < 0.0f || t > 1.0f) return std::nullopt;
  return Vec3{a.x + s * u.x, 0.0f, a.z + s * u.z};
}

// Frames of the match until the touch of the usual movement straight ahead. 0x140787850
int32_t usual_time(const SlideAimSituation& s) {
  const int32_t row = s.runs ? 2394 : 2389;
  const int32_t clip = s.animation.choices.at(row, closest_column(s.animation.choices, row, 0.0f)).clip;
  return anim::match_frames(s.animation.info.touches.at(clip).frame, slide_play_speed(s.ball_winning), s.rate);
}

// 0x1405BEBD0
Vec3 meeting_place(const SlideAimSituation& s, int32_t time) {
  Vec3 to = s.ball.point(time + 1).position;
  if (s.opponent == nullptr || !s.ball_moves) return to;
  const SlideOpponent& him = *s.opponent;
  if (!(has_the_ball(him.action) || him.action == kTakes) || him.touch == 0) return to;
  const int32_t until = him.touch - him.frame;
  const float way = has_the_ball(him.action) ? him.asked_way : him.goal_way, off = angle(s.ball_way, way);
  const bool onward = him.action == kLongTouch && off <= 35.0f;
  if (until > 0 && until <= time && off > 22.5f) {
    if (!onward && s.touch_seen >= static_cast<float>(him.frame) / static_cast<float>(him.touch)) return to;
    to = s.ball.point(until + 1).position;
    go(to, way, (1.0f - static_cast<float>(until) / static_cast<float>(time)) * 0.2f);
  } else if (onward) {
    go(to, way, 0.5f);
  }
  return to;
}

// The ball is about to be played, or a kick is on its way: he slides into its line. 0x140973570
void into_its_line(const SlideAimSituation& s, Vec3& aim) {
  const SlideOpponent& him = *s.player;
  if (him.action == kLongTouch) return;
  if (!kicks(him.action)) {
    if (!(has_the_ball(him.action) || him.action == kTakes) || !(angle(s.ball_way, him.goal_way) <= 140.0f)) return;
    if (!(angle(direction(s.ball.point(0).position, s.place), him.goal_way) <= 100.0f) && !(60.0f > angle(direction(s.place, aim), him.goal_way))) return;
  }
  const float way = him.asked_way;
  if (way < 0.0f || him.touch == 0) return;
  if (kicks(him.action) && s.moves) {
    const std::optional<Vec3> there = crossing(s.ball.point(0).position, way, s.place, direction(s.place, s.target));
    if (const float metres = there ? level(*there, s.place) : 0.0f; there && metres >= 1.0f && 3.0f >= metres) {
      aim = *there;
      return;
    }
  }
  const auto part_of_second = [&](float share) { return static_cast<int32_t>(static_cast<float>(static_cast<int32_t>(s.rate)) * share); };
  int32_t soon = part_of_second(0.3f);
  float more = 0.5f;
  if (him.action == 9) soon = part_of_second(0.2f), more = 2.4f;
  else if (has_the_ball(him.action)) soon = part_of_second(0.15f), more = 22.0f > kmh_from(math::length(him.step), s.rate) ? 1.2f : 2.4f;
  const int32_t until = him.touch - him.frame;
  if (until < 0 || until >= soon) return;
  aim = s.ball.point(until + 1).position;
  go(aim, way, math::ramp_down(static_cast<float>(until), 0.0f, static_cast<float>(soon)) * more + 1.2f);
}

}  // namespace

float slide_play_speed(uint8_t ball_winning) { return ball_winning < 60 ? 0.93f : ball_winning < 70 ? 0.97f : ball_winning < 85 ? 1.0f : 1.05f; }

// 0x140A50E00
bool is_at_ball(const SlideOpponent& him, const Vec3& own_place, int32_t work, const BallPath& ball, float rate) {
  const int32_t time = frames_of(12, rate);
  const Vec3& there = ball.point(time).position;
  const Vec3 seen = math::turned(there - him.place, -1.0f * direction_degrees(him.step));
  if (std::fabs(seen.x) < 1.0f && seen.z > -0.0f && std::sqrt(him.step.x * him.step.x + him.step.z * him.step.z) * static_cast<float>(time) > seen.z) return true;
  const float his = squared(there, him.place), own = squared(there, own_place);
  return (work == 52 && 17.64f > his) || own + 0.64f > his || !(his >= 12.25f);
}

SlideAim aim_slide(const SlideAimSituation& s) {
  SlideAim out{.place = meeting_place(s, usual_time(s))};
  if (s.player != nullptr) into_its_line(s, out.place);
  // Towards his own goal he does not send it on.
  out.keeps_ball = s.nobody && angle(direction(s.place, out.place), s.own_goal_way) <= 90.0f;
  return out;
}

}  // namespace pes::match
