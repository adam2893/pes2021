#include "match/ball_frame.h"

#include <cmath>
#include <utility>

#include "match/pitch_math.h"
#include "match/pitch_view.h"

// The original has no fused multiply-add. Operation order follows it throughout: regrouping a sum changes the last bit.
#pragma STDC FP_CONTRACT OFF

namespace pes::match {
namespace {

float side_of(float v) { return v < 0.0f ? -1.0f : 1.0f; }

// The place among several that is closest to a line.
struct Closest {
  Vec3 place;
  float distance = 1000.0f;
  void consider(const Vec3& at, float coordinate, float line) {
    const float d = std::fabs(std::fabs(coordinate) - line);
    if (distance > d) distance = d, place = at;
  }
};

Vec3 on_way(const Vec3& from, const Vec3& to, float share) {
  const Vec3 way = to - from;
  return {way.x * share + from.x, way.y * share + from.y, way.z * share + from.z};
}
// The height on the way from `from` to `to` where it has reached x.
float height_at(float x, const Vec3& from, const Vec3& to) {
  const float all = to.x - from.x, share = all != 0.0f ? (x - from.x) / all : 0.0f;
  return share * to.y + (1.0f - share) * from.y;
}
Vec3 level(const Vec3& v) { return {v.x, 0.0f, v.z}; }

GoalSide side_of_goal(const Vec3& from, const Vec3& now, const GoalFrame& goal) {
  const float x = goal.line * side_of(now.x);
  const Vec3 left{x, 0.0f, -1000.0f}, right{x, 0.0f, 1000.0f}, a = level(now), b = level(from);
  Vec3 place;
  if (cross(a, b, left, right)) {
    place = on_way(a, b, *meeting(a, b, left, right));
    place.y = height_at(place.x, from, now);
  } else {
    Closest closest;
    closest.consider(from, from.x, goal.line);
    closest.consider(now, now.x, goal.line);
    place = closest.place;
  }
  const bool between_posts = goal.post_thickness * 0.5f + goal.half_width > std::fabs(place.z);
  return between_posts && goal.bar_thickness * 0.5f + goal.height > place.y ? GoalSide::InGoal : GoalSide::Beside;
}

// For a ball outside the original compares its place with its speed instead of two places, so the part of the net is often the wrong one.
Obstacle part_of_net(const GoalNet::Motion& ball, GoalSide side, const PitchMeasures& pitch) {
  const float x = std::fabs(ball.position.x), top = pitch.goal.height - kBallRadius, post = pitch.goal.half_width - kBallRadius;
  const bool inside = side == GoalSide::InGoal;
  const float y = std::fabs(inside ? ball.position.y : ball.position.y - ball.velocity.y);
  const float z = std::fabs(inside ? ball.position.z : ball.position.z - ball.velocity.z);
  if (y >= top && pitch.net_back_at_top >= x) return inside ? Obstacle::NetTop : Obstacle::NetTopOutside;
  if (z > post && pitch.net_back_at_ground >= x) return inside ? Obstacle::NetSide : Obstacle::NetSideOutside;
  return inside ? Obstacle::NetBack : Obstacle::NetBackOutside;
}

// Where the middle of the ball has passed a line of the pitch between two frames.
Vec3 place_on_line(const Vec3& from, const Vec3& now, const PitchMeasures& pitch) {
  const float x = pitch.goal.line, z = pitch.half_width;
  const std::array<Vec3, 4> corners{{{-x, 0.0f, -z}, {-x, 0.0f, z}, {x, 0.0f, z}, {x, 0.0f, -z}}};
  Closest closest;
  closest.place = {0.0f, -1.0f, 0.0f};
  bool found = false;
  for (size_t i = 0; i < corners.size() && !found; ++i) {
    const Vec3 &a = corners[i], &b = corners[(i + 1) % corners.size()];
    if ((found = cross(from, now, a, b))) closest.place = on_way(from, now, *meeting(from, now, a, b));
  }
  if (!found) {
    closest.consider(from, from.x, x);
    closest.consider(from, from.z, z);
    closest.consider(now, now.x, x);
    closest.consider(now, now.z, z);
  }
  Vec3 place = closest.place;
  place.y = height_at(place.x, from, now);
  return place;
}

// Where the ball has passed a line completely: the first of the two lines on its side of the pitch.
Vec3 place_behind_line(const Vec3& from, const Vec3& now, const PitchMeasures& pitch) {
  const float x = ((pitch.goal.line + kBallRadius) + 0.01f) * side_of(now.x), z = ((pitch.half_width + kBallRadius) + 0.01f) * side_of(now.z);
  Vec3 place = now;
  float first = 100.0f;
  for (const auto& [a, b] : {std::pair<Vec3, Vec3>{{x, 0.0f, -100.0f}, {x, 0.0f, 100.0f}}, {{-100.0f, 0.0f, z}, {100.0f, 0.0f, z}}}) {
    const std::optional<float> share = meeting(from, now, a, b);
    if (share && *share >= 0.0f && *share <= 1.0f && first > *share) first = *share, place = on_way(from, now, first);
  }
  return place;
}

}  // namespace

uint32_t pitch_area(const PitchMeasures& pitch, float x, float z, int side) {
  const float along = std::fabs(x), across = std::fabs(z), length = pitch.goal.line, area = pitch.penalty_area_x;
  uint32_t all = kInside;
  if (length < along || pitch.half_width < across) all = kOutside | (along > length ? kPastGoalLine : kPastTouchline);
  all |= x <= 0.0f ? kNegativeX : kPositiveX;
  all |= z < 0.0f ? kNegativeZ : kPositiveZ;
  if (across >= pitch.penalty_area_half_width) {
    all |= kWing;
    if (along > 12.0f && area - 8.0f > along) all |= kMiddleWing;
    if (along > area - 8.0f && length > along) all |= kDeepWing;
  }
  if (along > area && pitch.penalty_area_half_width > across) {
    const auto towards = static_cast<float>(side);
    all |= towards * x > towards * 0.0f ? kPenaltyArea : kOtherPenaltyArea;
    if (along > pitch.goal_area_x && pitch.goal_area_half_width > across) all |= kGoalArea;
  }
  if (pitch.middle > along && pitch.middle > across) all |= kMiddle;
  return all;
}

static float area_share(const Vec3& place, float from, float to, float inside, float outside, float edge) {
  const float x = std::fabs(place.x), z = std::fabs(place.z);
  if (x > from && to > x && z > inside && outside > z) return 1.0f;
  if (!(x > from - edge && to + edge > x && z > inside - edge && outside + edge > z)) return 0.0f;
  if (z < inside) return (z - (inside - edge)) / (inside - (inside - edge));
  if (z > outside) return (z - (outside + edge)) / (outside - (outside + edge));
  if (from > x) return (x - (from - edge)) / (from - (from - edge));
  if (to < x) return (x - (to + edge)) / (to - (to + edge));
  return 1.0f;
}
float wing_share(const PitchMeasures& pitch, const Vec3& place, float edge) {
  return area_share(place, pitch.penalty_area_x - 8.0f, pitch.goal.line, pitch.penalty_area_half_width, pitch.half_width, edge);
}
float penalty_area_share(const PitchMeasures& pitch, const Vec3& place, float edge) { return area_share(place, pitch.penalty_area_x, pitch.goal.line, 0.0f, pitch.penalty_area_half_width, edge); }

void follow_goal_line(Ball& ball, const BallPath& path, const BallReport& report, const PitchMeasures& pitch, const GoalNet& net, float steps_per_second) {
  const Vec3& now = path.point(0).position;
  if (!(std::fabs(now.x) > pitch.goal.line)) {
    if (!(std::fabs(ball.last_position.x) > pitch.goal.line)) ball.goal_side = GoalSide::Pitch;
  } else if (ball.goal_side == GoalSide::Pitch) {
    ball.goal_side = side_of_goal(report.last_position, now, pitch.goal);
  }

  const GoalNet::Motion before{ball.now.position, ball.now.velocity, ball.now.angular_momentum};
  GoalNet::Motion motion = before;
  if (!net.touch(motion, ball.goal_side, steps_per_second)) return;
  ball.now.position = {motion.position.x, motion.position.y < kBallRadius ? kBallRadius : motion.position.y, motion.position.z};
  ball.now.velocity = motion.velocity;
  ball.now.angular_momentum = motion.angular_momentum;
  ball.new_path = ball.collided = true;
  ball.cause = FlightCause::Contact;
  ball.body_player = kNoPlayer;
  ball.hit = part_of_net(before, ball.goal_side, pitch);
}

bool rest_of_frame_runs(BallPath& path, uint8_t step, bool scene, bool stopped) {
  if (scene || step == kBallAtNewPlace || (step >= kPlay && step <= kLastPlay)) return true;
  if (step != kSceneRunsOut) return false;
  path.drops = path.bounces = {};
  path.drop_on_pitch = false;
  return stopped;
}

void control_ball(Ball& ball, BallPath& path, BallReport& report, const BallFrameSetting& s) {
  ball.holder = kNoPlayer;
  for (int i = kPlayers - 1; i >= 0; --i)
    if (s.touch.kicks[static_cast<size_t>(i)].holds) ball.holder = i;

  if (s.in_hands && !s.in_scene) place_ball(ball, s.in_hands->position, s.in_hands->rotation);
  take_touches(ball, s.touch);
  if (s.in_scene) place_ball(ball, *s.in_scene, {});
  rebuild_path(ball, path, s.touch.constants, s.touch.world, s.situation);
  ball.keeper = s.in_scene ? BallKeeper::Scene : s.in_hands ? BallKeeper::Player : BallKeeper::Flight;
  report_ball(ball, path, report, s);
}

void report_ball(Ball& ball, BallPath& path, BallReport& report, const BallFrameSetting& s) {
  if (s.touch.path.surface != s.surface) path.surface = s.surface, ball.now.surface = ball.path_end.surface = s.surface;
  report.last_position = ball.last_position;
  report.last_velocity = ball.last_velocity;
  path.velocity = ball.now.velocity;
  report.heading = math::direction_degrees(ball.now.velocity);

  const uint32_t last_area = report.area;
  const Vec3 &from = report.last_position, &now = path.point(0).position, &place = ball.now.position;
  report.area = ball.cause == FlightCause::Placed ? 0
                : pitch_area(s.pitch, place.x - side_of(place.x) * kBallRadius, place.z - side_of(place.z) * kBallRadius, 1);
  const float x = s.pitch.goal.line, z = s.pitch.half_width;
  if (x >= std::fabs(from.x) && z >= std::fabs(from.z) && (std::fabs(now.x) >= x || std::fabs(now.z) >= z))
    ball.line_place = place_on_line(from, now, s.pitch);
  if ((report.area & kOutside) != 0 && (last_area & kInside) != 0) {
    report.out_from = from;
    report.out_at = place_behind_line(from, now, s.pitch);
    report.out_on_line = ball.line_place;
  }

  ball.resting = s.in_hands.has_value();
  report.kicker = ball.kicker, report.body_player = ball.body_player, report.body_detail = ball.body_detail;
  report.hit = ball.hit, report.touched_body = ball.touched_body, report.resting = ball.resting, report.special_action = ball.special_action;
  report.moved = ball.moved, report.collided = ball.collided, report.hit_goal = ball.hit_goal, report.kicked = ball.kicked;
  report.cause = ball.cause, report.keeper = ball.keeper;
  if (ball.kicked && on_pitch(ball.kicker)) report.kick = s.touch.kicks[static_cast<size_t>(ball.kicker)];
}

}  // namespace pes::match
