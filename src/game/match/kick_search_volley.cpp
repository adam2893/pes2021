// The families of the search for a ball in the air: headers, volleys and what else reaches it above the knee.
#include <algorithm>

#include "match/body_height.h"
#include "match/kick_search.h"
#include "match/player_move_rules.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
namespace {

// Whether a place lies in the triangle, seen from above; its edges count. The order of the corners does not matter. 0x140A901E0
bool inside(const Vec3& at, const Vec3& a, const Vec3& b, const Vec3& c) {
  const float side = (b.x - a.x) * (at.z - a.z) - (at.x - a.x) * (b.z - a.z);
  return ((c.x - b.x) * (at.z - b.z) - (c.z - b.z) * (at.x - b.x)) * side >= 0.0f && ((at.z - c.z) * (a.x - c.x) - (at.x - c.x) * (a.z - c.z)) * side >= 0.0f;
}
// How far a header can go: the metres still missing, by the speed it gets.
float missing(float metres, float kmh, float share) {
  return std::fmin(metres - limited(kmh / 10.0f, 0.0f, 5.0f), (metres - limited(kmh * share + 2.25f, 0.0f, 30.0f)) * 5.0f);
}

}  // namespace

// Whether movements that miss a ball which runs away are good enough.
bool KickSearch::may_chase() const {
  if (k.action == kShot) return true;
  if (const MoveNeighbour* other = opponent(); other && k.opponent_distance < 3.0f && other->ball_use == 0) return true;
  if (attacks() * p.position.x > attacks() * lines(team()).middle) return true;
  const PitchMeasures& pitch = s.match.pitch;
  const Vec3 later = ball_at(frames(30.0f) + 1);
  if (std::fabs(later.x) > pitch.goal.line || std::fabs(later.z) > pitch.half_width) return true;
  return std::fabs(p.position.x) > pitch.penalty_area_x && pitch.penalty_area_half_width > std::fabs(p.position.z) && (k.others_touch_in < frames(30.0f) || k.opponent_distance < 4.0f);
}

// A shot for which the ball will come down to him in time: near where he runs, or into the square between it and where he will be in half a second.
bool KickSearch::reaches_better_on_ground() {
  const float speed = shot_gauge(view.shot, {true, view.keeper_distance, view.abilities.has(Skill::LongRangeDrive), view.abilities.kicking_power}, ball_at(3 * whole_rate() / 10 + 1), attacks() * s.match.pitch.goal.line, 0.0f);
  if (speed < 50.0f || k.ball_kmh_relative_at_touch * 1.1f > speed || s.action == 72) return false;
  const MoveNeighbour* other = opponent();
  if (k.opponent_distance < 2.0f && angle(k.opponent_way, k.ball_way) > 90.0f && other && (is_open_play_kick(other->action) || other->action == 7) && other->before_touch) return false;

  const float low = kBodyHeights[5] * (s.height / 180.0f);
  int32_t n = 0;
  while (n < whole_rate() && !(low > ball_at(n + 1).y)) ++n;
  const Vec3 him = plus(p.position, rate() * 0.5f, last_step), from = ball_at(0), then = ball_at(n + 1);
  const float way_there = direction(from, him);
  const auto beside = [&](const Vec3& place, float side) {
    Vec3 corner{place.x, 0.0f, place.z};
    go(corner, math::wrapped_degrees(way_there + side), 2.0f);
    return corner;
  };
  const float waits = std::fmax(static_cast<float>(n) - static_cast<float>(whole_rate()) / 3.0f, 0.0f);
  if (level_squared(then, him) < 4.0f && seen_by(p, then, 0.0f, rate()).z > -(per_frame(10.0f, rate()) * waits)) return true;
  const Vec3 a = beside(from, 90.0f), b = beside(from, -90.0f), c = beside(him, -90.0f), d = beside(him, 90.0f);
  return inside(then, a, b, c) || inside(then, c, d, a);
}

bool KickSearch::ball_in_air() {
  if (k.runs_up || found.air_tried || (k.action == kShot && reaches_better_on_ground())) return false;
  found.air_tried = !in_the_air();
  return !found.air_tried;
}

bool KickSearch::in_the_air() {
  const bool at_goal = k.action == kShot, pass = k.action == kGroundPass, clears = k.wish == KickWish::clearance, lob = k.action == kAirPass && !clears;
  if (touched_last() && in(s.match.touch_kind, 6, 7) && static_cast<int32_t>(since_touch()) < whole_rate() / 2) return false;
  if (at_goal) {
    float metres = k.distance;
    if (k.as_aimed) {
      const float half = s.match.pitch.goal.half_width - 1.0f;
      metres = level(p.position, {attacks() * s.match.pitch.goal.line, 0.0f, limited(p.position.z, -half, half)});
    }
    if (metres > 17.0f || (metres > 14.0f && missing(metres, k.ball_kmh_at_touch, 0.325f) > 0.0f)) return false;
    if (static_cast<int32_t>(since_touch()) < whole_rate() && touched_last() && k.distance > 6.0f) return false;
  }
  const int32_t early = part_at(10.0f), late = part_at(20.0f);
  if (early > 2 || late > 2) {
    if (clears && late <= 2) return false;
  } else if (k.ball_kmh_at_touch < 65.0f || !view.abilities.has(Skill::Heading)) {
    return false;
  }

  const bool low = early <= 4 || late <= 4, rises = early < late;
  const auto near = [&](float metres) { return !lob || k.distance < metres; };
  const Try chasing = may_chase() && !low ? Try::chases : Try::plain;
  const bool aside = (k.ball_kmh_relative >= 5.0f || turn() >= 90.0f) && way() <= 135.0f;
  const KickFoot foot_at_way = only(k.ball_way_side <= 0.0f), right = KickFoot::right;
  const bool in_danger = clears && (reach() > k.opponent_to_ball || k.ball_kmh_relative > 28.0f);

  // The ball comes from the side or from the front, and the kick goes elsewhere.
  if (aside) {
    if (!near(15.0f)) return false;
    if (at_goal && fits(9, foot_at_way, chasing)) return true;
    if (s.ball.step(frames(20.0f), rate()).y > 0.0f && fits(27, foot_at_way)) return true;
    if (fits(clears ? 8 : 7, foot_at_way, chasing) || fits(12, foot_at_way, chasing)) return true;
    return (at_goal || in_danger) && fits(13, foot_at_way, chasing);
  }
  // From behind, and back there.
  if (way() > 150.0f && turn() > 150.0f && (fits(4, right, chasing) || fits(16, right, chasing) || fits(19, right, chasing))) return true;
  if (way() >= 165.0f && turn() >= 165.0f) return false;

  if (near(20.0f) && opponent() && !k.in_run) {
    const Vec3 other = seen_by(p, k.opponent_at, 0.0f, rate());
    if (other.z >= 0.0f && other.z < 3.0f && std::fabs(other.x) < 2.0f && (fits(26, only(other.x > 0.0f), chasing) || fits(25, only(other.x > 0.0f), chasing))) return true;
  }
  const bool hard = (pass && k.length > 18.0f) || (lob && k.distance > 15.0f && k.distance < 20.0f) || (at_goal && k.shot_kmh > 75.0f) || (clears && k.ball_kmh < 45.0f);
  const bool soft = ((pass || lob) && k.length < 10.0f) || (at_goal && k.shot_kmh < 60.0f) || (clears && k.ball_kmh > 45.0f);
  if (hard) {
    if ((at_goal && fits(5, right)) || (clears && k.opponent_to_ball > 4.0f && fits(6, right)) || fits(3, right)) return true;
  } else if (soft && (clears || way() > 60.0f)) {
    if (fits(2, right)) return true;
    if (k.length < 4.0f && k.distance < 9.0f && pass && fits(23, right)) return true;
  } else if (near(20.0f) && fits(1, right)) {
    return true;
  }

  if (lob && k.distance < 20.0f && fits(22, right)) return true;
  const float steps = angle(0.0f, math::direction_degrees(k.own_step));
  if (near(20.0f) && (k.in_run || (std::fabs(k.opponent_turn) > 90.0f && k.opponent_distance < 2.0f)) && fits(10, right, !k.in_run && (k.kmh < 5.0f || steps < 45.0f) ? Try::other_pace : Try::plain)) return true;
  if ((at_goal || in_danger) && (!low || !rises) && (steps <= 45.0f || k.kmh <= 5.0f)) {
    const Vec3 off = s.ball.step(frames(18.0f), rate()) - last_step;
    if (missing(k.distance, kmh(std::sqrt(off.x * off.x + off.y * off.y + off.z * off.z)), 0.375f) < 1.0f && fits(11, right)) return true;
  }

  // The ball passes him on one side.
  const bool ahead = std::fabs(k.to_ball_side) < 90.0f && way() > 90.0f;
  const float sideways = kmh(k.own_step.x), side = seen_by(p, k.ball, 0.0f, rate()).x, side_later = seen_by(p, ball_at(frames(20.0f) + 1), 0.0f, rate()).x;
  if (std::fabs(side) >= 0.2f && ahead && (std::fabs(sideways) < 5.0f || sideways * side > 0.0f) && near(15.0f)) {
    const bool far = way() > 135.0f || angle(k.to_ball, direction(p.position, k.ball)) > 90.0f;
    if (fits(clears ? 18 : 17, only(side <= 0.0f), far ? chasing : Try::plain)) return true;
  }
  if (std::fabs(side_later) >= 0.8f && ahead && (k.in_run || (std::fabs(kmh(k.own_step.z)) < 8.0f && (std::fabs(sideways) < 5.0f || sideways * side_later > 0.0f))) && near(15.0f) &&
      fits(clears ? 21 : 20, only(side_later <= 0.0f)))
    return true;
  if (!near(15.0f) || k.kmh >= 14.75f || way() <= 45.0f) return false;
  KickSearch other(*this);
  other.k.in_run = false;
  return other.fits(14, right, chasing) || other.fits(15, right, chasing);
}

}  // namespace pes::match
