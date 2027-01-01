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
  bool for_somebody() const { return v.to.player != kNoPlayer; }
  const BoardPlayer& his() const { return b.players[static_cast<size_t>(v.to.player)]; }
  // Where he means to stop, and a third of a second further the way he goes. 0x1405C6760
  Vec3 to_his_feet() const {
    Vec3 at = his().place + v.to.stops;
    if (!gait_stands(his().gait)) go_on(at, math::direction_degrees(his().expected), level(his().expected, {}) * 20.0f);
    return at;
  }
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
    command.wish.note.aim = aim, command.wish.receiver = v.to.player;
    r.kick.look_at = aim;
    return out;
  }
};

Vec3 beyond(Vec3 from, float way, float metres) {
  go_on(from, way, metres);
  return from;
}

// The nearest of that side within so many metres and half as many degrees of a way. 0x140A4F160
int32_t nearest_in_way(const MatchBoard& board, int32_t side, const Vec3& from, float way, float degrees, float metres) {
  int32_t nearest = kNoPlayer;
  float least = metres * metres;
  for (int32_t p = 11 * side; p < 11 * side + 11; ++p) {
    const Vec3& at = board.players[static_cast<size_t>(p)].place;
    const float far = level_squared(at, from);
    if (far > 0.0f && far < least && angle(direction(from, at), way) <= degrees * 0.5f) nearest = p, least = far;
  }
  return nearest;
}

// Somebody else than who is to get it stands in the way.
bool is_blocked(const Sends& s, float way, float metres, float degrees, float degrees_of_own) {
  const int32_t own = side_of(s.v.player);
  int32_t who = nearest_in_way(s.b, 1 - own, s.he.place, way, degrees, metres);
  if (who == kNoPlayer) who = nearest_in_way(s.b, own, s.he.place, way, degrees_of_own, metres);
  return who != kNoPlayer && who != s.v.to.player;
}

// Over them, and then farther. Not over a short way: there the original looks for a free spot, and what the answer says. 0x1409CEFE0
bool aims_over(const Sends& s, Vec3& aim) {
  constexpr float kFar = 16.0f, kOver = 18.0f, kOverNear = 5.0f;   // metres
  const int32_t style = s.he.action == kKeeperThrow ? s.v.throw_style : 0;
  const float metres = level(aim, s.he.place);
  if (style != 1 && style != 5 && style != 9 && metres < kFar) return false;
  aim = beyond(s.he.place, direction(s.he.place, aim), std::fmax(style == 9 ? kOverNear : kOver, metres));
  return true;
}

// One of the others is close and comes at him, or goes to where the ball is to go.
bool is_pressed(const Sends& s, const Vec3& aim) {
  for (int32_t p = 11 * (1 - side_of(s.v.player)), last = p + 11; p < last; ++p) {
    const BoardPlayer& other = s.b.players[static_cast<size_t>(p)];
    if (level_squared(other.place, s.he.place) > 25.0f) continue;
    const float way = direction(other.place, other.aim);
    if (angle(way, direction(other.place, s.he.place)) < 60.0f || (angle(way, direction(other.place, aim)) < 60.0f && level_squared(other.place, aim) < 100.0f)) return true;
  }
  return false;
}

HandOrder punt_order(const HandsView& view, HandsAsked& kept) {
  constexpr float kNearLine = 3.0f, kComputersPower = 0.6f;
  const Sends s(view);
  const AskedKick& asked = kept.kick;
  const bool first = kept.aimed == 0 && s.he.action != kPunt;
  kept.aimed = true;
  const bool his_own = asked.power > 0.0f, manual = (asked.flags & kKickManual) != 0, high = (asked.flags & kKickLifted) != 0;
  if (s.b.pitch.goal.line - std::fabs(s.he.place.x) < kNearLine) return s.walks(4);
  Vec3 aim = s.ball();
  const bool ahead = s.for_somebody() && view.to.runs;
  if (ahead) aim = beyond(s.his().place, turned_towards(s.attack(), direction(s.his().place, s.his().aim), 30.0f), 15.0f);
  else if (his_own && manual) aim = beyond(aim, s.forward(asked.direction), asked.power * 50.0f + 10.0f);
  else if (s.for_somebody()) {   // 0x1409784D0
    const float most = view.reach.punt_more + view.reach.punt_least;
    aim = level(s.his().place, aim) >= most ? beyond(aim, direction(aim, s.his().place), most) : s.his().place, aim.y = 0.0f;
  } else {
    const float power = his_own ? asked.power : kComputersPower;
    aim = beyond(aim, his_own ? s.forward(asked.direction) : s.attack(), power * view.reach.punt_more + view.reach.punt_least), aim.y = 0.0f;
  }
  const float farthest = his_own && manual ? 60.0f : 50.0f;
  if ((s.for_somebody() ? first && !ahead : true) && level_squared(aim, s.ball()) > farthest * farthest) aim = beyond(s.ball(), direction(s.ball(), aim), farthest);
  const int32_t style = his_own ? (high ? kHighPunt : view.low_punts ? kLowPunt : 0) : view.low ? kLowPunt : view.high || view.high_punts ? kHighPunt : 0;
  return s.sends(kPunt, asked, within(aim, s.b.pitch, 1.0f), style, high && view.told ? 3 : 2);
}

HandOrder throw_order(const HandsView& view, const AskedKick& asked) {
  const Sends s(view);
  const HandReach& r = view.reach;
  Vec3 aim;
  bool over = false, missing = false;
  if (s.for_somebody()) {   // 0x1409CF430
    aim = s.to_his_feet();
    const float metres = level(s.his().place, s.he.place);
    over = metres > 5.0f && is_pressed(s, aim);
    if (over || is_blocked(s, direction(s.he.place, aim), metres, 55.0f, 50.0f)) missing = !aims_over(s, aim), over |= !missing;
  } else {
    aim = beyond(s.he.place, asked.direction, ((view.throws_far ? r.throw_most_far : r.throw_most) - r.throw_least) * asked.power + r.throw_least);
  }
  aim.y = 0.0f;
  const float far = level_squared(s.he.place, aim);
  const bool runs = s.runs();
  const int32_t style = over ? ((far >= 196.0f || runs) && far >= 100.0f ? (runs ? 5 : 1) : 9) : far <= 484.0f ? (runs ? 7 : far > 361.0f ? 4 : 3) : !runs ? 1 : far < 676.0f ? 6 : 5;
  HandOrder out = s.sends(kKeeperThrow, asked, aim, style, 0);
  out.missing = missing;
  return out;
}

HandOrder space_throw_order(const HandsView& view, HandsAsked& kept) {
  constexpr float kOnLine = 60.0f;   // degrees
  const Sends s(view);
  const AskedKick& asked = kept.kick;
  bool missing = s.for_somebody();   // also who gets it there: in the later frames the original chooses him anew (0x1405CB250)
  if (kept.aimed == 0) {
    const Vec3& from = s.he.place;
    float metres = 0;
    if (!s.for_somebody()) {
      kept.aim = inside_pitch(beyond(from, asked.direction, asked.power * 20.0f + 5.0f), s.ball(), s.b.pitch, 1.0f), metres = level(kept.aim, from);
    } else {   // 0x1409D0A20
      const Vec3& his = s.his().place;
      metres = level(his, from);
      if (std::fabs(from.x) >= s.b.pitch.goal_area_x && std::fabs(his.x) >= std::fabs(from.x))   // beside the goal: not across its mouth
        kept.aim = {from.x - (from.x >= 0.0f ? 2.0f : -2.0f), his.y, his.z + s.b.rate * s.his().expected.z * 1.5f};
      else kept.aim = s.to_his_feet();
    }
    const bool blocked = is_blocked(s, direction(from, kept.aim), metres, kOnLine, kOnLine);
    kept.over = blocked && aims_over(s, kept.aim), missing |= blocked && kept.over == 0;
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
  return {.punt_least = number(goal_kick, 2), .punt_more = number(goal_kick, 3), .throw_least = number(gk, 11), .throw_most = number(gk, 10), .throw_most_far = number(gk, 8),
          .far_throw_least = number(gk, 9), .far_throw_room = number(gk, 3), .low_punt_least = number(gk, 7), .low_punt_most = number(gk, 6), .low_punt_room = number(gk, 5)};
}

bool is_run(int32_t task) { return (task >= 29 && task <= 33) || task == 36 || task == 37 || task == 39 || task == 44; }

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
    case kPunts: return punt_order(v, asked);
    case kThrows: return throw_order(v, asked.kick);
    case kThrowsIntoSpace: return space_throw_order(v, asked);
    default: return drop_order(v);
  }
}

}  // namespace pes::match
