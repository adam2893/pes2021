#include "match/slide_aim.h"

#include <algorithm>
#include <cmath>
#include <optional>

#include "anim/animation_data.h"
#include "match/action_groups.h"
#include "match/pitch_lines.h"
#include "match/player_move_rules.h"
#include "math/ramp.h"

namespace pes::match {
namespace {

using math::direction_degrees;

constexpr int32_t kTakes = 7, kLongTouch = 5;

float squared(const Vec3& a, const Vec3& b) { return level_squared(a, b); }

// Where two ways cross, each given by its beginning and its direction; nothing if they do not within 100 metres.
std::optional<Vec3> meeting_place(const Vec3& a, float a_way, const Vec3& b, float b_way) {
  constexpr float kLong = 100.0f;
  Vec3 a_end = a, b_end = b;
  go(a_end, a_way, kLong), go(b_end, b_way, kLong);
  return crossing(a, a_end, b, b_end);
}

// Frames of the match until the touch of the usual movement straight ahead. 0x140787850
int32_t usual_time(const SlideAimSituation& s) {
  const int32_t row = s.runs ? 2394 : 2389;
  const int32_t clip = s.animation.choices.at(row, closest_column(s.animation.choices, row, 0.0f)).clip;
  return anim::match_frames(s.animation.info.touches.at(clip).frame, slide_play_speed(s.ball_winning), s.rate);
}

}  // namespace

// 0x1405BEBD0
MeetingPlace meeting_with_ball(const MeetingView& s, int32_t time) {
  MeetingPlace to{.at = s.ball.point(time + 1).position};
  if (s.opponent == nullptr || !s.ball_moves) return to;
  const SlideOpponent& him = *s.opponent;
  if (!(runs_with_ball(him.action) || him.action == kTakes) || him.touch == 0) return to;
  const int32_t until = him.touch - him.frame;
  const float way = runs_with_ball(him.action) ? him.asked_way : him.goal_way, off = angle(s.ball_way, way);
  const bool onward = him.action == kLongTouch && off <= 35.0f;
  if (until > 0 && until <= time && off > 22.5f) {
    if (!onward && s.touch_seen >= static_cast<float>(him.frame) / static_cast<float>(him.touch)) return to;
    to = {s.ball.point(until + 1).position, true};
    go(to.at, way, (1.0f - static_cast<float>(until) / static_cast<float>(time)) * 0.2f);
  } else if (onward) {
    go(to.at, way, 0.5f), to.elsewhere = true;
  }
  return to;
}

namespace {

// The ball is about to be played, or a kick is on its way: he slides into its line. 0x140973570
void into_its_line(const SlideAimSituation& s, Vec3& aim) {
  const SlideOpponent& him = *s.player;
  if (him.action == kLongTouch) return;
  if (!kicks_in_play(him.action)) {
    if (!(runs_with_ball(him.action) || him.action == kTakes) || !(angle(s.ball_way, him.goal_way) <= 140.0f)) return;
    if (!(angle(s.from_ball, him.goal_way) <= 100.0f) && !(60.0f > angle(direction(s.place, aim), him.goal_way))) return;
  }
  const float way = him.asked_way;
  if (way < 0.0f || him.touch == 0) return;
  if (kicks_in_play(him.action) && s.moves) {
    const std::optional<Vec3> there = meeting_place(s.ball.point(0).position, way, s.place, direction(s.place, s.target));
    if (const float metres = there ? level(*there, s.place) : 0.0f; there && metres >= 1.0f && 3.0f >= metres) {
      aim = *there;
      return;
    }
  }
  const auto part_of_second = [&](float share) { return static_cast<int32_t>(static_cast<float>(static_cast<int32_t>(s.rate)) * share); };
  int32_t soon = part_of_second(0.3f);
  float more = 0.5f;
  if (him.action == 9) soon = part_of_second(0.2f), more = 2.4f;
  else if (runs_with_ball(him.action)) soon = part_of_second(0.15f), more = 22.0f > kmh_from(math::length(him.step), s.rate) ? 1.2f : 2.4f;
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
  return (work == 52 && 17.6399975f > his) || own + 0.64f > his || !(his >= 12.25f);
}

SlideAim aim_slide(const SlideAimSituation& s) {
  SlideAim out{.place = meeting_with_ball({.ball = s.ball, .ball_way = s.ball_way, .ball_moves = s.ball_moves, .opponent = s.opponent, .touch_seen = s.touch_seen}, usual_time(s)).at};
  if (s.player != nullptr) into_its_line(s, out.place);
  // Towards his own goal he does not send it on.
  out.keeps_ball = s.nobody && angle(direction(s.place, out.place), s.own_goal_way) <= 90.0f;
  return out;
}

}  // namespace pes::match
