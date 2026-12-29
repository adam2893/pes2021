#include "match/ball_contacts.h"

#include <algorithm>
#include <cmath>

#include "match/ball_launch.h"
#include "math/crt_math.h"

// The original has no fused multiply-add. Operation order follows it throughout: regrouping a sum changes the last bit.
#pragma STDC FP_CONTRACT OFF

namespace pes::match {

namespace {
using math::length;
using math::unit;

constexpr float kDegrees = 57.295776f, kRadians = 0.017453292f, kPi = 3.1415927f;
constexpr float kRestingHeight = kBallRadius, kRaisedPitchSurroundings = -2.55f;  // of the ball's middle on the ground
constexpr float kMostSpeed = 19.444445f, kMostRise = 13.888889f;                  // 70 and 50 km/h after a contact
constexpr float kMostSpin = 8.0f;                                                 // revolutions per second
constexpr float kPush = 1.1f;
constexpr float kNever = -1.0f;
constexpr Vec3 kNoGoalContact{0.0f, -100.0f, 0.0f};

float dot(const Vec3& a, const Vec3& b) { return (a.x * b.x + a.y * b.y) + a.z * b.z; }
float square(const Vec3& v) { return (v.x * v.x + v.y * v.y) + v.z * v.z; }
Vec3 scaled(const Vec3& v, float s) { return {v.x * s, v.y * s, v.z * s}; }
Vec3 cross(const Vec3& a, const Vec3& b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
float side(float v) { return v >= 0.0f ? 1.0f : -1.0f; }
float angle_between(const Vec3& a, const Vec3& b) { return math::crt_acos(std::clamp(dot(a, b), -1.0f, 1.0f)) * kDegrees; }
Quaternion turn(const Vec3& axis, float half_angle) {
  const float s = math::crt_sin(half_angle);
  return {axis.x * s, axis.y * s, axis.z * s, math::crt_cos(half_angle)};
}

// The direction a hard obstacle or a body sends the ball back to. Between the surface's own and the one straight against the way the ball
// comes, closest to the first for a ball that comes in flat; goals, boards and walls follow their surface by nine tenths.
Vec3 answer(const Vec3& normal, const Vec3& relative, ContactKind kind) {
  const Vec3 back = unit(scaled(relative, -1.0f));
  const float angle = angle_between(normal, back);
  const bool obstacle = kind == ContactKind::Boards || kind == ContactKind::Surroundings || kind == ContactKind::Goal || kind == ContactKind::CornerFlag;
  const float flat = (1.0f - std::fabs(90.0f - angle) / 90.0f) * (obstacle ? 0.1f : 1.0f);
  return math::rotate(turn(unit(cross(back, normal)), ((1.0f - flat) * angle + flat * 90.0f) * kRadians * 0.5f), back);
}

// The same for a limb: turned away from the direction the limb points to.
Vec3 answer_of_limb(const Vec3& normal, const Quaternion& limb) {
  const Vec3 along = math::rotate(limb, {1.0f, 0.0f, 0.0f});
  const Vec3 across = unit(normal - scaled(along, dot(normal, along)));
  const float angle = angle_between(normal, across);
  const float half = (1.0f - std::fabs(90.0f - angle) / 90.0f) * (90.0f - angle) * kRadians * 0.5f;
  return math::rotate(turn(unit(cross(normal, across)), half), normal);
}

const Quaternion* limb_rotation(const Contact& c, const std::array<Limbs, kPlayers>& limbs, Quaternion& bone) {
  constexpr Quaternion kPart6{-0.59262103f, 0.37458399f, 0.60193402f, 0.382312f}, kOthers{-0.59818703f, 0.37641299f, 0.59638602f, 0.380539f};
  if (c.part != 3 && (c.part < 6 || c.part > 8)) return nullptr;
  const Limbs& all = limbs.at(static_cast<size_t>(c.player));
  const Quaternion& q = c.part == 3 ? all.part3 : c.part == 6 ? all.part6 : c.part == 7 ? all.part7 : all.part8;
  bone = math::multiply(q, c.part == 6 ? kPart6 : kOthers);
  return &bone;
}

}  // namespace

Crossing crossing(const Vec3& from, const Vec3& to, const Vec3& centre, float reach) {
  // The original leaves the height out of this length. For the bar that is wrong: only the way across the goal line counts.
  const float way = (from.z - to.z) * (from.z - to.z) + (from.x - to.x) * (from.x - to.x);
  if (way == 0.0f) return {};
  const Vec3 off = from - centre;
  const float b = ((to.y - from.y) * off.y + (to.x - from.x) * off.x) + (to.z - from.z) * off.z;
  const float inside = b * b - (square(off) - reach * reach) * way;
  if (std::fabs(inside) < 1.1920929e-7f) return {-(b / way), -(b / way)};
  if (inside <= 0.0f) return {};
  const float root = std::sqrt(inside);
  return {(-b - root) / way, (root - b) / way};
}

namespace {

struct Surface {
  Vec3 place, normal;
  float gap;
};

// Posts and bar are round. The physics engine's contact is replaced by the exact one of the ball's way in this frame, if there is one.
Surface round_goal(const Surface& found, const GoalFrame& goal, const Vec3& ball, const Vec3& velocity, const Vec3& relative, float rate) {
  const float half = goal.post_thickness * 0.5f, x = (goal.line - half) * side(found.place.x);
  const Vec3 post{x, 0.0f, (half + goal.half_width) * side(found.place.z)}, bar{x, goal.bar_thickness * 0.5f + goal.height, 0.0f};
  const Vec3 from{ball.x - velocity.x / rate, ball.y - velocity.y / rate, ball.z - velocity.z / rate};
  const float reach = half + kBallRadius;
  const Crossing at_post = crossing({from.x, 0.0f, from.z}, {ball.x, 0.0f, ball.z}, post, reach);
  const Crossing at_bar = crossing({from.x, from.y, 0.0f}, {ball.x, ball.y, 0.0f}, bar, reach);

  float when = kNever;
  bool is_post = true;
  const auto earlier = [&when](float t) { return t >= 0.0f && t <= 1.0f && (when < 0.0f || when > t); };
  for (const float t : {at_post.first, at_post.second})
    if (earlier(t) && half + goal.height >= t * (ball.y - from.y) + from.y) when = t;
  for (const float t : {at_bar.first, at_bar.second})
    if (earlier(t) && half + goal.half_width >= std::fabs(t * (ball.z - from.z) + from.z)) when = t, is_post = false;
  if (when < 0.0f) return found;

  const Vec3 middle{when * (ball.x - from.x) + from.x, when * (ball.y - from.y) + from.y, when * (ball.z - from.z) + from.z};
  const Vec3 centre = is_post ? Vec3{post.x, middle.y, post.z} : Vec3{bar.x, bar.y, middle.z};
  const auto on_surface = [&](float ball_at, float centre_at) { return goal.post_thickness * (ball_at - centre_at) * 0.5f / reach + centre_at; };
  const Vec3 place{on_surface(middle.x, centre.x), on_surface(middle.y, centre.y), on_surface(middle.z, centre.z)};
  Vec3 out = place - centre;
  (is_post ? out.y : out.z) = 0.0f;
  if ((out.y * relative.y + out.x * relative.x) + out.z * relative.z >= 0.0f) return found;
  return {place, unit(out), 0.0f};
}

Obstacle part_of_goal(const Contact& c, const GoalFrame& goal, const BallPath& path) {
  if (std::fabs(c.object_place.x) > goal.line + 1.0f) return Obstacle::GoalRear;
  const bool between = goal.half_width - goal.post_thickness * 0.5f > std::fabs(path.point(0).position.z);
  return between && c.place.y > goal.height - goal.bar_thickness * 0.5f ? Obstacle::Bar : Obstacle::Post;
}

Shake shake(const Ball& ball, float height, const Vec3& velocity_before) {
  const Vec3 change = scaled(ball.now.velocity - velocity_before, -1.0f);
  const auto half_impulse = [](float v) { return v * 0.43f * 0.5f; };  // 0.43 kg
  return {static_cast<uint8_t>((ball.now.position.x >= 0.0f ? 1 : 0) + (ball.now.position.z < 0.0f ? 0 : 2)), height,
          {half_impulse(change.x), half_impulse(change.y), half_impulse(change.z)}};
}

// All contacts of the frame, each weighted with the speed at which the ball runs into it.
struct Contacts {
  float weight = 0;  // below 0
  Vec3 velocity, spin, normal, answer, place;
  float slide = 0, bounce = 0;
  bool any = false, gripped = false, only_14 = true, goal_front = false, goal_rear = false, corner_flag = false;

  static void add(Vec3& sum, float w, const Vec3& v) { sum = {sum.x + w * v.x, sum.y + w * v.y, sum.z + w * v.z}; }
};

struct Material {
  float slide, bounce;
};
Material material(const Contact& c, float fast) {
  if (c.kind != ContactKind::Grip && c.kind != ContactKind::Body && c.kind != ContactKind::OtherBody) return {0.9f, 0.6f};
  switch (c.part) {
    case 2: case 3: case 5: case 6: case 10: case 12: case 13: case 16: case 17:
      return {0.75f, 0.45f - fast * 100.0f * 0.049999982f / 100.0f};
    default:
      return {0.7f, 0.4f};
  }
}

Obstacle obstacle_of(const Contact& c, const ContactSetting& s) {
  switch (c.kind) {
    case ContactKind::Boards: return Obstacle::Boards;
    case ContactKind::Surroundings: return Obstacle::Surroundings;
    case ContactKind::Goal: return part_of_goal(c, s.goal, s.path);
    case ContactKind::CornerFlag: return Obstacle::CornerFlag;
    case ContactKind::Object13: return Obstacle::Object13;
    case ContactKind::Object14: return Obstacle::Object14;
    case ContactKind::Object16: return Obstacle::Object15;
    default: return Obstacle::None;
  }
}

Contacts collect(Ball& ball, const ContactSetting& s) {
  Contacts all;
  const Vec3 velocity = ball.now.velocity;
  const float rate = s.world.steps_per_second, kmh = length(velocity) * 3.6f;
  const float fast = kmh > 40.0f ? (kmh < 60.0f ? (kmh - 40.0f) / 20.0f : 1.0f) : 0.0f;

  // Either the goal counts or everything else, whichever is closer to the ball.
  float to_goal = 10000.0f, to_others = 2500.0f;
  bool goal_near = false;
  for (const Contact& c : s.contacts) {
    const float distance = square(s.path.point(0).position - c.place);
    if (c.kind == ContactKind::Goal) goal_near = true, to_goal = std::fmin(to_goal, distance);
    else to_others = std::fmin(to_others, distance);
  }
  const bool only_goal = goal_near && !(to_others < to_goal), no_goal = goal_near && to_goal > to_others;

  bool body_known = false;
  const auto met_body = [&](const Contact& c) {
    ball.body_player = c.player;
    ball.body_detail = c.part;
    body_known = true;
  };
  for (const Contact& c : s.contacts) {
    const bool is_goal = c.kind == ContactKind::Goal, is_body = c.kind == ContactKind::Body || c.kind == ContactKind::OtherBody;
    if ((only_goal && !is_goal) || (no_goal && is_goal) || (c.kind == ContactKind::OtherBody && c.state == 3)) continue;
    if (c.state == 1 || c.state == 2 || c.state == 6 || c.kind == ContactKind::Grip) {
      met_body(c);
      all.gripped = all.any = true;
    }
    const bool from_body = is_body || c.kind == ContactKind::Grip;
    const Obstacle obstacle = obstacle_of(c, s);
    if (from_body ? ball.kick_shield != 0 && ball.last_player == c.player : obstacle == Obstacle::None) continue;

    const Vec3 surface_velocity = rate * c.velocity, relative = velocity - surface_velocity;
    const float w = dot(relative, c.normal);
    if ((c.kind == ContactKind::Object14 && c.normal.y >= 0.99999f) || w > 0.0f) continue;
    all.any = true;
    all.weight += w;
    if (is_body) {
      if (!body_known && w < 0.0f) {
        met_body(c);
        ball.touched_body = true;
      }
    } else if (!from_body) {
      if (!body_known) ball.body_player = kNoPlayer;
      ball.hit = obstacle;
      if (is_goal || c.kind == ContactKind::CornerFlag) ball.hit_goal = true;
      if (c.kind == ContactKind::CornerFlag) all.corner_flag = true;
      if (is_goal) (std::fabs(ball.now.position.x) <= (std::fabs(s.goal.line) + 55.475f) * 0.5f ? all.goal_front : all.goal_rear) = true;
    }

    Surface surface{c.place, c.normal, c.gap};
    if (is_goal) surface = round_goal(surface, s.goal, ball.now.position, velocity, relative, rate);
    Vec3 back = surface.normal;
    Quaternion bone;
    if (const Quaternion* limb = limb_rotation(c, s.limbs, bone)) back = answer_of_limb(surface.normal, *limb);
    else if (dot(surface.normal, velocity) < 0.0f) back = answer(surface.normal, relative, c.kind);

    const Material m = material(c, fast);
    const float slide = (1.0f - ball.recent_contact) * m.slide + ball.recent_contact, bounce = (1.0f - ball.recent_contact) * m.bounce + ball.recent_contact;
    // Only what the surface's own movement gives the ball; the ball's speed follows once for all contacts together.
    const Rebound r = rebound(surface.normal, back, {}, surface_velocity, slide, bounce, kPush, 0.0f, kBallInverseInertia * ball.now.angular_momentum);
    all.only_14 = all.only_14 && c.kind == ContactKind::Object14;
    Contacts::add(all.velocity, w, r.velocity);
    Contacts::add(all.spin, w, r.spin);
    Contacts::add(all.normal, -w, surface.normal);
    Contacts::add(all.answer, -w, back);
    all.slide += w * slide;
    all.bounce += w * bounce;
    const float to_middle = surface.gap + kBallRadius;
    Contacts::add(all.place, w, {to_middle * back.x + surface.place.x, to_middle * back.y + surface.place.y, to_middle * back.z + surface.place.z});
  }
  all.normal = unit(all.normal);
  all.answer = unit(all.answer);
  return all;
}

// The new speed keeps the ball above the ground, no faster than it came (`speed_before` squared) and below the limits. Returns it.
float limit_speed(Ball& ball, float ground, float speed_before, float rate) {
  Vec3& v = ball.now.velocity;
  v.y = v.y - 9.80665f / rate * ball.recent_contact;
  if (ground > v.y / rate + ball.now.position.y) {
    const float rise = rate * (ground - (v.y / rate + ball.now.position.y)) + v.y, speed = std::sqrt(square(v));
    const float level = std::sqrt(std::fmax(speed * speed - rise * rise, 0.0f));
    v = scaled(unit({v.x, 0.0f, v.z}), level);
    v.y = rise;
  }
  const float now = square(v);
  float speed = std::sqrt(now);
  if (ball.recent_contact > 0.0f && now > speed_before && now > 69.44446f) {  // 30 km/h
    const float before = std::sqrt(speed_before);
    v = scaled(v, before / speed);
    speed = before;
  }
  if (speed >= kMostSpeed) {
    v = scaled(v, kMostSpeed / speed);
    speed = kMostSpeed;
  }
  if (const float rise = std::fabs(v.y); rise >= kMostRise) {
    v = scaled(v, kMostRise / rise);
    speed = std::sqrt(square(v));
  }
  return speed;
}

// Returns the new speed.
float bounce_off(Ball& ball, const Contacts& all, const ContactSetting& s, float ground) {
  const Vec3 before = ball.now.velocity;
  const auto mean = [&](const Vec3& v) { return Vec3{v.x / all.weight, v.y / all.weight, v.z / all.weight}; };
  const Vec3 spin = kBallInverseInertia * ball.now.angular_momentum;
  const Rebound r = rebound(all.normal, all.answer, before, {}, all.slide / all.weight, all.bounce / all.weight, kPush, 0.0f, spin);
  Vec3 v = mean(all.velocity) + r.velocity;
  if (all.only_14) v = scaled(v, 0.1f) + scaled(before, 0.9f);

  const auto change = [](float from, float to) { return (from - to) * 3.6f * ((from - to) * 3.6f); };
  if (all.goal_front || change(before.z, v.z) + change(before.x, v.x) >= 100.0f) {  // 10 km/h
    ball.now.position = mean(all.place);
    ball.now.position.y = std::max(ball.now.position.y, ground);
  }
  ball.now.velocity = v;
  const float speed = limit_speed(ball, ground, square(before), s.world.steps_per_second);

  // A hard contact turns the present spin into the one of the bounce.
  const float hard = std::fabs(-dot(before, all.normal) * 3.6f);
  const float share = (hard > 2.0f ? (hard < 6.0f ? (hard - 2.0f) * 0.25f : 1.0f) : 0.0f) * 0.6f + 0.24f;
  Vec3 w = (spin + mean(all.spin)) + scaled(r.spin - spin, share);
  const float turns = length(w) * 0.5f / kPi;
  if (turns > kMostSpin) w = scaled(w, kMostSpin / turns);
  ball.now.angular_momentum = kBallInertia * w;
  ball.cause = FlightCause::Contact;
  ball.collided = true;
  return speed;
}

// A ball that has come to lie on the bar rolls off it.
void leave_bar(Ball& ball, const GoalFrame& goal) {
  const Vec3& p = ball.now.position;
  Vec3& v = ball.now.velocity;
  const float middle = goal.line - goal.post_thickness * 0.5f, x = std::fabs(p.x), top = goal.bar_thickness + goal.height;
  if (x <= middle - kBallRadius || middle + kBallRadius <= x || p.y <= top || top + 2.0f * kBallRadius <= p.y ||
      goal.post_thickness + goal.half_width <= std::fabs(p.z) || v.z * v.z + v.x * v.x > 0.019290125f)
    return;
  v.x = (x < 52.5f ? -0.5555556f : 0.5555556f) * (p.x < 0.0f ? -1.0f : 1.0f);  // 2 km/h
}
}  // namespace

std::array<bool, 2> at_hips(std::span<const Contact> contacts, int32_t player, const Hips& hips) {
  struct Place {
    Vec3 from_middle;  // metres, of a body of size 1
    float radius;
    uint32_t parts;
  };
  constexpr std::array<Place, 2> kPlaces{{{{-0.18f, 0.3f, 0}, 0.18f, 0x93}, {{0.2f, 0.25f, 0}, 0.23f, 0x181}}};  // 0x14344E268; parts 0, 1, 4, 7 and 0, 7, 8
  std::array<bool, 2> touched{};
  for (size_t i = 0; i < kPlaces.size(); ++i) {
    const auto& [from_middle, radius, parts] = kPlaces[i];
    const Vec3 at = hips.at + rotate(hips.turned, hips.size * from_middle);
    const float reach = radius * hips.size;
    for (const Contact& c : contacts)
      touched[i] |= c.player == player && (c.kind == ContactKind::Body || c.kind == ContactKind::OtherBody) && (parts >> c.part & 1) != 0 && reach * reach > square(at - c.place);
  }
  return touched;
}

Shakes resolve_contacts(Ball& ball, const ContactSetting& s) {
  constexpr float kCornerFlagHeight = 1.5f;
  Shakes shakes;
  ball.goal_contact = kNoGoalContact;
  const Vec3 before = ball.now.velocity;
  const float speed_before = square(before);
  float speed_after = speed_before + speed_before;  // without a contact nothing has slowed the ball down
  const bool off_plateau = s.world.raised_pitch && (std::fabs(ball.now.position.x) > 60.0f || std::fabs(ball.now.position.z) > 39.7f);
  const float ground = off_plateau ? kRaisedPitchSurroundings : kRestingHeight;

  if (s.match_runs && ball.resting) {
    if (s.holder != kNoPlayer) ball.body_player = s.holder, ball.body_detail = s.holder_action;
  } else if (s.match_runs) {
    const Contacts all = collect(ball, s);
    if (all.gripped) {
      if (all.weight != 0.0f) ball.goal_contact = {all.place.x / all.weight, all.place.y / all.weight, all.place.z / all.weight};
    } else if (std::fabs(all.weight) > 0.000001f) {
      const float speed = bounce_off(ball, all, s, ground);
      speed_after = speed * speed;
    }
    if (all.any) {
      ball.now.position.y = std::max(ball.now.position.y, ground);
      ball.new_path = true;
    }
    if (all.corner_flag) shakes.corner_flag = shake(ball, kCornerFlagHeight, before);
    if (all.goal_rear) shakes.goal = shake(ball, ball.now.position.y, before);
  }

  ball.moved = false;
  ball.keeper = BallKeeper::Nobody;  // until the end of the frame says who
  if (ball.kick_shield != 0) --ball.kick_shield;
  ball.recent_contact = speed_before <= speed_after ? std::max(ball.recent_contact - 5.0f / s.world.steps_per_second, 0.0f) : 1.0f;
  leave_bar(ball, s.goal);
  return shakes;
}

}  // namespace pes::match
