#include "match/possession.h"

#include <algorithm>
#include <cmath>

#include "match/gait.h"
#include "match/player_move_rules.h"

namespace pes::match {
namespace {

constexpr int32_t kDribblesSteadily = 5, kTraps = 7, kStaggers = 16, kDodges = 21;
constexpr float kFarthest = 30.0f;   // metres

constexpr bool runs_with_ball(int32_t action) { return action >= 4 && action <= 6; }   // 0x140A6E150
float apart(float a, float b) { return std::fabs(turn_between(a, b)); }

// He stands between the ball and the owner, who is right behind him, and takes it. 0x140A17E50
bool is_in_front(const BallRival& him, const BallOwner& o) {
  const Vec3 there = math::turned(him.place - o.place, -o.facing), ball = math::turned(o.ball_next - o.place, -o.facing), from_him = math::turned(o.ball_next - him.place, -him.facing);
  return apart(o.facing, him.facing) < 61.875f && there.z > 0.1f && ball.z > there.z && std::fabs(there.x) < 0.3f && from_him.z > 0.0f && from_him.z < 1.0f && std::fabs(from_him.x) < 0.3f &&
         him.action == kTraps;
}

// Off balance he keeps it as long as nobody is clearly nearer.
bool loses_off_balance(const BallOwner& o, float rate) {
  if (!o.touched_last) return true;
  if (!o.at_ball) return false;
  const float far = level(o.place, o.ball_next), his = level(o.at_ball->place, o.ball_next), to_ball = direction(o.place, o.ball_next);
  const Vec3 step = expected_step(o.step, o.facing, o.gait, rate);
  if (kmh_from(math::turned(step, -o.facing).z, rate) < 13.5f) {
    if (apart(to_ball, o.facing) > 67.5f || far > his + 0.5f || far > 2.5f) return true;
    return far > his && (o.at_ball->action == kTraps || is_open_play_kick(o.at_ball->action));
  }
  return apart(math::direction_degrees(step), to_ball) > 78.75f || far > his + 1.5f || far > 6.0f;
}

// The ball has met something. He keeps it if it was a mere touch and it has hardly changed its way, or if whoever it met cannot use it.
bool loses_by_hit(const BallOwner& o, const BallHit& hit, float rate) {
  if (runs_with_ball(o.action) && o.touch > o.frame && hit.since > o.touch) return false;   // he still reaches it with this step
  const float to_ball = direction(o.place, o.ball), speed = std::sqrt(square(hit.way.x) + square(hit.way.z)) * 3.6f;
  if (!hit.mere || apart(to_ball, o.facing) >= 130.0f) return true;
  if (hit.by_owner && hit.owner_before) return speed >= 25.0f;
  if (is_open_play_kick(o.action)) return true;
  if (hit.by_mate && hit.owner_before) return speed >= 17.0f && hit.change >= 7.0f;
  if (speed >= 15.0f && hit.change >= 5.0f) return true;
  const float way = math::direction_degrees(hit.way), from_front = apart(way, o.facing), from_step = apart(way, math::direction_degrees(expected_step(o.step, o.facing, o.gait, rate)));
  const bool to_owner = level(hit.place, hit.ball_soon) + 0.5f > level(o.place, hit.ball_soon) && (from_front < 45.0f || from_step < 45.0f);
  const bool behind_him = apart(to_ball, o.facing) < 90.0f && apart(to_ball, hit.facing) > 90.0f && (from_front < 90.0f || from_step < 45.0f) && apart(way, hit.facing) > 90.0f;
  return !(to_owner || behind_him) || o.ball.y >= 1.0f;
}

}  // namespace

bool loses_ball(const BallOwner& o, float rate) {
  const float far = level(o.place, o.ball);
  if (o.action == kStaggers || o.action == kDodges) return loses_off_balance(o, rate) || far > kFarthest;
  if (o.action == 15 || o.action == 17) return true;
  const bool kicks = is_open_play_kick(o.action);
  if (kicks && o.lets_go) return true;
  if (o.beside && far <= 1.5f && is_in_front(*o.beside, o)) return true;
  if (kicks && o.touch != 0 && static_cast<int32_t>(rate * 0.1f) + o.touch < o.frame) return true;
  if (o.hit && (o.hit->mere || !o.hit->by_owner)) return loses_by_hit(o, *o.hit, rate) || far > kFarthest;
  if (runs_with_ball(o.action)) {
    const float behind = apart(direction(o.place, o.ball), o.facing);
    if (behind > (o.action == kDribblesSteadily ? 120.0f : 90.0f)) {
      if (o.way == o.facing && far > 1.5f) return true;
      const float share = behind <= 90.0f ? 0.0f : behind >= 168.75f ? 1.0f : (behind - 90.0f) / 78.75f;
      if (far > (o.hit ? 1.0f : 4.0f - share * 3.0f)) return true;
    }
  }
  return far > kFarthest;
}

namespace {
// 0x1404FE9C0.
// shortcut: the other side gets it only by having the ball or kicking it. In the original it does so already when its first player will be at the ball half a second to a
// second before all of theirs (0x1404F4BE0); port that with the times of arrival, which the decisions work out (slice D).
int32_t side_with_ball(const MatchState& state, const MoveMatch& match) {
  const BallControl& control = state.control;
  if (on_pitch(control.owner)) return team_of(control.owner);
  const bool kicked = (control.touch_kind >= 1 && control.touch_kind <= 3) || control.touch_kind == 16;
  if (kicked && on_pitch(control.touch_player) && match.frame - control.touch_frame < static_cast<int32_t>(match.rate) / 6) return team_of(control.touch_player);
  if (state.history.side <= 1) return state.history.side;
  const Vec3& ball = state.ball_path.published.point(0).position;
  int32_t nearest = 0;
  for (int32_t p = 1; p < kPlayers; ++p)
    if (level_squared(state.motion[static_cast<size_t>(p)].position, ball) < level_squared(state.motion[static_cast<size_t>(nearest)].position, ball)) nearest = p;
  return team_of(nearest);
}
}  // namespace

void remember_ball(MatchState& state, const MoveMatch& match) {
  const BallControl& control = state.control;
  auto& [touches, runs, side] = state.history;
  side = side_with_ball(state, match);
  const bool touched = (on_pitch(control.touch_player) || control.touch_kind != 0) && (touches[0].player != control.touch_player || touches[0].frame != control.touch_frame);
  if (touched) {
    std::copy_backward(touches.begin(), touches.end() - 1, touches.end());
    touches[0] = {control.touch_player, control.touch_frame, control.touch_kind, state.ball_path.published.point(0).position, control.touch_turn, control.touch_part};
  }
  const int32_t kind = control.touch_kind;
  const bool kicked = touched && !on_pitch(control.owner) && kind != 6 && kind != 7 && !(kind >= 9 && kind <= 14);
  if (runs[0].owner != control.owner) {
    std::copy_backward(runs.begin(), runs.end() - 1, runs.end());
    runs[0] = {control.owner, 0};
  }
  runs[0].frames = kicked ? 1 : runs[0].frames + 1;   // 0x140A3EC80
}

namespace {
void take_from_owner(MatchState& state, const MoveMatch& match, const PlayerSetting& setting) {
  BallControl& control = state.control;
  const BallReport& report = state.ball_report.published;
  if (!on_pitch(control.owner) || match.phase != 1 || (report.cause == FlightCause::Kick && report.kicked)) return;
  const size_t i = static_cast<size_t>(control.owner);
  const PlayerMovement& motion = state.motion[i];
  const PlayerAction& action = state.actions[i];
  const BallPath& path = state.ball_path.published;
  BallOwner o{.action = action.kind, .lets_go = is_open_play_kick(action.kind) && action.kick.step == KickStep::broken_off, .gait = gait_of(state, i, setting.animation, match.rate), .facing = motion.facing, .way = motion.way, .place = motion.position,
              .step = motion.position - motion.position_before, .ball = path.point(0).position, .ball_next = path.point(1).position,
              .touched_last = control.touch_player == control.owner};
  o.frame = frames_played(state.bodies[i], motion.clip, {setting.animation, 1.0f, match.rate});
  if (const auto touches = setting.animation.info.touches.of(motion.clip); !touches.empty())
    o.touch = anim::match_frames(touches[std::min(static_cast<size_t>(action.touch), touches.size() - 1)].frame, 1.0f, match.rate);

  BallRival beside, at_ball;
  float nearest = 0, nearest_to_ball = 0;
  for (size_t p = 0; p < kPlayers; ++p) {
    if (state.bodies[p].now.clip < 0 || team_of(static_cast<int32_t>(p)) == team_of(control.owner)) continue;
    const BallRival him{.place = state.motion[p].position, .facing = state.motion[p].facing, .action = state.actions[p].kind};
    const float to_him = level_squared(him.place, o.place), to_ball = level_squared(him.place, o.ball);
    if (!o.beside || to_him < nearest) beside = him, nearest = to_him, o.beside = &beside;
    if (!o.at_ball || to_ball < nearest_to_ball) at_ball = him, nearest_to_ball = to_ball, o.at_ball = &at_ball;
  }
  BallHit hit;
  if (control.touch_kind >= 9 && control.touch_kind <= 14) {
    const BallHistory::Touch& last = state.history.touches[0];   // remember_ball() has not seen this frame's yet
    const bool seen = last.player == control.touch_player && last.frame == control.touch_frame;
    hit = {.mere = control.touch_kind == 13, .by_owner = o.touched_last, .owner_before = state.history.touches[seen ? 1 : 0].player == control.owner, .since = match.frame - control.touch_frame,
           .change = control.touch_change, .way = path.velocity, .ball_soon = path.point(static_cast<int>(match.rate * 0.2f + 0.5f)).position};
    if (on_pitch(control.touch_player)) {
      const PlayerMovement& his = state.motion[static_cast<size_t>(control.touch_player)];
      hit.by_mate = !hit.by_owner && team_of(control.touch_player) == team_of(control.owner), hit.place = his.position, hit.facing = his.facing;
    }
    o.hit = &hit;
  }
  if (loses_ball(o, match.rate)) control.owner = kNoPlayer;
}
}  // namespace

void settle_possession(MatchState& state, const MoveMatch& match, const PlayerSetting& setting) {
  take_from_owner(state, match, setting);
  remember_ball(state, match);
}

}  // namespace pes::match
