#include "match/kick_order.h"

#include <algorithm>
#include <cmath>

#include "match/pitch_math.h"
#include "math/ramp.h"

namespace pes::match {
namespace {
using math::turn;
using math::wrapped_degrees;

Vec3 beyond(Vec3 from, float direction, float metres) {
  go(from, wrapped_degrees(direction), metres);
  return from;
}

// 0x140A54560: a place outside the pitch becomes the one where the way there leaves it, so many metres before the line.
Vec3 inside(Vec3 place, const Vec3& from, const PitchMeasures& pitch, float metres) {
  const auto held = [&](float Vec3::*over, float Vec3::*along, float line) {
    if (!(std::fabs(place.*over) > line)) return;
    const float there = std::copysign(line, place.*over), wide = std::fabs(place.*along) + 10.0f;
    Vec3 a, b;
    a.*over = b.*over = there, a.*along = wide, b.*along = -wide;
    if (cross(from, place, a, b)) place = plus(from, *meeting(from, place, a, b), place - from);
    else place.*over = there;
  };
  held(&Vec3::x, &Vec3::z, pitch.goal.line - metres), held(&Vec3::z, &Vec3::x, pitch.half_width - metres);
  return place;
}

// 0x140A518F0: whether nobody stands between the posts, widened by so many degrees.
bool free_way(const KickSide& s, float middle, float half, float longest, float wider) {
  const Vec3 goal{s.side * s.pitch.goal.line, 0, 0};
  return std::none_of(s.opponents.begin(), s.opponents.end(), [&](const KickSide::Opponent& o) {
    const float squared = level_squared(s.place, o.soon);
    return longest * longest > squared && squared > 0.0f && (std::fabs(half + half) + wider) * 0.5f > angle(middle, direction(s.place, o.soon)) &&
           angle(direction(s.place, goal), direction(s.place, o.place)) < 90.0f;
  });
}

// 0x140A50620: where in the goal a shot goes, from the side to which the stick points.
Vec3 aim_of_shot(const AskedKick& asked, const KickSide& s, bool chip) {
  const GoalFrame& goal = s.pitch.goal;
  const float line = s.side * goal.line, inside = goal.half_width - 0.2f;
  const std::array<Vec3, 2> posts{Vec3{line, 0, -s.side * inside}, Vec3{line, 0, s.side * inside}};
  const float first = wrapped_degrees(direction(s.place, posts[0])), half = turn(first, direction(s.place, posts[1])) * 0.5f, middle = wrapped_degrees(first + half);
  const float longest = std::fmax(level(s.place, posts[0]), level(s.place, posts[1]));

  const float to_goal = wrapped_degrees(direction({line, 0, 0}, s.place) + 180.0f), stick = turn(to_goal, asked.direction);
  float share = chip ? 0.81f : 0.9f;
  if (s.owner) share = free_way(s, middle, half, longest, 20.0f) ? 0.3f : free_way(s, middle, half, longest, 8.0f) ? 0.5f : share;
  bool aside = std::fabs(stick) > 10.0f;
  if (!aside) {
    for (const Vec3& post : posts) {
      const float to_post = turn(to_goal, direction(s.place, post));
      if ((to_post >= 0.0f) != (stick >= 0.0f)) continue;
      aside = std::fabs(stick) > std::fabs(to_post) * 0.25f;
      break;
    }
  }
  const float sign = !aside || asked.stick == 0.0f ? 0.0f : stick >= 0.0f ? 1.0f : -1.0f;
  const Vec3 spot{line, 0, goal.half_width * 0.9f * share * sign * -s.side};
  const Vec3 end = beyond(s.place, direction(s.place, spot), goal.line);
  const Vec3 corner{line, 0, -s.pitch.half_width}, other{line, 0, s.pitch.half_width};
  if (!cross(s.place, end, corner, other)) return end;
  Vec3 aim = plus(s.place, *meeting(s.place, end, corner, other), end - s.place);
  aim.y = 0;
  return aim;
}

// Away with the ball: far to the side, less far straight on, and never across his own goal.
Vec3 aim_of_clearance(const AskedKick& asked, const KickSide& s, bool manual) {
  const float line = s.pitch.goal.line, half = s.pitch.half_width, box = s.pitch.penalty_area_half_width;
  float way = asked.direction;
  if (asked.stick == 0.0f) {
    const float aside = std::fabs(s.place.z) > box ? (s.place.z < 0.0f ? 1.0f : -1.0f) : angle(180.0f, s.facing) < 90.0f ? -1.0f : 1.0f;
    way = direction(s.place, {s.place.x + s.side * 30.0f, 0, s.place.z + aside * 7.5f});
  }
  const float off = angle(s.side > 0.0f ? 90.0f : 270.0f, way);
  if (!manual) {
    const auto to_line = [&](float z) { return direction(s.ball, {-s.side * line, 0, z}); };
    const float middle = to_line(0), one = to_line(-s.side * box), two = to_line(s.side * box);
    const float low = std::min(one, two), high = std::max(one, two);
    if (low < way && way < high) way = middle <= way ? high : low;
  }
  const float share = off <= 10.0f || off >= 170.0f ? 0.0f : off < 80.0f ? (off - 10.0f) / 70.0f : off <= 100.0f ? 1.0f : (170.0f - off) / 70.0f;
  Vec3 from = s.place;
  from.y = 0;
  return beyond(from, way, 1.4f * (half + share * (line - half)));
}

bool beside_the_area(const KickSide& s) {   // 0x140977610: the player, not the ball
  const float wide = (s.pitch.goal_area_half_width - s.pitch.penalty_area_half_width) * 0.3f + s.pitch.penalty_area_half_width;
  return s.side * s.place.x >= s.pitch.penalty_area_x - 10.0f && std::fabs(s.place.z) > wide;
}
}  // namespace

OrderedKick order_kick(const AskedKick& asked, const KickSide& s) {
  OrderedKick out;
  KickOrder& order = out.order;
  KickCommand& command = order.command;
  const auto has = [&](KickFlag flag) { return (asked.flags & flag) != 0; };
  order.aim_kind = asked.task;
  command.direction = asked.direction, command.lift = asked.stick, command.power = asked.power;
  const bool manual = command.as_aimed = has(kKickManual);
  const auto by_power = [&](float full, float least, float more) { return math::ramp_up(asked.power, 0.2f, full) * more + least; };   // metres
  Vec3& aim = command.wish.note.aim;
  switch (asked.task) {
    case kTaskLongPass:
      order.action = kAirPass, command.turned = has(kKickSteady), command.loft = has(kKickLifted) ? 3 : 2;
      aim = beyond(s.ball, asked.direction, asked.power * 30.0f + 15.0f), aim.y = 1.0f;
      out.missing = !manual && beside_the_area(s);
      break;
    case kTaskCross:
      order.action = kAirPass, command.turned = has(kKickSteady), command.loft = has(kKickLow) ? 0 : has(kKickLifted) ? 3 : 2;
      aim = beyond(s.ball, asked.direction, by_power(1.0f, 15.0f, 32.0f));
      out.missing = true;
      break;
    case kTaskClearance:
      order.action = kAirPass, command.loft = 2;
      aim = aim_of_clearance(asked, s, manual);
      break;
    case kTaskThroughPass:
      order.action = kGroundPass, command.loft = 2, command.turned = has(kKickSteady), command.through = has(kKickLifted) ? 2 : 0;
      aim = inside(beyond(s.place, asked.direction, asked.power * 20.0f + 5.0f), s.ball, s.pitch, 1.0f), command.wish.asked_speed = 10.0f;
      break;
    case kTaskShot:
      order.action = kShot, command.loft = 2, command.through = has(kKickLifted) ? 2 : has(kKickSteady) ? 1 : 0;
      aim = manual ? beyond(s.ball, asked.direction, level(s.place, {s.side * s.pitch.goal.line, 0, 0})) : aim_of_shot(asked, s, has(kKickLifted));
      break;
    default:
      order.action = kGroundPass, order.aim_kind = kTaskShortPass, command.loft = 2, command.turned = has(kKickSteady) || has(kKickLifted);
      aim = beyond(s.ball, asked.direction, manual ? by_power(0.9f, 8.0f, 22.0f) : between(2.25f, 30.0f, math::ramp_up(asked.power, 0.2f, 1.0f) * 100.0f));
  }
  order.look_at = aim;
  if (order.action != kShot && order.aim_kind != kTaskClearance && !(manual && order.aim_kind == kTaskShortPass)) command.wish.note.second = aim;
  return out;
}

}  // namespace pes::match
