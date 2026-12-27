#include "match/stagger_start.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "match/body_height.h"
#include "match/player_move_rules.h"
#include "math/ramp.h"

namespace pes::match {
namespace {

constexpr int32_t kSlide = 11, kSlideOnBall = 12, kTackling = 13, kJostling = 14, kDuelling = 72, kKeeperBlocking = 56;
bool slides(int32_t action) { return action == kSlide || action == kSlideOnBall; }
bool blocks(int32_t action) { return (action >= 56 && action <= 61) || action == 69; }
bool overhead_kick(int32_t clip) { return clip == 930 || clip == 931 || (clip >= 1217 && clip <= 1219); }

using Rows = std::pair<int32_t, int32_t>;  // for the one side and the other
int32_t of_side(const Rows& rows, int32_t side) { return side <= 0 ? rows.first : rows.second; }
int32_t pick(const std::array<int32_t, 3>& rows, int32_t draw) { return rows[static_cast<size_t>(draw % 3)]; }
template <size_t N>
const Rows& pick(const std::array<Rows, N>& rows, int32_t draw) { return rows[static_cast<size_t>(draw) % N]; }

float kmh(float a_frame, float rate) { return ((rate * 60.0f) * 60.0f) / 1000.0f * a_frame; }
float over_ground(const Vec3& v) { return std::sqrt(v.z * v.z + v.x * v.x); }
float flat(const Vec3& a, const Vec3& b) { return over_ground(a - b); }
float against(const Vec3& v) { return math::direction_degrees({v.x * -1.0f, v.y * -1.0f, v.z * -1.0f}); }
float apart(float a, float b) { return std::fabs(math::turn(a, b)); }
float signed_like(float sign, float v) { return sign < 0.0f ? -1.0f * v : v; }
Vec3 seen_from(const Collider& from, const Vec3& v) { return math::turned(v, math::wrapped_degrees(-1.0f * from.facing)); }

// Towards the way back of the other one, the more the faster he runs.
float drawn_along(float way, const Collider& other, float share) {
  const float back = math::wrapped_degrees(math::direction_degrees(other.run) + 180.0f);
  return turned_towards(way, back, apart(way, back) * share);
}

int32_t how_hit(const StaggerSituation& s, float side) {
  const Collider& other = s.other;
  int32_t how = 0;
  if (other.reaches) {
    if (slides(other.action)) how = 2;
    else if (other.action == kTackling) how = std::fabs(side) < 67.5f ? 1 : 0;
    else if (other.action == kJostling) how = s.other_marked ? 2 : 1;
    else how = s.other_touched == 7 ? 2 : 0;
  }
  if (other.head < 1.0f && one_of(other.action, {56, 58, 60, 61})) how = 3;
  return how;
}

// He falls over the other one as if hit on the body, although a leg was met.
bool counts_as_body(const StaggerSituation& s, const Blow& blow) {
  if (leg_of(s.met.own_part) == 2) return !s.has_other || !s.other_near_ground;
  if (!s.has_other) return false;
  const Collider& other = s.other;
  if ((other.action == kTackling || other.lunges) && other.phase >= 2 && other.phase <= 4) return true;
  const float pushed = (s.shift.x * s.shift.x + s.shift.y * s.shift.y) + s.shift.z * s.shift.z;
  if (s.met.pushed && pushed > 0.0025000002f && other.head > s.size * 180.0f / 100.0f * 0.5f) return true;
  return !slides(other.action) && !blocks(other.action) && apart(math::direction_degrees(s.own.run), math::direction_degrees(other.run)) > 146.25f &&
         apart(s.own.facing, other.facing) > 157.5f && blow.relative < 1.0f;
}

// Speed ahead, km/h, from which he counts as running.
float running_from(const StaggerSituation& s, const Blow& blow) {
  if (blow.by_ball) return 16.0f;
  const Collider& own = s.own;
  const int32_t before = own.action_before;
  if (before == 2 || before == 3 || before == 6 || (before == 4 && s.frames_moving > frames_of(6, s.rate))) {
    if (s.gait == 3) return 5.0f;
    return s.gait == 2 && own.frame > frames_of(20, s.rate) ? 3.0f : 11.0f;
  }
  if (before == 5) return 8.0f;
  if (before == 7) return !overhead_kick(own.clip) ? 8.0f : own.frame > s.clip_touch ? 3.0f : 11.0f;
  if (before == kDuelling && own.owns_ball) return 5.0f;
  return before == kTackling && own.phase == 2 ? 2.0f : 11.0f;
}

bool both_shins(const StaggerSituation& s, const Blow& blow) {
  if (blow.place != 0) return false;
  if (s.met.shin_3 && s.met.shin_6) return true;
  if (!s.has_other || blow.speed_class == 0) return false;
  return math::turn(s.own.facing, s.met.towards_other) < 0.0f ? s.met.shin_3 : s.met.shin_6;
}

// The nearest angle for which the animations are made.
float adjusted_side(const StaggerSituation& s, const Blow& blow, float side) {
  const Collider &own = s.own, &other = s.other;
  if (other.clip == 3286 || other.clip == 3291) return signed_like(side, 1.0f);
  const float size = std::fabs(side);
  if (own.action_before == 7 && overhead_kick(own.clip) && size < 22.5f) return signed_like(side, 22.5f);
  if (blow.place != 1) return side;
  const float other_way = math::direction_degrees(s.other_step), turn = apart(own.facing, other.facing);
  if (blow.speed_class != 0) {
    if (!(size > 22.5f) || !(size < 135.0f)) return side;
    const bool same_way = s.other_speed < 11.0f || apart(math::direction_degrees(s.last_step), other_way) < 22.5f;
    return same_way && turn < 22.5f ? signed_like(side, 157.5f) : side;
  }
  const bool chased = size > 78.75f && size < 157.5f && s.other_speed > 5.0f && turn < 22.5f && apart(own.facing, other_way) < 22.5f;
  return chased ? signed_like(side, 157.5f) : side;
}

float apart_soon(const StaggerSituation& s) {
  const Collider &own = s.own, &other = s.other;
  const float ahead = s.rate * 0.04f;
  const float x = (ahead * other.run.x + s.other_centre.x) - (ahead * own.run.x + s.centre.x), z = (ahead * other.run.z + s.other_centre.z) - (ahead * own.run.z + s.centre.z);
  return std::sqrt(z * z + x * x);
}

// Steps without what others pushed him now.
float speed_ahead(const StaggerSituation& s, const Vec3& step) { return kmh(seen_from(s.own, s.met.pushed ? step - s.shift : step).z, s.rate); }

Blow describe(const StaggerSituation& s, MatchRandom& random) {
  const Collider& own = s.own;
  Blow blow{.cause = s.cause, .height = s.met.place.y, .draw = random.below(10000)};
  if (leg_of(s.met.own_part) != 2 && s.has_other) blow.closing_speed = closing_speed(own, s.other, s.rate), blow.relative = apart_soon(s);
  blow.place = counts_as_body(s, blow) ? 1 : 0;
  blow.by_ball = !s.has_other && (blow.place == 1 || s.ball_kind == 4 || s.ball_kind == 1);
  blow.own_speed = speed_ahead(s, s.last_step);
  const float earlier = kmh(seen_from(own, s.earlier_step).z, s.rate), limit = running_from(s, blow);
  if (limit <= blow.own_speed || limit <= earlier) blow.speed_class = blow.own_speed >= 22.0f ? 2 : 1;
  return blow;
}

int32_t side_of(const StaggerSituation& s, const Blow& blow) {
  if (both_shins(s, blow)) return math::turn(s.own.facing, against(s.from)) >= 0.0f ? 1 : 0;
  return leg_of(s.met.own_part);
}

// The turn against the other one that goes with the stagger.
void turn_against(const StaggerSituation& s, StaggerStart& start) {
  const float speed = kmh(over_ground(s.other.run), s.rate);
  if (!(speed > 11.0f) || start.clip == 3255 || start.clip == 427) return;  // 427 is a row; the original compares it with the clip
  const float turn = math::turn(s.own.facing, s.other.facing), size = std::fabs(turn), there = math::turn(s.own.facing, direction(s.own.place, s.other.place));
  if (!(size < 112.5f) || (turn < 0.0f) == (there < 0.0f)) return;
  float most = start.blow.own_speed > 22.0f ? 22.5f : 45.0f;
  if (start.blow.how == 2) most *= 0.5f;
  const float wanted = size * 0.6f;
  start.turns = true, start.turns_to = turned_towards(s.own.facing, s.other.facing, wanted > most ? most : std::max(0.0f, wanted));
}

// Where the blow comes from, as a direction. Against a keeper who has reached the ball: from his head, but at right angles.
float absolute_way(const StaggerSituation& s) {
  const Collider &own = s.own, &other = s.other;
  if (s.has_other && other.keeper && other.action == kKeeperBlocking && other.touch != 0 && other.touch - 1 < other.frame && s.other_head.y > 0.5f) {
    const float there = math::turn(own.facing, direction(own.place, s.other_head));
    if (std::fabs(there) < 90.0f) return wrapped_sum(own.facing, signed_like(there, 90.0f));
  }
  return against(s.from);
}
float blow_way(const StaggerSituation& s) { return math::turn(s.own.facing, absolute_way(s)); }

int32_t landing(const anim::MotionInfo& info, int32_t clip, float rate) { return anim::match_frames(info.jumps.at(clip).to, 1.0f, rate); }

// Not longer than the clip has until it may be left.
float fade_of(const StaggerSituation& s, const anim::MotionInfo& info, int32_t clip) {
  const auto& cancels = info.cancels.of(clip);
  const int32_t ends = anim::match_frames(cancels.empty() ? info.ends.at(clip).blend_out : info.cancels.at(clip, 0).frame, 1.0f, s.rate);
  float slow = !s.falls ? s.slow_fade : s.slow_fade > 0.2f ? 0.2f : std::max(0.1f, s.slow_fade);
  if (s.low) slow += 0.2f;
  const float seconds = std::min(slow, static_cast<float>(ends) / s.rate);
  return seconds > 0.4f ? 0.4f : std::max(0.1f, seconds);
}

}  // namespace

bool may_be_upset(const Interrupted& now, bool falls, const anim::MotionInfo& info, float rate) {
  const int32_t action = now.action;
  if (action == 4) return !one_of(now.clip, {3056, 3082, 3091}) || now.frame < frames_of(6, rate);
  if (action >= 8 && action <= 10) return may_stagger_in_kick(*now.kick, now.clip, now.shields);
  if (slides(action)) {
    const auto cancels = info.cancels.of(now.clip);
    const int32_t from = cancels.empty() ? info.ends.at(now.clip).blend_out : (now.step == 4 ? cancels.front() : cancels.back()).frame;
    return now.frame >= anim::match_frames(from, 1.0f, rate);
  }
  if (action == kJostling) return !now.settled && !one_of(now.clip, {85, 98, 100}) && (now.pushed_depth > 0.46f || one_of(now.reaches_with, {2, 3, 5, 6}));
  if (action >= 56 && action <= 61 && action != 59) {
    if (now.held || now.head < (kBodyHeights[9] * now.size + kBodyHeights[8] * now.size) * 0.5f || (now.marked_100 && !now.marked_60)) return false;
    return now.frame >= now.free_from;
  }
  if (action == 15 || action == 17) return false;
  if (action == 16) return falls;
  return !((action >= 22 && action <= 24) || (action >= 26 && action <= 54) || action == 62 || action == 65 || (action >= 73 && action <= 76) || (action >= 79 && action <= 89));
}

int32_t stagger_row(const Blow& b, const StaggerSituation& s) {
  if (b.cause == 5 && b.speed_class != 0) return b.speed_class >= 2 ? 427 : 426;
  const auto kick_was = [&](uint32_t set) { return s.ball_kind < 32 && (set >> s.ball_kind & 1) != 0; };
  if (b.speed_class == 1 || b.speed_class == 2) {
    if (b.by_ball) {
      const float way = apart(s.own.facing, s.ball_way);
      if ((s.ball_kind == 9 || s.ball_kind == 10 || s.ball_near) && way > 45.0f) return 417;
      return s.ball_kind <= 8 && kick_was(0x193) && way > 90.0f && b.speed_class == 1 ? 418 : 419;
    }
    if (b.place == 1) return b.own_speed < 19.0f ? pick({402, 403, 404}, b.draw) : b.cause > 1 ? pick({411, 412, 413}, b.draw) : pick({408, 409, 410}, b.draw);
    if (b.place == 2 || b.place == 3) return 378;
    if (b.how < 1 && b.cause <= 1) return of_side(pick(std::array<Rows, 2>{{{386, 385}, {388, 387}}}, b.draw), b.side);
    if (b.speed_class != 1) return of_side(pick(std::array<Rows, 2>{{{394, 393}, {396, 395}}}, b.draw), b.side);
    if (b.cause > 1) return of_side(pick(std::array<Rows, 2>{{{384, 383}, {392, 391}}}, b.draw), b.side);
    return of_side(pick(std::array<Rows, 3>{{{386, 385}, {388, 387}, {390, 389}}}, b.draw), b.side);
  }
  if (b.by_ball) {
    const float way = apart(s.own.facing, s.ball_way), own_way = apart(s.own.facing, math::direction_degrees(s.last_step));
    if (((s.ball_kind >= 8 && s.ball_kind <= 10) || s.ball_near) && (way > 101.25f || (own_way < 67.5f && way > 45.0f))) return own_way < 67.5f && way < 135.0f ? 417 : 414;
    return s.ball_kind <= 7 && kick_was(0x93) && way > 90.0f ? 415 : 416;
  }
  switch (b.place) {
    case 1: return s.own.action_before == kDuelling || s.last_other_duels ? 401 : b.how >= 1 ? 400 : 399;
    case 2:
    case 3: return b.closing_speed > 2.0f ? 377 : 376;
    case 4: return 420;
    case 5: return of_side({422, 421}, b.side);
    default: return of_side(b.how >= 2 || b.cause > 1 ? Rows{382, 381} : Rows{380, 379}, b.side);
  }
}

int32_t fall_row(const Blow& b) {
  if (b.cause == 4) return b.speed_class == 2 ? 375 : 368;
  if (b.cause == 7) return b.speed_class == 2 ? 429 : 430;
  if (b.place == 4) return 423;
  if (b.place == 5) return of_side({425, 424}, b.side);
  if (b.speed_class == 1 || b.speed_class == 2) {
    if (b.place == 1) return b.speed_class == 1 ? pick({369, 370, 371}, b.draw) : pick({372, 373, 374}, b.draw);
    if (b.place == 2) return 328;
    if (b.place == 3) return 326;
    if (b.how == 3 && b.own_speed < 16.0f) return of_side({344, 343}, b.side);
    if (b.how == 3 || (b.how == 2 && b.height > 0.65211558f)) return of_side({364, 363}, b.side);
    if (b.own_speed < 13.5f) return of_side(pick(std::array<Rows, 4>{{{336, 335}, {338, 337}, {340, 339}, {342, 341}}}, b.draw), b.side);
    if (b.own_speed < 22.0f) return of_side(pick(std::array<Rows, 4>{{{344, 343}, {346, 345}, {348, 347}, {350, 349}}}, b.draw), b.side);
    return of_side(pick(std::array<Rows, 6>{{{352, 351}, {354, 353}, {356, 355}, {358, 357}, {360, 359}, {362, 361}}}, b.draw), b.side);
  }
  if (b.place == 1) return b.own_speed < 2.5f ? 365 : 366;
  if (b.place == 2) return 327;
  if (b.place == 3) return 325;
  const float fast = b.closing_speed <= 16.0f ? 0.0f : b.closing_speed >= 22.0f ? 1.0f : (b.closing_speed - 16.0f) / 6.0f;
  if (b.how >= 2 && b.relative <= fast * 0.1f + 0.6f) return of_side({334, 333}, b.side);
  return of_side(pick(std::array<Rows, 2>{{{330, 329}, {332, 331}}}, b.draw), b.side);
}

float stagger_side(const Blow& blow, const StaggerSituation& s) {
  const Collider &own = s.own, &other = s.other;
  const int32_t leg = leg_of(s.met.own_part);
  float way = absolute_way(s);
  if (leg == 2) {
    if (blow.place == 1 && s.has_other) {
      const Vec3 seen = seen_from(own, other.place - own.place);
      if (seen.z > 0.3f && seen.z < 1.0f && std::fabs(seen.x) < 0.45f) {
        const auto frames = static_cast<float>(frames_of(4, s.rate));
        way = direction(own.place, {frames * other.run.x + other.place.x, 0, frames * other.run.z + other.place.z});
      } else if (other.action == kTackling) {
        const float speed = kmh(over_ground(other.run), s.rate);
        way = drawn_along(way, other, speed <= 8.0f ? 0.0f : speed >= 16.0f ? 1.0f : (speed - 8.0f) * 0.125f);
      }
    }
  } else if ((blow.place == 0 || blow.place == 2) && s.has_other) {
    if (slides(other.action)) {
      const float speed = kmh(over_ground(other.run), s.rate);
      way = drawn_along(way, other, speed >= 11.0f ? 1.0f : speed / 11.0f);
    }
    if (s.cause == 3 && blow.speed_class == 0) {
      const Vec3& foot = leg == 0 ? s.foot_6 : s.foot_3;
      const float away = flat(own.place, foot);
      if ((away > 0.5f && foot.y > 0.4f) || (blow.place == 2 && away > 0.4f)) way = direction(foot, own.place);
    }
  }
  return math::turn(own.facing, way);
}

namespace {

float clip_speed(const StaggerSituation& s) {
  if (s.falls) return 1.0f;
  const float strong = math::ramp_up(static_cast<float>(s.recovery), 40.0f, 99.0f);
  return strong * strong * 0.15f + 0.95f;
}

StaggerStart start_from_table(const StaggerSituation& s, const anim::AnimationData& animation, const Blow& blow, float side) {
  StaggerStart start{.row = s.falls ? fall_row(blow) : stagger_row(blow, s), .side = side, .blow = blow};
  start.column = closest_column(animation.choices, start.row, side);
  const anim::Choice next = animation.choices.at(start.row, start.column);
  start.clip = next.clip, start.mirrored = next.mirrored;
  start.lands = landing(animation.info, start.clip, s.rate);
  start.fade = fade_of(s, animation.info, start.clip);
  return start;
}

StaggerStart begin_in_the_air(const StaggerSituation& s, const anim::AnimationData& animation) {
  const Collider& own = s.own;
  Blow blow{.place = 6, .cause = s.cause, .height = s.met.place.y, .own_speed = speed_ahead(s, s.earlier_step), .draw = s.match_frame};
  blow.speed_class = !(blow.own_speed >= 8.0f) ? 0 : blow.own_speed >= 22.0f ? 2 : 1;
  if (s.has_other) blow.closing_speed = closing_speed(own, s.other, s.rate), blow.relative = flat(own.place, s.other.place);
  float side = stagger_side(blow, s);
  const float least = s.has_other && std::fabs(side) < 45.0f ? 0.05f : 0.25f, above = s.head.y - (s.has_other ? s.other.head : 0.0f);  // his head above that of the other one
  blow.place = leg_of(s.met.own_part) == 2 ? 3 : 2;
  if (blow.speed_class != 0) {
    const auto ahead = [&](const Vec3& joint) { return seen_from(own, joint - own.place).z; };
    if (ahead(s.foot_6) < -0.1f && ahead(s.foot_3) < -0.1f && ahead(s.head) > 0.2f && s.falls) blow.place = 2, side = side > 0.0f ? 11.25f : -11.25f;
    else if (s.has_other && above > least && s.falls) blow.place = 2;
  } else if (s.has_other && above > least && above < 0.5f && (!s.falls || blow.relative < 0.5f)) {
    blow.place = own.jumps_from >= 0 && own.frame >= (own.jumps_from + 2 * own.lands) / 3 ? 3 : 2;
    if (blow.place == 2) side = stagger_side(blow, s);
  } else {
    blow.place = 3;
  }
  StaggerStart start = start_from_table(s, animation, blow, side);
  start.speed = clip_speed(s);
  if (s.falls) start.fade = 0.2f;
  return start;
}

StaggerStart begin_while_blocking(const StaggerSituation& s, const anim::AnimationData& animation) {
  const Blow blow{.speed_class = 3, .place = s.marked_60 ? 4 : 5, .cause = s.cause, .side = s.blocks_with_14 ? 1 : 0, .height = s.met.place.y, .draw = s.match_frame};
  return start_from_table(s, animation, blow, blow_way(s));
}

StaggerStart begin_on_the_ground(const StaggerSituation& s, const anim::AnimationData& animation, MatchRandom& random) {
  const anim::ClipChoices& choices = animation.choices;
  const Collider &own = s.own, &other = s.other;
  StaggerStart start{.blow = describe(s, random)};
  Blow& blow = start.blow;
  float side = 0;
  if (s.has_other) side = adjusted_side(s, blow, stagger_side(blow, s)), blow.how = how_hit(s, side);
  else side = math::turn(own.facing, wrapped_sum(s.ball_way, 180.0f));
  blow.side = side_of(s, blow);
  if (s.has_other) {
    if (s.cause == 1 && apart(own.facing, other.facing) > 112.5f) blow.cause = 2;
    if (blow.how == 2) {
      const Vec3 seen = seen_from(own, other.place - own.place);
      if (seen.z > -0.1f && seen.z < 1.25f && seen.x > -1.2f && seen.x < 1.2f) blow.height = 0.76080155f;
    }
  }
  start.side = side;
  int32_t& row = start.row = s.falls ? fall_row(blow) : stagger_row(blow, s);
  int32_t& column = start.column = closest_column(choices, row, side);
  const auto as_in_table = [&] { return choices.at(row, column).mirrored; };

  if (s.has_other && blow.cause == 7 && other.action == kTackling && other.phase == 1) {  // from the front or from behind: by the clip of the tackle
    if (other.clip == 3304) row = 430, start.mirrored = !s.other_swapped;
    else if (other.clip == 3943) row = 437, start.mirrored = s.other_swapped;
    else if (blow.own_speed < 16.0f) row = other.clip == 3948 && random.chance(70) ? 430 : 435, start.mirrored = !s.other_swapped;
    else row = blow.own_speed < 22.0f ? 433 : 434, start.mirrored = s.other_swapped;
  } else if (s.has_other && straight(column)) {
    if (blow.place != 0) {
      start.mirrored = side < 0.0f;
    } else if (slides(other.action)) {
      start.mirrored = as_in_table();
    } else {
      start.mirrored = blow.side == 0;
      const float across = math::turn(own.facing, math::direction_degrees(other.run));
      if (s.falls && std::fabs(across) > 45.0f && std::fabs(across) < 135.0f) start.mirrored = across > 0.0f;
    }
  } else if (row == 414) {
    start.mirrored = side > 0.0f;
  } else {
    if (row == 415 || row == 418) {
      if (s.ball_at_leg[0]) {
        if (!(std::fabs(side) < 22.5f)) side = signed_like(side, 22.5f);
      } else if (s.ball_at_leg[1]) {
        if (!(std::fabs(side) > 45.0f)) side = signed_like(side, 45.0f);
        if (!(std::fabs(side) < 90.0f)) side = signed_like(side, 90.0f);
      }
      column = closest_column(choices, row, side);
    }
    start.mirrored = as_in_table();
  }
  if (choices.at(row, column).clip < 0) column = closest_column(choices, row, 0.0f);
  start.clip = choices.at(row, column).clip;
  start.fade = fade_of(s, animation.info, start.clip);
  start.speed = clip_speed(s);
  start.lands = landing(animation.info, start.clip, s.rate);
  if (s.has_other) turn_against(s, start);
  return start;
}

}  // namespace

StaggerStart begin_stagger(const StaggerSituation& s, const anim::AnimationData& animation, MatchRandom& random) {
  if (blocks(s.own.action_before)) return begin_while_blocking(s, animation);
  const float standing = kBodyHeights[7] * s.size * 0.5f + kBodyHeights[8] * s.size * 0.5f;
  return s.head.y < standing ? begin_on_the_ground(s, animation, random) : begin_in_the_air(s, animation);
}

}  // namespace pes::match
