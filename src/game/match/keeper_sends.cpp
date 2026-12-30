#include "match/keeper_sends.h"

#include <cmath>
#include <cstring>

#include "match/action_groups.h"
#include "match/player_move_rules.h"
#include "math/ramp.h"

namespace pes::match {
namespace {

constexpr int32_t kPunts = 64, kThrows = 65, kThrowsIntoSpace = 66, kDrops = 79;   // tasks
constexpr int32_t kLowPunt = 1, kHighPunt = 3;                        // FromHands::style of a punt
constexpr float kRuns = 13.5f;                                        // km/h

struct Sends {
  explicit Sends(const HandsView& view) : v(view), b(v.board), he(b.players[static_cast<size_t>(v.player)]) {}
  const HandsView& v;
  const MatchBoard& b;
  const BoardPlayer& he;

  const Vec3& ball() const { return b.ball.point(0).position; }
  float attack() const { return v.attack_side > 0.0f ? 90.0f : 270.0f; }
  // Within 80 degrees of the way to the other goal.
  float forward(float way) const { return turned_towards(attack(), way, 80.0f); }
  // He runs, more or less to where he looks.
  bool runs() const { return kmh_from(math::length(he.expected), b.rate) >= kRuns && std::fabs(turn_between(direction(he.place, he.looks_at), math::direction_degrees(he.expected))) < 45.0f; }

  // Not yet: first he walks away from his line, or comes to a stop.
  HandOrder walks(int32_t pace) const {
    const Vec3 up{he.place.x - (he.place.x >= 0.0f ? 1.0f : -1.0f) * 5.0f, he.place.y, he.place.z};
    return {.target = pace == 0 ? he.place : up, .look_at = up, .pace = pace};
  }
  HandOrder sends(int32_t action, const AskedKick& asked, const Vec3& aim, int32_t style, uint8_t loft) const {
    HandOrder out;
    ReleaseOrder& r = out.release.emplace();
    r.style = style, r.kick.action = action, r.kick.aim_kind = asked.task;
    KickCommand& command = r.kick.command;
    command.as_aimed = v.told && (asked.flags & kKickManual) != 0, command.loft = loft;
    if (v.told) command.lift = asked.stick;
    if (v.told || action == kPunt) command.direction = asked.direction, command.power = asked.power;
    command.wish.note.aim = aim;
    r.kick.look_at = aim;
    return out;
  }
};

Vec3 beyond(Vec3 from, float way, float metres) {
  go_on(from, way, metres);
  return from;
}
// 0x140A544D0
Vec3 within(Vec3 place, const PitchMeasures& pitch, float metres) {
  const float line = pitch.goal.line - metres, half = pitch.half_width - metres;
  if (std::fabs(place.x) > line) place.x = std::copysign(line, place.x);
  if (std::fabs(place.z) > half) place.z = std::copysign(half, place.z);
  return place;
}

// Somebody of that side stands within so many metres and half as many degrees of a way. 0x140A4F160
bool stands_in_way(const MatchBoard& board, int32_t side, const Vec3& from, float way, float degrees, float metres) {
  for (int32_t p = 11 * side; p < 11 * side + 11; ++p) {
    const Vec3& at = board.players[static_cast<size_t>(p)].place;
    const float far = level_squared(at, from);
    if (far > 0.0f && far < metres * metres && angle(direction(from, at), way) <= degrees * 0.5f) return true;
  }
  return false;
}

HandOrder punt_order(const HandsView& view, const AskedKick& asked) {
  constexpr float kNearLine = 3.0f, kComputersPower = 0.6f;
  const Sends s(view);
  const bool his_own = asked.power > 0.0f, manual = (asked.flags & kKickManual) != 0, high = (asked.flags & kKickLifted) != 0;
  if (s.b.pitch.goal.line - std::fabs(s.he.place.x) < kNearLine) return s.walks(4);
  Vec3 aim = s.ball();
  if (his_own && manual) aim = beyond(aim, s.forward(asked.direction), asked.power * 50.0f + 10.0f);
  else {
    const float power = his_own ? asked.power : kComputersPower;
    aim = beyond(aim, his_own ? s.forward(asked.direction) : s.attack(), power * view.reach.punt_more + view.reach.punt_least), aim.y = 0.0f;
  }
  const float farthest = his_own && manual ? 60.0f : 50.0f;
  if (level_squared(aim, s.ball()) > farthest * farthest) aim = beyond(s.ball(), direction(s.ball(), aim), farthest);
  const int32_t style = his_own ? (high ? kHighPunt : view.low_punts ? kLowPunt : 0) : view.high_punts ? kHighPunt : 0;
  return s.sends(kPunt, asked, within(aim, s.b.pitch, 1.0f), style, high && view.told ? 3 : 2);
}

HandOrder throw_order(const HandsView& view, const AskedKick& asked) {
  const Sends s(view);
  const HandReach& r = view.reach;
  Vec3 aim = beyond(s.he.place, asked.direction, ((view.throws_far ? r.throw_most_far : r.throw_most) - r.throw_least) * asked.power + r.throw_least);
  aim.y = 0.0f;
  const float far = level_squared(s.he.place, aim);
  const bool runs = s.runs();
  const int32_t style = far <= 484.0f ? (runs ? 7 : far > 361.0f ? 4 : 3) : !runs ? 1 : far < 676.0f ? 6 : 5;
  return s.sends(kKeeperThrow, asked, aim, style, 0);
}

HandOrder space_throw_order(const HandsView& view, HandsAsked& kept) {
  constexpr float kOnLine = 60.0f, kFar = 16.0f, kOver = 18.0f, kOverNear = 5.0f;   // degrees; metres
  const Sends s(view);
  const AskedKick& asked = kept.kick;
  bool missing = false;
  if (kept.aimed == 0) {
    const int32_t own = side_of(view.player), style = s.he.action == kKeeperThrow ? view.throw_style : 0;
    kept.aim = inside_pitch(beyond(s.he.place, asked.direction, asked.power * 20.0f + 5.0f), s.ball(), s.b.pitch, 1.0f);
    const float metres = level(kept.aim, s.he.place), way = direction(s.he.place, kept.aim);
    const bool blocked = stands_in_way(s.b, 1 - own, s.he.place, way, kOnLine, metres) || stands_in_way(s.b, own, s.he.place, way, kOnLine, metres);
    kept.over = blocked && (style == 1 || style == 5 || style == 9 || metres >= kFar), missing = blocked && kept.over == 0;
    if (kept.over != 0) kept.aim = beyond(s.he.place, way, std::fmax(style == 9 ? kOverNear : kOver, metres));
    kept.aim.y = 0.0f, kept.aimed = true;
  }
  const float far = level_squared(s.he.place, kept.aim);
  const bool runs = s.runs();
  const int32_t style = kept.over != 0 ? (runs ? 1 : far < 196.0f ? 9 : 5) : far <= 400.0f ? (runs ? 7 : 3) : runs ? 5 : 1;
  HandOrder out = s.sends(kKeeperThrow, asked, kept.aim, style, 1);
  out.release->kick.command.wish.note.second = kept.aim, out.missing = missing;
  return out;
}

HandOrder drop_order(const HandsView& view) {
  constexpr float kSlow = 5.0f, kAhead = 45.0f, kBefore = 1.35f;   // km/h, degrees, metres
  const Sends s(view);
  const BoardPlayer& he = s.he;
  if (he.gait != kGaitStands && (he.kmh <= kSlow || std::fabs(turn_between(he.facing, math::direction_degrees(he.expected))) >= kAhead)) return s.walks(0);
  return s.sends(kDropsBall, {.task = kDrops}, beyond(he.place, he.facing, kBefore), 0, 2);
}

}  // namespace

HandReach decode_hand_reach(std::span<const uint8_t> gk, std::span<const uint8_t> goal_kick) {
  if (gk.size() < 128 || goal_kick.size() < 32) return {};
  const auto number = [](std::span<const uint8_t> section, size_t i) {
    float v;
    std::memcpy(&v, section.data() + 4 * i, sizeof v);
    return v;
  };
  return {.punt_least = number(goal_kick, 2), .punt_more = number(goal_kick, 3), .throw_least = number(gk, 11), .throw_most = number(gk, 10), .throw_most_far = number(gk, 8)};
}

int32_t task_from_hands(int32_t task) {
  switch (task) {
    case kTaskLongPass: case kTaskClearance: return kPunts;
    case kTaskShortPass: return kThrows;
    case kTaskThroughPass: return kThrowsIntoSpace;
    default: return task;
  }
}

HandOrder send_from_hands(const HandsView& v, HandsAsked& asked) {
  switch (asked.kick.task) {
    case kPunts: return punt_order(v, asked.kick);
    case kThrows: return throw_order(v, asked.kick);
    case kThrowsIntoSpace: return space_throw_order(v, asked);
    default: return drop_order(v);
  }
}

}  // namespace pes::match
