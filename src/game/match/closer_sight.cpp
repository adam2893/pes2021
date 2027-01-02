#include "match/closer_sight.h"

#include <cmath>

#include "match/action_groups.h"
#include "match/match_board.h"
#include "match/pitch_lines.h"
#include "match/player_move_rules.h"
#include "math/ramp.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
using math::ramp_up;

namespace {
constexpr size_t i(int32_t n) { return static_cast<size_t>(n); }
constexpr bool is_kick(int32_t touch) { return (touch >= 1 && touch <= 3) || touch == 16; }

// A user who steers him himself finds his way alone, and so does one whose whole team a user leads with little help; near the own last line and the own goal there is no time for a bend.
bool may_bend(const CloserSight& c, int man) {
  constexpr int32_t kPressesHard = 5;   // MarkMan::presses; its meaning is open
  const ShapeSight& t = c.team();
  const int32_t me = t.player(man);
  if ((t.men[i(man)].steered && !c.defenders->men[i(me)].waits) || c.helped(2) || c.marks().men[i(man)].presses == kPressesHard) return false;
  const float x = c.around().place(me).x;
  return !(std::fabs(t.own_lines().back - x) < 10.0f) && !(15.0f - t.pitch.penalty_area_x > t.up * x);
}
// Who has the ball, or the first of the others at it, or who has just kicked it.
int32_t dangerous_one(const CloserSight& c) {
  const ShapeSight& t = c.team();
  if (is_player(t.holder)) return t.holder;
  if (is_player(t.other_nearest)) return t.other_nearest;
  return is_kick(c.around().touch_kind) && is_player(c.last_toucher) && c.last_toucher / kShapeMen != t.side ? c.last_toucher : kNobodyInShape;
}
bool is_bend(const Vec3& from, const Vec3& corner, const Vec3& to) { return from.x != corner.x && from.z != corner.z && corner.x != to.x && corner.z != to.z; }
}  // namespace

int32_t whom_to_close(const CloserSight& c) {
  const ShapeSight& t = c.team();
  if (is_player(t.holder)) return t.holder;
  const MarkSight& marks = c.marks();
  for (const int32_t he : c.nearest_others) {
    if (!is_player(he)) continue;
    const MarkPlayer& does = marks.players[i(he)];
    const int32_t action = c.around().walker(he).action;
    if (does.touch != 0 && does.played < does.touch && (kicks_in_play(action) || action == 7 || runs_with_ball(action))) return he;
  }
  if (const int32_t next = c.defenders->gets_ball; is_player(next)) {
    if (next / kShapeMen != t.side) return next;
  } else if (is_kick(c.around().touch_kind) && is_player(marks.kick_for)) {
    return marks.kick_for;
  }
  return t.nearest_to_ball;   // of his own team: a fault of the original, that leaves him alone with the ball
}

PressSituation closing_situation(const CloserSight& c, int man, int32_t other) {
  const DefenderSight& d = *c.defenders;
  const MarkSight& marks = c.marks();
  const WalkSight& w = c.around();
  const ShapeSight& t = c.team();
  const int32_t me = t.player(man);
  const auto body = [&](int32_t p) {
    const MarkPlayer& does = marks.players[i(p)];
    const Walker& walker = w.walker(p);
    const PitchPlayer& he = w.on_pitch(p);
    PressBody b;
    b.action = walker.action, b.frame = does.played, b.touch = does.touch, b.gait = he.gait, b.work = walker.work, b.facing = he.facing, b.way = w.moves_to(p);
    b.place = he.position, b.step = he.velocity, b.expected = w.expected(p), b.action_way = does.wants_to, b.pace = c.players[i(p)].way_pace;
    return b;
  };
  const Walker& now = w.walker(me);
  return {.ball = *c.path, .pitch = t.pitch, .constants = *c.pressing, .own = body(me), .other = body(other), .from_ball = w.kept->metres(me), .other_to_ball = w.kept->to_ball(other),
          .owned = is_player(t.holder), .ball_way = c.ball_way, .next_play = t.ball, .plays_next = d.gets_ball == me, .meets_ball = d.men[i(me)].meets_ball,
          .just_touched = marks.frame <= marks.touch_frame, .to_goal = w.kept->goal(t.up).ball_way,
          .bends_to = c.players[i(me)].bends ? std::optional(next_on_way(now)) : std::nullopt, .way_end = now.way.count != 0 ? now.way.point[i(now.way.count - 1)] : now.way_end,
          .to_ball = w.kept->to_ball(me), .with_opponent = d.men[i(me)].with_opponent, .side = t.up > 0.0f ? 1 : -1, .aggression = static_cast<uint8_t>(c.players[i(me)].aggression), .steered = t.men[i(man)].steered, .rate = t.rate};
}

bool is_tired(const CloserSight& c, int man) {
  const ShapeSight& t = c.team();
  const float percent = static_cast<float>(t.men[i(man)].condition);
  return percent < 60.0f && level_squared(c.around().place(t.player(man)), t.ball) > square(ramp_up(percent, 20.0f, 60.0f) * 45.0f + 5.0f);
}
Vec3 next_on_way(const Walker& he) { return he.way.count != 0 ? he.way.point[i(he.next)] : he.way_end; }

Vec3 along_way(const Walker& he, const Vec3& from, int32_t frames, float metres, float rate) {
  if (!(((rate * 60.0f) * 60.0f) / 1000.0f * metres > 1.0f) || he.way.count < 2) return from;
  Vec3 place = from;
  for (int32_t n = he.next; n < he.way.count; ++n) {
    const Vec3& point = he.way.point[i(n)];
    const auto there = static_cast<int32_t>(level(place, point) / metres);
    if (frames > there) {
      place = point, frames -= there;
    } else {
      go_on(place, direction(place, point), static_cast<float>(frames) * metres);
      frames = 0;
    }
  }
  return frames > 0 ? he.way.point[i(he.way.count - 1)] : place;
}

std::optional<Vec3> corner_for_presser(const CloserSight& c, int man, const Vec3& target) {
  const WalkSight& w = c.around();
  const ShapeSight& t = c.team();
  const Vec3& own = w.place(t.player(man));
  const int32_t whom = is_player(c.shuts_out[i(man)]) ? c.shuts_out[i(man)] : t.men[i(man)].follows;
  if (!is_player(whom) || !may_bend(c, man) || (own.x == target.x && own.z == target.z)) return {};
  const int32_t with_ball = dangerous_one(c);
  if (!is_player(with_ball) || with_ball == whom) return {};
  const Vec3 his = plus(w.place(whom), static_cast<float>(w.frames(0.1f)), w.on_pitch(whom).velocity);
  const Vec3 from = plus(w.place(with_ball), static_cast<float>(w.frames(0.35f)), w.on_pitch(with_ball).velocity);
  std::optional<Vec3> foot = foot_on(from, his, own);   // on the way of a pass to him
  if (!foot) foot = foot_on(w.place(with_ball), his, own);
  if (!foot || (foot->x == own.x && foot->y == own.y && foot->z == own.z) || foot->x == target.x || foot->z == target.z) return {};
  const float far = level(own, *foot), to_him = math::wrapped_degrees(w.pitch->bearing[i(with_ball)][i(whom)]), along = level(from, *foot), least = level(from, his) * 0.2f;
  if (along > least) {
    go(*foot, to_him, ramp_up(far, 5.0f, 10.0f) * 6.0f);
  } else if (const float wanted = ramp_up(far, 0.0f, 3.0f) * least; wanted > along) {
    go(*foot, to_him, wanted - along);
  }
  const Vec3 corner{(foot->x * 5.0f + target.x) / 6.0f, 0.0f, (foot->z * 5.0f + target.z) / 6.0f};
  return is_bend(own, corner, target) ? std::optional(corner) : std::nullopt;
}

std::optional<Vec3> corner_to_meet(const CloserSight& c, int man, const Vec3& target) {
  const WalkSight& w = c.around();
  const ShapeSight& t = c.team();
  const Vec3& own = w.place(t.player(man));
  if (!may_bend(c, man) || t.since_kick_off < 3 * static_cast<uint32_t>(t.rate)) return {};
  if (std::fabs(target.x - own.x) / std::fabs(target.z - own.z) < 0.6666666f || (own.x == target.x && own.z == target.z)) return {};
  const int32_t with_ball = dangerous_one(c);
  if (!is_player(with_ball)) return {};
  const Vec3& his = w.place(with_ball);
  const float way = direction(his, target);
  Vec3 end = his;
  go(end, way, 50.0f);
  std::optional<Vec3> foot = foot_on(his, end, own);
  if (!foot) return {};
  go(*foot, way, 3.0f);
  if ((foot->x == own.x && foot->y == own.y && foot->z == own.z) || foot->x == target.x || foot->z == target.z || level(own, *foot) < 4.0f) return {};
  const Vec3 corner{(foot->x * 3.0f + own.x) * 0.25f, 0.0f, (foot->z * 3.0f + own.z) * 0.25f};
  return is_bend(own, corner, target) ? std::optional(corner) : std::nullopt;
}

Vec3 looks_without_ball(const CloserSight& c, int man) {
  constexpr int32_t kCorner = 4, kOutOfHands = 65;   // a restart; a kind of action
  const DefenderSight& d = *c.defenders;
  const WalkSight& w = c.around();
  const ShapeSight& t = c.team();
  const int32_t me = t.player(man);
  const Vec3 &own = w.place(me), now = c.path->point(0).position;
  const auto minds_next_play = [&] {
    if (t.nearest_to_ball == me || w.run_frames < w.frames(0.21f)) return false;
    const bool from_corner = w.touch_kind == 3 && d.touch_restart == kCorner, held = is_player(t.holder);
    if (!from_corner && !held && in_lane(own, now, math::direction_degrees(t.ball_velocity), 6.0f, 50.0f) && level(now, own) + 8.0f > level(now, t.ball)) return false;
    return !(held && w.walker(t.holder).action == kOutOfHands) && !(t.in_hands && !t.has_ball);
  };
  const Walker& he = w.walker(me);
  const Vec3& end = he.way.count != 0 ? he.way.point[i(he.way.count - 1)] : he.way_end;
  const bool minds = t.part == 1 ? minds_next_play() : t.part != 3 && t.in_hands && t.up * end.x > t.up * own.x + 4.0f;
  return minds ? t.ball : c.path->point(1).position;
}

}  // namespace pes::match
