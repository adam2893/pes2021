#include "match/press.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <optional>

#include "match/pitch_math.h"
#include "match/player_frame.h"
#include "math/ramp.h"

namespace pes::match {
namespace {

using math::ramp_down;
using math::ramp_up;
using math::turn;
using math::wrapped_degrees;

constexpr int32_t kStands = 1, kReceives = 7;   // kinds of gait; number of a task
constexpr float kFar = 50.0f;                   // metres along a line

float sign_of(float v) { return v < 0.0f ? -1.0f : 1.0f; }

// Where a line comes closest to a place; nothing when that is beyond one of its ends. 0x140A90FD0
std::optional<Vec3> foot_on(const Vec3& a, const Vec3& b, const Vec3& place) {
  const Vec3 line = b - a;
  const float squared = line.z * line.z + line.x * line.x;
  if (0.00000011920929f > squared) return {};
  const float share = ((line.x * place.x + place.y * 0.0f + line.z * place.z) - (line.x * a.x + 0.0f + line.z * a.z)) / squared;
  if (0.0f > share || share > 1.0f) return {};
  return Vec3{line.x * share + a.x, line.y * share + a.y, line.z * share + a.z};
}

// 0 up to `from`, 1 between `full` and `until`, 0 from `to` on. 0x1405C6560
float hill(float v, float from, float full, float until, float to) {
  if (from >= v || v >= to) return 0.0f;
  if (v >= full && until >= v) return 1.0f;
  return full > v ? (v - from) / (full - from) : (v - to) / (until - to);
}

// The actions that have to do with the ball, the ones of a goalkeeper among them. 0x140A6E050
bool at_the_ball(int32_t action) {
  constexpr std::array<int8_t, 40> kThem{4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 25, 27, 28, 31, 32, 33, 35, 36, 37, 38, 39, 41, 42, 43, 50, 51, 54, 56, 57, 58, 59, 60, 61, 63, 64, 65, 66, 68, 69};
  return std::ranges::binary_search(kThem, action);
}

struct Search {
  const PressSituation& s;
  const PressBody &own = s.own, &other = s.other;
  const Vec3 &place = own.place, &his = other.place;

  float side() const { return static_cast<float>(s.side); }
  float attack_way() const { return s.side > 0 ? 90.0f : 270.0f; }
  static float length(const Vec3& v) { return std::sqrt(v.y * v.y + v.x * v.x + v.z * v.z); }
  float speed(const PressBody& who) const { return kmh_from(length(who.step), s.rate); }
  Vec3 ball(int32_t frames = 0) const { return s.ball.point(frames).position; }
  int32_t sixth() const { return static_cast<int32_t>(static_cast<uint32_t>(s.rate) / 6); }

  // Past the first part of a movement that takes him on: `share` of the way to its touch.
  bool on_his_way(float share_above, float share_below) const {
    return runs_on(other.action) && other.touch != 0 && static_cast<float>(other.frame) > static_cast<float>(other.touch) * share_above / share_below;
  }
  // The way he is going to take with the ball. 0x140638FB0
  float his_way() const {
    constexpr float kTurns = 10.0f;
    if (other.gait != kStands && std::fabs(turn(other.facing, other.action_way)) > kTurns && other.touch != 0 && static_cast<float>(other.frame) > static_cast<float>(other.touch) * 0.25f)
      return other.action_way;
    return other.facing;
  }

  Vec3 where_ball_goes() const;
  float beside(Vec3& target, float kept_side) const;
  Vec3 target(PressMemory& memory) const;
  bool runs_along(const Vec3& target) const;
  bool closes(const Vec3& target, float way, bool before) const;
  void decide(PressRun& run, bool closing) const;
  int32_t pace_for(const Vec3& target, float far, float way, int32_t action) const;
};

// 0x140639100
Vec3 Search::where_ball_goes() const {
  if (!s.owned) {
    const Vec3 soon = ball(static_cast<int32_t>(s.rate * 0.1f + 0.5f));
    return level_squared(soon, s.next_play) <= level_squared(soon, s.meets_ball) ? s.next_play : s.meets_ball;
  }
  float share = ramp_up(level(ball(), place), 4.0f, 8.0f) * 0.3f + 0.3f;
  if (other.pace == 4) share += 0.2f;
  float way = s.ball_way;
  if (runs_on(other.action) && other.touch != 0 && static_cast<float>(other.frame) > static_cast<float>(other.touch) * 0.4f) way = his_way();
  const float step = length(s.ball.velocity) / s.rate;
  const uint32_t frames = static_cast<uint32_t>(s.rate * share + 0.5f);
  Vec3 out = ball();
  go(out, wrapped_degrees(way), step * static_cast<float>(frames));
  return out;
}

// He does not run at the ball but a little to one side, between the opponent and where that one wants to go. Moves `target` and gives the side; 0: he goes straight. 0x1406378F0
float Search::beside(Vec3& target, float kept_side) const {
  const float ahead = static_cast<float>(sixth());
  const Vec3 soon = plus(place, ahead, own.step), his_soon = plus(his, ahead, other.step);
  float chase = 0;   // he comes from behind the ball's holder, who is about to get past him
  bool chases = false;
  if (const float his_far = level(his_soon, target);
      std::fabs(turn(direction(soon, his_soon), direction(soon, target))) < 80.0f && 4.0f > his_far && level(soon, target) > his_far && side() * soon.x > side() * target.x)
    chases = true, chase = hill(his_far, 1.0f, 2.0f, 4.0f, 5.0f);

  const PitchMeasures& pitch = s.pitch;
  const bool goes_back = s.owned && std::fabs(turn(s.ball_way, attack_way())) < 70.0f;   // the ball goes away from the goal of the presser
  if (!chases) {
    if (other.gait == kStands || other.action == 16 || other.action == 10 || s.plays_next || own.work == kReceives) return 0.0f;
    if (!goes_back) {
      const bool before_goal = pitch.penalty_area_half_width > std::fabs(s.next_play.z);
      const float line = s.owned ? (before_goal ? pitch.penalty_mark_x : pitch.goal_area_x) : (before_goal ? pitch.penalty_area_x : pitch.goal_area_x);
      if (-line > side() * (s.owned ? his_soon.x : s.next_play.x)) return 0.0f;
    }
  }

  // The line along which the opponent goes, and a place on it that he will reach soon.
  const float to_him = direction(place, his), his_goes = on_his_way(7.0f, 10.0f) ? his_way() : other.way;
  const float his_step = length(other.expected);
  const auto frames = [&](float seconds) { return static_cast<float>(static_cast<uint32_t>(s.rate * seconds + 0.5f)); };
  Vec3 behind = his, along = his, lead = his;
  go(behind, wrapped_degrees(his_goes + 180.0f), kFar);
  if (s.owned) {
    const float from_ball = level(his, ball()), at_feet = ramp_down(from_ball, 0.7f, 1.5f);
    go(lead, wrapped_degrees(his_goes), (frames(0.3f) * at_feet + frames(0.4f)) * his_step);
  }
  go(along, wrapped_degrees(his_goes), kFar);
  if (const std::optional<Vec3> foot = foot_on(along, behind, place)) {
    const float off = level(place, *foot), share = s.owned ? ramp_up(off, 2.0f, 10.0f) : ramp_up(off, 0.0f, 2.0f);
    go(lead, wrapped_degrees(his_goes), frames(3.0f) * his_step * share);
  }
  const std::optional<Vec3> foot = foot_on(lead, behind, place);
  if (!foot) return 0.0f;
  const float off_line = level(place, *foot);

  const float apart = ramp_up(level(place, his), 0.5f, 3.0f), near_ball = hill(level(place, ball(sixth())), 1.0f, 3.0f, 5.0f, 6.0f), way = direction(place, target);
  const float share = std::max(ramp_down(std::fabs(turn(way, to_him)), 20.0f, 45.0f) * apart, apart * near_ball);
  if (share == 0.0f) return 0.0f;

  const float to_lead = direction(place, lead), side_of_him = kept_side != 0.0f ? kept_side : sign_of(turn(direction(place, behind), to_lead));
  const float his_kmh = ramp_up(speed(other), 10.0f, 25.0f);
  const float own_slow = ramp_down(kmh_from(math::table_sine(std::fabs(turn(way, own.way)) + 90.0f, 1.0f) * length(own.step), s.rate), 10.0f, 25.0f);
  const float forward = ramp_up(side() * s.next_play.x, -pitch.goal.line - 4.0f, 2.0f - pitch.penalty_area_x);
  float metres = (ramp_up(level(place, target), 2.0f, 5.0f) * own_slow * 3.0f + (ramp_up(off_line, 1.5f, 15.0f) * 5.0f + his_kmh)) * forward + 0.5f;
  if (chases) metres += chase * 0.8f;
  Vec3 moved = target;
  go(moved, wrapped_degrees(side_of_him * 90.0f + way), metres * share);

  if (side() * moved.x > side() * target.x + 1.0f && !goes_back) return 0.0f;
  if (sign_of(turn(to_him, to_lead)) != sign_of(turn(to_him, direction(place, moved)))) return 0.0f;
  if (goes_back || chases || (s.next_play.x == target.x && s.next_play.y == target.y && s.next_play.z == target.z)) {
    target = moved;
  } else {   // as far from the next play as that, but in the direction of the plain target
    const float far = level(s.next_play, moved), there = direction(s.next_play, target);
    target = s.next_play;
    go(target, wrapped_degrees(there), far);
  }
  if (std::fabs(target.x) > pitch.goal.line) target.x = (target.x >= 0.0f ? 1.0f : -1.0f) * pitch.goal.line;
  if (std::fabs(target.z) > pitch.half_width) target.z = (target.z >= 0.0f ? 1.0f : -1.0f) * pitch.half_width;
  return side_of_him;
}

// 0x140962440. Not ported: a player of whom the team data say that he presses this opponent (+47312).
Vec3 Search::target(PressMemory& memory) const {
  Vec3 out = where_ball_goes();
  if (s.just_touched) {
    if (memory.on) return memory.target;
    memory.target = place;
    go(memory.target, direction(place, out), 5.0f);
    return out;
  }
  memory.side = level(his, s.next_play) > level(place, s.next_play) + 0.5f ? 0.0f : beside(out, memory.side);
  return memory.target = out;
}

// He runs beside the opponent, who takes the ball back towards his own goal, to the same place. 0x140962AF0
bool Search::runs_along(const Vec3& target) const {
  if (!s.owned) return false;
  const float way = direction(place, target);
  if (std::fabs(turn(attack_way(), way)) >= 50.0f || std::fabs(turn(other.facing, own.facing)) >= 60.0f) return false;
  const Vec3 seen = math::turned(his - place, -way);
  if (!(seen.x > -1.5f && seen.x < 1.5f && seen.z > 0.0f && seen.z < level(place, target))) return false;
  return level_squared(ball(), target) <= 42.25f && std::fabs(turn(direction(place, his), direction(his, target))) <= 30.0f;
}

// Whether he may sprint at the opponent; a calm player does not when that one faces him from near.
bool Search::closes(const Vec3& target, float way, bool before) const {
  const float calm = ramp_down(static_cast<float>(s.aggression), 60.0f, 95.0f), soon = static_cast<float>(static_cast<uint32_t>(s.rate * 0.1f + 0.5f));
  const Vec3 his_soon = plus(his, soon, other.step);
  const float more = before ? 0.5f : 0.0f;
  return !(calm * 7.0f > more + level(plus(place, soon, own.step), his_soon) && calm * 1.5f + 1.0f > more + level(target, his_soon) && angle(other.facing, way) > (before ? 5.0f : 0.0f) + 130.0f);
}

int32_t Search::pace_for(const Vec3& target, float far, float way, int32_t action) const {
  const float own_goal = -side() * s.pitch.goal.line;
  if (s.pitch.goal.line - s.pitch.penalty_area_x > square(target.x - own_goal) + square(target.z)) return 4;   // metres against their square, as in the original
  if (80.0f > angle(math::direction_degrees(s.ball.velocity), way) || 50.0f > angle(other.facing, way)) return far > 1.5f ? 4 : (far > 1.0f) + 2;
  if (action == 3) return (far > 1.0f) + 2;
  // Close to the ball, and the other one is at it: he goes on as fast as he was told to before. 0x140962010
  if (at_the_ball(other.action) && own.work == kPress && level(place, ball()) < 2.0f) return own.pace;
  const float expected = std::sqrt(square(own.expected.x) + square(own.expected.z));
  if (kmh_from(expected, s.rate) > 14.0f && std::fabs(turn(way, own.way)) < 12.0f) return 4;
  const int32_t pace = (far > 3.5f) + 3;
  // Nobody has the ball, and the opponent stands between him and it.
  const float to_him = direction(place, his);
  if (!s.owned && std::fabs(turn(direction(place, s.looks_at), to_him)) < 30.0f && std::fabs(turn(to_him, direction(his, ball()))) < 25.0f) return 4;
  return pace;
}

// 0x1409636D0
void Search::decide(PressRun& run, bool closing) const {
  constexpr std::array<float, 5> kKmh{0.0f, 5.0f, 11.0f, 16.0f, 28.0f};
  const float far = level(place, run.target), way = direction(place, run.target);
  const bool with_ball = other.action >= 4 && other.action <= 7;
  if (angle(way, s.ball_way) > 30.0f && !(with_ball && 95.0f > angle(way, other.action_way)) && 60.0f > angle(own.facing, way) && s.constants.near > far) run.action = 3;

  const bool is_there = level_squared(place, run.target) < 2.25f;
  if (closing && far > 2.0f && (s.sprints || !s.constants.given)) {
    run.pace = 4;
  } else if (!closing || (!is_there && !s.constants.given)) {
    run.pace = (far > 1.0f) + 2;
  } else {
    run.pace = is_there ? std::max(2, own.pace) : pace_for(run.target, far, way, run.action);
    run.pace = std::min(run.pace, 0.8f > far ? 1 : 1.2f > far ? 2 : 1.5f > far ? 3 : 4);
    if (other.pace != 0 && 2.0f > level(place, his) && runs_along(run.target)) run.pace = std::min(run.pace, other.pace);
  }
  run.kmh = kKmh[static_cast<size_t>(run.pace)];
}

}  // namespace

PressConstants decode_press_constants(std::span<const uint8_t> section) {
  PressConstants c;
  if (section.size() < 44) return c;
  c.given = section[36] != 0;
  if (c.given) std::memcpy(&c.near, section.data() + 40, sizeof(float));
  return c;
}

PressRun press(const PressSituation& s, PressMemory& memory) {
  constexpr float kFarOff = 144.0f, kClose = 25.0f;
  if (!memory.on) memory = {};
  const Search search{s};
  PressRun run{.target = search.target(memory)};
  memory.on = true;
  memory.closes = search.closes(run.target, direction(s.own.place, run.target), memory.closes != 0);
  search.decide(run, memory.closes != 0);
  const float squared = level_squared(s.own.place, run.target);
  run.style = squared >= kFarOff ? 2 : squared > kClose ? 1 : 0;
  return run;
}

}  // namespace pes::match
