#include <algorithm>
#include <array>
#include <cmath>

#include "match/body_height.h"
#include "match/player_move_rules.h"
#include "match/save_choice.h"
#include "math/ramp.h"

namespace pes::match {
namespace {

using math::turn;
using math::wrapped_degrees;
using enum SaveFlag;

constexpr float sign(float v) { return 0.0f > v ? -1.0f : 1.0f; }
constexpr int32_t kLyingTurn = 1630, kLowDive = 1603, kRunOut = 1938;  // clips; what they show is not established

// Is his head left of where he faces? 0x1407517F0
bool head_left(const SaveSituation& s) { return turn(s.facing, direction(s.place, s.head_before)) < 0.0f; }
// Two metres to his left.
Vec3 left_of(const SaveSituation& s) {
  Vec3 at = s.place;
  go(at, wrapped_degrees(s.facing - 90.0f), 2.0f);
  return at;
}

// 0x1407518C0, also the rule of the catch when he is on his feet.
bool dives_to_left(const SaveSituation& s, const SaveChoice& c, const Vec3& ball) {
  bool left = ball.x < 0.0f;
  if (s.kind == SaveKind::deflects) {
    if (c.manner == 1 && c.wanted.reach == 0 && c.wanted.depth == 1 && c.wanted.height <= 1 && std::fabs(s.place.x) > s.half_length - 1.0f && std::fabs(s.place.z) > s.goal_half - 1.0f)
      left = std::fabs(left_of(s).x) <= s.half_length;
    if (c.wanted.reach != 0) return left;
    if (c.wanted.depth == 2) {
      const float x = left_of(s).x;
      left = std::fabs(x - s.place.x) < 1.0f ? turn(s.facing, s.body_facing) >= 0.0f : std::fabs(x) > std::fabs(s.place.x);
      if (c.clip == kLyingTurn) left = !left;
    }
  }
  if (c.wanted.reach != 0 || c.wanted.depth > 1) return left;
  return c.clip == kLowDive ? c.ball_turned.x > 0.0f : c.ball_turned.x <= 0.0f;
}

// 0x140772A50
bool runs_to_left(const SaveSituation& s, const SaveChoice& c, const Vec3& ball) {
  if (c.clip == kRunOut && std::fabs(left_of(s).x - s.place.x) < 1.0f) return std::fabs(turn_between(direction(s.place, s.ball.point(0).position), s.facing - 90.0f)) <= 90.0f;
  return ball.x < 0.0f;
}

// 0x140772400. At the post he parries away from the goal.
bool parries_to_left(const SaveSituation& s, const SaveChoice& c, const Vec3& ball) {
  bool left = ball.x < 0.0f;
  if (c.wanted.reach != 0) return left;
  if (c.manner == 5 && c.wanted.depth <= 1) {
    const float to = wrapped_sum(s.begins_facing, c.turn), one = std::fabs(turn(to, 0.0f)), other = std::fabs(turn(to, 180.0f));
    const bool right_half = s.begins.x >= 0.0f;
    if (one < 45.0f) left = !right_half;
    if (other < 45.0f) left = right_half;
  }
  if (c.wanted.depth != 2) return left;
  const float x = sign(s.place.x) * s.half_length, post = s.goal_half + 1.0f;
  const float one = direction(s.place, {x, 0.0f, -post}), other = direction(s.place, {x, 0.0f, post}), wide = std::fabs(turn_between(one, other));
  const float goal = turned_towards(one, other, wide * 0.5f), new_facing = c.turn + s.begins_facing, most = std::min(wide, 50.0f);
  float left_side = wrapped_degrees(new_facing - 90.0f), right_side = wrapped_degrees(new_facing + 90.0f);
  if (c.clip == kLyingTurn) std::swap(left_side, right_side);
  if (most > std::fabs(turn(left_side, goal))) return true;
  if (most > std::fabs(turn(right_side, goal))) return false;
  const bool away = std::fabs(turn_between(direction(s.place, s.ball.point(0).position), direction(s.place, c.target) - 90.0f)) > 90.0f;
  return away != (c.clip == kLyingTurn);
}

// 0x140771770
bool reacts_to_left(const SaveSituation& s, const SaveChoice& c, const Vec3& ball) {
  if (has(c.flags, from_ground)) return head_left(s);
  if (c.wanted.reach > 0) return c.ball_turned.x < 0.0f;
  if (c.wanted.reach < 0 || c.wanted.depth < 2) return c.from_flight < 0.0f;
  return std::fabs(ball.x) < 0.01f ? c.ball_from_start.x < 0.0f : ball.x < 0.0f;
}

}  // namespace

int32_t save_height(float height, float body) {
  const auto top = [&](int32_t part) { return kBodyHeights[static_cast<size_t>(part)] * body; };
  if (height > top(11) + body * 0.5f) return 12;
  int32_t part = 0;
  for (int32_t i = 0; i < 11; ++i) part += height > top(i) + 0.10868593f;
  return part;
}

int32_t save_reach(SaveKind kind, float aside, float body, bool slow_aside, bool late_block) {
  static constexpr std::array<std::array<float, 6>, 2> kReach{{{0.0f, 0.35f, 0.8f, 1.55f, 2.05f, 2.6f}, {0.0f, 0.45f, 0.9f, 1.55f, 2.35f, 3.4f}}};
  const auto& limits = kReach[slow_aside];
  const size_t most = kind == SaveKind::blocks || late_block ? 4 : 5;
  int32_t reach = 0;
  for (size_t i = 0; i < most; ++i) {
    const float share = i < 2 ? 0.85f : 0.5f;
    reach += aside > ((1.0f - share) * limits[i] + share * limits[i + 1]) * body;
  }
  return reach;
}

int32_t save_depth(SaveKind kind, float ahead, int32_t height, float kmh, float body, uint64_t flags) {
  switch (kind) {
    case SaveKind::punches: return ahead >= body * 1.5f;                      // 0x140772A00
    case SaveKind::deflects: return 0.0f > ahead ? height < 9 : 1;                // 0x140771F00
    case SaveKind::snaps_under: return 0.0f > ahead ? 0 : 1;                         // 0x1407747C0
    case SaveKind::scoops_out: return body * -0.5f >= ahead ? 0 : body * 0.5f < ahead ? 2 : 1;  // 0x140772370
    case SaveKind::blocks: return has(flags, close) ? 2 : ahead >= body * 0.5f;              // 0x140771700
    case SaveKind::catches: break;
  }
  if (has(flags, from_ground) && has(flags, turns_away) && !has(flags, close)) return 1;     // 0x140751560
  return 0.0f <= ahead ? (ahead >= body && kmh <= 55.0f && kind != SaveKind::catches ? 2 : 1) : 0;
}

void settle_class(const SaveSituation& s, const Vec3& ball, SaveClass& wanted, uint64_t& flags) {
  const auto is = [&](SaveKind kind) { return s.kind == kind; };
  if (has(flags, close)) {
    wanted.reach = 0, wanted.depth = is(SaveKind::deflects) && !s.late_block ? 1 : 2;
    wanted.height = std::min(wanted.height, 11);
    return;
  }
  const bool turns = has(flags, turns_first);
  float aside = std::fabs(ball.x);
  if (turns && is(SaveKind::blocks) && std::fabs(ball.z) > 1.0f) aside += std::fabs(ball.z) * 0.4f;
  wanted.reach = is(SaveKind::punches) ? 0 : save_reach(s.kind, aside, s.body, false, has(flags, late_block));
  wanted.depth = save_depth(s.kind, ball.z, wanted.height, kmh_from(level({}, s.ball.step(2, s.rate)), s.rate), s.body, flags);
  if (s.late_block && !s.late_free) {
    if (wanted.depth == 0 && wanted.height >= 11 && wanted.reach <= 1) wanted.reach = 0;
    if (ball.z > 2.0f) wanted.depth = 2;
  }
  if (is(SaveKind::catches) && wanted.depth == 0 &&
      (s.since_touch < static_cast<int32_t>(s.rate * 0.3f + 0.5f) || s.since_touch > static_cast<int32_t>(s.rate * 0.5f + 0.5f) || level(s.place, s.touch_place) > 15.0f))
    wanted.depth = 1;
  if (is(SaveKind::blocks) && wanted.reach == 3) wanted.reach = 4;
  if (is(SaveKind::scoops_out) && turns && wanted.reach == 0 && wanted.depth == 2) wanted.depth = 1;
  if (is(SaveKind::snaps_under) && wanted.depth == 0 && math::turned(s.step, -s.begins_facing).z >= 0.0f) wanted.depth = 1;
  if (has(flags, on_his_way) && !is(SaveKind::blocks) && wanted.reach > 0) flags |= bit(sidesteps);
  if (turns && wanted.depth == 0) wanted.depth = 1;
  wanted.height = std::min(wanted.height, 11);
}

bool save_to_left(const SaveSituation& s, const SaveChoice& c, const Vec3& ball) {
  switch (s.kind) {
    case SaveKind::punches: return runs_to_left(s, c, ball);
    case SaveKind::scoops_out: return parries_to_left(s, c, ball);
    case SaveKind::blocks: return reacts_to_left(s, c, ball);
    case SaveKind::catches:                                                    // 0x140771AB0
      if (has(c.flags, from_ground) && !has(c.flags, turns_away)) return head_left(s);
      if (has(c.flags, close)) return c.from_flight < 0.0f;
      [[fallthrough]];
    default: return dives_to_left(s, c, ball);
  }
}

int32_t save_manner(const SaveSituation& s, const SaveClass& w, float ball_kmh, uint64_t flags) {
  if (s.kind == SaveKind::scoops_out) return 5 + has(flags, from_ground);
  if (s.kind == SaveKind::snaps_under) return 2;
  const int32_t rate = static_cast<int32_t>(s.rate), chance = s.match_frames % 100, period = s.match_frames / 100;
  const bool unsure = chance > s.reflexes;
  const auto soon_after_touch = [&] {
    const float wait = math::ramp_up(static_cast<float>(s.reflexes), 40.0f, 99.0f) * 0.1f + s.constants.reacts_after;
    return s.since_touch + s.now < static_cast<int32_t>(s.rate * wait + 0.5f);
  };
  bool fails = unsure, awkward = false;
  if (w.reach >= 4) {
    fails = s.until <= 23 * rate / 60 || unsure;
  } else if (w.reach == 0) {
    if (w.height == 8 || w.height == 9) fails = s.until < 17 * rate / 60 || unsure;
    else if (w.height >= 10) fails = awkward = true;
  } else if (w.reach <= 2 && w.height <= 1) {
    awkward = true;
    if (w.reach == 1 && !soon_after_touch()) fails = true;
  }
  if (has(flags, out_of_run) && !has(flags, SaveFlag::late_block)) fails = false;
  if (has(flags, from_ground) && !has(flags, turns_away)) return 3;
  if (has(flags, opponent_near)) return w.reach > 2 ? 0 : 7;
  if (!has(flags, SaveFlag::late_block)) return w.reach <= 4 && w.depth <= 1 && !fails && (s.constants.slow_shot >= ball_kmh || soon_after_touch());
  if ((has(flags, no_time) && w.reach <= 3 && (w.height >= 2 || w.reach > 0)) || has(flags, at_his_feet)) return 4;
  if (w.reach >= 5) return awkward;  // the original has cases for a reach of 4 here, which it cannot come to
  if (w.reach == 0 && ((w.depth == 0 && w.height >= 9) || w.depth == 2)) return 0;
  if (period % 4 == 1) {
    if (!fails) return 1;
  } else if (period % 4 == 2) {
    if (w.reach == 2) return 0;
  } else if (!awkward) {
    return 0;
  }
  return w.reach == 0 && w.height <= 1 && period % 85 < s.reflexes ? 1 : 4;
}

}  // namespace pes::match
