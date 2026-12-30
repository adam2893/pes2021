#include "match/next_play.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "match/pitch_lines.h"
#include "match/player_kick.h"

namespace pes::match {
namespace {

constexpr int32_t kTraps = 7, kLast = BallPath::kPoints - 1;

// The frame of the touch his movement is about, and how far he is; no touch: 0.
struct Touching { int32_t frame = 0, touch = 0; };
Touching touching(const MatchState& state, size_t i, const PlayerSetting& setting, float rate) {
  const PlayerMovement& motion = state.motion[i];
  const auto touches = setting.animation.info.touches.of(motion.clip);
  if (touches.empty()) return {};
  const int32_t touch = anim::match_frames(touches[std::min(static_cast<size_t>(state.actions[i].touch), touches.size() - 1)].frame, 1.0f, rate);
  return {frames_played(state.bodies[i], motion.clip, {setting.animation, 1.0f, rate}), touch};
}

// Frames since somebody touched the ball, or since the play began.
int32_t since_touch(const MatchState& state, const MoveMatch& match) { return std::min(match.phase_frames, match.frame - state.control.touch_frame); }

// Where he plays the ball if he is the first to do so.
std::optional<Vec3> plays_at(const MatchState& state, size_t i, const MoveMatch& match, const PlayerSetting& setting) {
  constexpr float kHalfLane = 0.7f, kFacesIt = 40.0f, kHalfLaneBehind = 0.4f, kLane = 100.0f;
  const BallPath& path = state.ball_path.published;
  const PlayerMovement& motion = state.motion[i];
  const PlayerAction& action = state.actions[i];
  const bool gave_up = is_open_play_kick(action.kind) && action.kick.step == KickStep::broken_off;
  if (action.kind == kTraps || is_open_play_kick(action.kind)) {
    const Touching at = touching(state, i, setting, match.rate);
    if (at.touch != 0 && at.touch >= at.frame && !gave_up) return path.point(std::min(at.touch - at.frame, kLast)).position;
    if (at.touch != 0 && gave_up) return {};
  }
  if (static_cast<float>(since_touch(state, match)) <= match.rate * 0.2f) return {};
  const Vec3& ball = path.point(0).position;
  const float way = direction(ball, path.point(static_cast<int>(match.rate)).position);
  if (!in_lane(motion.position, ball, way, kHalfLane, kLane)) return {};
  if (angle(motion.facing, match.ball_way) <= kFacesIt && !in_lane(motion.position, ball, way, kHalfLaneBehind, kLane)) return {};
  const Vec3& there = path.point(frames_to_pass(path, motion.position)).position;
  if (setting.builds[i].size * 1.8f <= there.y) return {};
  return there;
}

}  // namespace

int32_t frames_to_pass(const BallPath& path, const Vec3& place) {
  constexpr float kElsewhere = 160.0f;
  const Vec3& ball = path.point(0).position;
  const auto gone = [&](int32_t frame) { return level_squared(ball, path.point(frame).position); };
  const float far = level_squared(ball, place);
  int32_t last = kLast;
  float most = gone(last);
  if (const int32_t lands = path.drops.frames[0]; far > most && lands != 0 && gone(lands) > far) most = gone(lands), last = lands;
  if (far == most && level(path.velocity, {}) == 0.0f) return 0;
  if (std::fabs(math::turn(math::direction_degrees(path.velocity), direction(ball, place))) > kElsewhere || most <= far) return last;
  int32_t first = 0;
  do {
    const int32_t between = first + (last - first) / 2;
    (gone(between) <= far ? first : last) = between;
  } while (std::abs(first - last) >= 5);
  for (; first <= last; ++first)
    if (gone(first) >= far) return first;
  return 0;
}

int32_t frames_to_ball(const BallPath& path, const Vec3& place, float rate) {
  constexpr float kSprint = 28.0f, kReach = 0.5f, kHigh = 1.0f;
  int32_t frame = 0;
  while (frame < kLast && (path.point(frame).position.y > kHigh || level(path.point(frame).position, place) > per_frame(kSprint, rate) * static_cast<float>(frame) + kReach)) ++frame;
  return frame;
}
Vec3 meets_ball(const BallPath& path, const Vec3& place, float rate) { return path.point(frames_to_ball(path, place, rate)).position; }

int32_t first_at_ball(const MatchState& state, int32_t side, float rate) {
  int32_t first = kLast;
  for (size_t p = 0; p < static_cast<size_t>(kPlayers); ++p)
    if (state.bodies[p].now.clip >= 0 && team_of(static_cast<int32_t>(p)) == side) first = std::min(first, frames_to_ball(state.ball_path.published, state.motion[p].position, rate));
  return first;
}

void expect_next_play(MatchState& state, const MoveMatch& match, const PlayerSetting& setting) {
  constexpr float kHigh = 1.5f, kJumps = 3.0f, kSame = 1.0f;
  if (match.phase != 1) return;
  const BallPath& path = state.ball_path.published;
  const Vec3 ball = path.point(0).position, before = state.next_play.place;
  const BallHistory::Run& run = state.history.runs[0];
  const float scale = match.rate / 54.0f, from = scale * 3.0f, to = scale * 10.0f, since = static_cast<float>(since_touch(state, match));
  const float share = from >= since ? 0.0f : since >= to ? 1.0f : (since - from) / (to - from);

  NextPlay next{.place = path.point(static_cast<int>(to * share)).position};
  if (path.drops.position[0].y >= 0.0f && ball.y > kHigh) {
    next.place = path.drops.position[0];
  } else if (on_pitch(run.owner)) {
    const Touching at = touching(state, static_cast<size_t>(run.owner), setting, match.rate);
    if (at.touch != 0 && at.frame <= at.touch) {
      const float percent = (at.frame <= 0 ? 0.0f : at.frame >= at.touch ? 1.0f : static_cast<float>(at.frame) / static_cast<float>(at.touch)) * 100.0f;
      const Vec3& touched = path.point(std::min(at.touch - at.frame, kLast)).position;
      next.place.x = between(next.place.x, touched.x, percent), next.place.z = between(next.place.z, touched.z, percent);
    }
  }
  if (!on_pitch(run.owner)) {
    float nearest = 10000.0f;
    for (size_t p = 0; p < static_cast<size_t>(kPlayers); ++p) {
      if (state.bodies[p].now.clip < 0) continue;
      const std::optional<Vec3> there = plays_at(state, p, match, setting);
      if (!there) continue;
      const float far = level(ball, *there);
      const bool was = static_cast<int32_t>(p) == state.next_play.player;
      if (std::fabs(nearest - far) < kSame ? was : nearest > far) nearest = far, next = {*there, static_cast<int32_t>(p)};
    }
  }
  // It does not jump by little steps: right after somebody has got or lost the ball it follows slowly.
  if (kJumps > level(before, next.place) && (on_pitch(run.owner) || since >= 4.0f)) {
    const float frames = static_cast<float>(run.frames), percent = (frames <= 0.0f ? 0.0f : frames >= 10.0f ? 1.0f : frames / 10.0f) * 90.0f + 10.0f;
    next.place = {between(before.x, next.place.x, percent), between(before.y, next.place.y, percent), between(before.z, next.place.z, percent)};
  }
  state.next_play = next;
}

}  // namespace pes::match
