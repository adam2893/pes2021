#include "match/kick_bend.h"

#include <cmath>
#include <optional>

#include "match/passing_lanes.h"
#include "match/pitch_math.h"
#include "math/ramp.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
namespace {
using math::ramp_up;

// The original has one number for the side on which the ball goes round and for the bend: out to the right (Side::Right, the larger directions) and back
// is a bend to the left (Bend::Left).
Side side_of_way(float turn) { return turn < 0.0f ? Side::Left : Side::Right; }
Side other(Side side) { return side == Side::Right ? Side::Left : Side::Right; }
bool within(float v, float least, float most) { return least <= v && v <= most; }

struct Rules {
  const KickView& view;
  const PlayerMovement& p;
  const BendQuestion& kick;
  const MoveSituation& s = view.around;
  const PitchView& pitch = *view.pitch;
  const PitchMeasures& m = s.match.pitch;
  const float rate = s.match.rate;
  const Vec3& aim = kick.aim;
  const Vec3 ball = s.ball.point(0).position, next_ball = s.ball.point(1).position;
  const size_t own = static_cast<size_t>(team_of(s.player)), others = 1 - own;
  const PitchTeam& team = pitch.teams[own];
  const PitchPlayer& he = pitch.players[static_cast<size_t>(s.player)];
  const float side = static_cast<float>(team.side), attack = team.attack_direction;
  const float way = direction(ball, aim), squared = level_squared(ball, aim);

  const PitchPlayer& receiver() const { return pitch.players[static_cast<size_t>(kick.receiver)]; }
  bool is(KickWish a, KickWish b) const { return kick.wish == a || kick.wish == b; }
  // The side of the way that lies towards the goal he attacks, and the one away from it.
  Side ahead() const { return (aim.z <= ball.z ? team.side <= 0 : team.side > 0) ? Side::Left : Side::Right; }
  int32_t in_the_way(Side at, float widest) const { return opponent_near_way(pitch, s.player, aim, widest, s.ball, rate, at); }
  float beside(int32_t player) const {
    return math::turn(math::wrapped_degrees(way), math::wrapped_degrees(pitch.bearing[static_cast<size_t>(s.player)][static_cast<size_t>(player)]));
  }
  bool stands_at(int32_t player, Side at) const { return side_of_way(beside(player)) == at; }

  // A lofted ball with backspin goes straight.
  bool with_backspin() const {
    if (!in(static_cast<int>(kick.wish), 4, 6) || kick.cross) return false;
    const float metres = level(p.position, aim);
    if (!(metres > 18.0f) || !(s.kmh < 22.0f) || !view.abilities.has(Skill::WeightedPass)) return false;
    const float to_aim = direction(p.position, aim), before = ramp_up(metres, 18.0f, 30.0f) * 5.0f + 3.0f;
    if (s.attack_side * (aim.x - pitch.teams[others].lines.back) > before * -1.0f) return true;
    return (std::fabs(math::turn(to_aim, 0.0f)) < 45.0f || std::fabs(math::turn(to_aim, 180.0f)) < 45.0f) && std::fabs(aim.z) > m.half_width * 0.5f;
  }

  // A diagonal ball that turns into the run of the receiver behind the defence. 0x1406DC770
  bool into_the_run() const {
    const bool high = kick.wish == KickWish::through_air;
    if (!is(KickWish::through_pass, KickWish::through_air) || !within(squared, square(high ? 25.0f : 22.0f), square(high ? 55.0f : 45.0f))) return false;
    if (!within(std::fabs(math::turn(way, attack)), 20.0f, 70.0f)) return false;
    const Vec3& to = receiver().position;
    if (side * ball.x > side * to.x || std::fabs(math::turn(attack, direction(to, aim))) > 38.0f) return false;
    if (std::fabs(math::turn(he.facing, aim.z <= ball.z ? 180.0f : 0.0f)) > 55.0f || std::fabs(math::turn(way, he.facing)) < 35.0f) return false;
    if (high) return !view.abilities.has(Skill::WeightedPass);

    if (const int32_t near = in_the_way(ahead(), 10.0f); on_pitch(near)) return !stands_at(near, ahead());
    const float far = square(std::sqrt(squared) + 15.0f);
    for (int32_t q = static_cast<int32_t>(others) * kPlayersOfTeam, last = q + kPlayersOfTeam; q < last; ++q) {
      if (!pitch.players[static_cast<size_t>(q)].takes_part || !within(s.kept.squared[static_cast<size_t>(q)], 64.0f, far)) continue;
      if (stands_at(q, ahead()) && beside(q) <= 25.0f) return false;
    }
    return true;
  }

  // Straight ahead past somebody who stands near the way. 0x1406DAB80
  std::optional<Side> past_a_man() const {
    if (!is(KickWish::through_pass, KickWish::through_air) || std::fabs(math::turn(he.facing, attack)) > 45.0f) return {};
    const Vec3& to = receiver().position;
    if (std::fabs(math::turn(attack, direction(to, aim))) > 40.0f || !within(squared, 484.0f, 1225.0f)) return {};
    if (!(side * aim.x > (side * 12.0f + ball.x) * side) || std::fabs(math::turn(attack, way)) > 52.0f) return {};
    float turn;
    if (kick.wish == KickWish::through_air) {
      turn = math::turn(way, direction(ball, to));
    } else {
      const int32_t near = in_the_way(Side::Any, 17.0f);
      if (!on_pitch(near)) return {};
      turn = beside(near);
    }
    const Side round = turn >= 0.0f ? Side::Left : Side::Right;
    if (on_pitch(in_the_way(round, 17.0f)) || leaves_pitch(round, 8.0f, true)) return {};
    return round;
  }

  // Along a touch-line the ball must not turn off the pitch.
  bool leaves_pitch(Side round, float margin, bool both) const {
    if (!(std::fabs(ball.z) > m.half_width - margin) || (both && !(std::fabs(aim.z) > m.half_width - margin))) return false;
    return round == (side * ball.z > 0.0f ? Side::Left : Side::Right);
  }

  // How many opponents of the receiver stand near him within an angle, seen from him. 0x140A4E720
  bool guarded(float to, float width, float metres) const {
    const Vec3& from = receiver().position;
    for (int32_t q = static_cast<int32_t>(others) * kPlayersOfTeam, last = q + kPlayersOfTeam; q < last; ++q) {
      const Vec3& there = pitch.players[static_cast<size_t>(q)].position;
      const float far = level_squared(from, there);
      if (far > 0.0f && far < square(metres) && std::fabs(math::turn(direction(from, there), to)) <= width * 0.5f) return true;
    }
    return false;
  }

  // Across the pitch, behind the last men. 0x1406DD0B0
  bool behind_the_line() const {
    if (kick.wish != KickWish::through_pass || std::fabs(ball.z - aim.z) < 10.0f || !within(squared, 484.0f, 1225.0f)) return false;
    if (!within(std::fabs(math::turn(way, attack)), 55.0f, 90.0f) || !(side * aim.x > (side * 4.0f + ball.x) * side)) return false;
    if (!(side * aim.x > (side * 0.0f + pitch.teams[others].lines.offside) * side)) return false;
    const float depth = side * aim.x;
    if (m.penalty_area_x - 10.0f > depth) return false;
    if (depth > m.penalty_mark_x) return true;
    const float back = ball.z > receiver().position.z ? 0.0f : 180.0f;
    if (!guarded(back, 80.0f, 7.5f) && !guarded(back, 160.0f, 2.5f) && !guarded(attack, 70.0f, 7.0f)) return false;
    const Side far = other(ahead());
    const int32_t near = in_the_way(far, 10.0f);
    return !on_pitch(near) || !stands_at(near, far);
  }

  // A long ball down the line into the run. 0x1406DCD20
  std::optional<Side> down_the_line() const {
    if (kick.wish != KickWish::through_pass || std::fabs(math::turn(he.facing, attack)) > 75.0f) return {};
    const Vec3& to = receiver().position;
    const float runs = direction(to, aim);
    if (std::fabs(math::turn(attack, runs)) > 24.0f && std::fabs(to.z - aim.z) > 3.5f) return {};
    if (std::fabs(math::turn(attack, way)) > 18.0f || std::fabs(math::turn(runs, way)) > 14.0f || !within(squared, 484.0f, 2025.0f)) return {};
    const float turn = beside(kick.receiver);
    const bool left = std::fabs(turn) >= 5.0f ? turn >= 0.0f : math::turn(attack, direction(he.position, ball)) < 0.0f;
    const Side round = left ? Side::Left : Side::Right;
    if (leaves_pitch(round, 10.0f, false) || on_pitch(in_the_way(round, 10.0f))) return {};
    return round;
  }

  std::optional<Side> known_pattern() const {
    if (on_pitch(kick.receiver)) {
      if (is(KickWish::pass, KickWish::through_pass) && changes_sides(pitch, s.player, kick.receiver, aim, s.ball, rate)) return ahead();
      if (into_the_run()) return ahead();
      if (kick.wish == KickWish::pass && crosses_from_wing(pitch, s.player, kick.receiver, aim, s.ball, m.penalty_area_half_width, m.goal_area_half_width)) {
        const float faces = side * (std::fabs(math::turn(he.facing, attack)) > 90.0f ? -1.0f : 1.0f);
        return (aim.z <= ball.z ? faces > 0.0f : faces <= 0.0f) ? Side::Left : Side::Right;
      }
      if (const std::optional<Side> round = past_a_man()) return round;
      if (behind_the_line()) return other(ahead());
      if (const std::optional<Side> round = down_the_line()) return round;
    }
    if (kick.cross && kick.low_cross && kick.wish == KickWish::lofted) return other(ahead());
    return {};
  }

  // The receiver runs where the ball goes: a bend would only take it away from him.
  bool runs_along(float to_aim) const {
    if (!on_pitch(kick.receiver) || kick.wish != KickWish::through_pass) return false;
    const PitchPlayer& to = receiver();
    const Vec3 soon = plus(to.position, static_cast<float>(static_cast<int32_t>(rate * 8.0f / 60.0f + 0.5f)), to.velocity);
    const float to_him = direction(next_ball, soon);
    return std::fabs(math::turn(to_him, to_aim)) < 30.0f && std::fabs(math::turn(to_him, math::direction_degrees(to.expected_step(rate)))) < 80.0f &&
           std::fabs(math::turn(to_him, to.facing)) < 80.0f;
  }

  // The goalkeeper stands where the bend would take a cross.
  bool keeper_there(bool left) const {
    if (!on_pitch(view.other_keeper)) return false;
    const Vec3 at = math::turned(pitch.players[static_cast<size_t>(view.other_keeper)].position - p.position, against(direction(p.position, aim)));
    const float metres = level(p.position, aim), wide = ramp_up(metres, 15.0f, 25.0f) * 3.0f + 3.0f;
    if (!(at.z >= 0.0f) || !(metres + 5.0f >= at.z)) return false;
    return left ? at.x >= 0.0f && wide >= at.x : at.x >= -wide && at.x <= 0.0f;
  }

  Bend bend() const {
    if (with_backspin()) return Bend::Other;
    if (const std::optional<Side> round = known_pattern()) return static_cast<Bend>(*round);

    const float metres = level(next_ball, aim), to_aim = direction(next_ball, aim), front = math::wrapped_degrees(s.attack_side * 90.0f);
    const float off = std::fabs(math::turn(to_aim, front));
    if (metres < 20.0f || off > 120.0f || ramp_up(metres, 10.0f, 30.0f) * 20.0f + 10.0f > off) return Bend::None;
    bool left;
    if (in(static_cast<int>(kick.wish), 1, 3) || kick.wish == KickWish::low_cross) {
      const int32_t near = in_the_way(Side::Any, 10.0f);
      if (!on_pitch(near) || runs_along(to_aim)) return Bend::None;
      left = math::turn(to_aim, math::wrapped_degrees(pitch.bearing[static_cast<size_t>(s.player)][static_cast<size_t>(near)])) < 0.0f;
    } else {
      if (std::fabs(p.position.x) > m.goal.line - 3.0f) return Bend::None;
      if (kick.cross) {
        if (std::fabs(math::turn(front, to_aim)) < 30.0f) return Bend::None;
        left = math::turn(front, s.kept.to_goal(s.player, s.attack_side)) < 0.0f;
        if (keeper_there(left)) return Bend::None;
      } else {
        const float turn = math::turn(p.facing, to_aim);
        if (std::fabs(turn) < 25.0f) return Bend::None;
        left = turn < 0.0f;
      }
    }
    const float edge = m.half_width - 8.0f;
    if (off < 25.0f && std::fabs(aim.z) > edge && std::fabs(next_ball.z) > edge && left == (next_ball.z * s.attack_side <= 0.0f)) return Bend::None;
    return left ? Bend::Left : Bend::Right;
  }
};
}  // namespace

Bend kick_bend(const KickView& view, const PlayerMovement& p, const BendQuestion& kick) {
  if (view.known_bend) return *view.known_bend;
  return Rules{view, p, kick}.bend();
}

}  // namespace pes::match
