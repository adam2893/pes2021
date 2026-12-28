// The families of the search for passes on the ground, and those that all kicks use.
#include <algorithm>
#include <array>

#include "match/kick_search.h"
#include "match/player_move_rules.h"
#include "math/ramp.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {

// A wide turn at speed. Such a kick waits when he is only too slow for it.
bool KickSearch::long_turn() {
  if (k.runs_up) return false;
  const bool at_goal = k.action == kShot, plain = k.action == kGroundPass && k.wish != KickWish::through_air;
  const float turns = k.cross ? math::ramp_up(turn(), 70.0f, 150.0f) : at_goal ? math::ramp_up(turn(), 60.0f, 120.0f) : math::ramp_up(turn(), 85.0f, 160.0f);
  const float hard = !at_goal || k.wish == KickWish::chip_shot ? math::ramp_up(k.length, 10.0f, 23.0f) : math::ramp_up(k.shot_kmh, 65.0f, 95.0f);
  const float close = plain ? math::ramp_down(k.opponent_distance, 2.0f, 7.0f) : math::ramp_down(k.opponent_distance, 3.0f, 16.0f);
  if (((turns * math::ramp_up(k.kmh, 13.5f, 28.0f)) * hard) * close < 0.18f) return false;
  if (fits(73, k.foot)) return true;
  if (found.reason != kTooSlow) return false;
  rescue();
  return true;
}

bool KickSearch::rabona() {
  const float side = attacks();
  if (!view.abilities.has(Skill::Rabona) || k.ball_moves || turn() > 100.0f || behind_middle(p.position.x)) return false;
  if (s.match.pitch.penalty_area_x - 15.0f > k.aim.x * side || side * k.ball.x > side * k.aim.x || k.wish == KickWish::turned_pass) return false;
  if (k.opponent_distance < 2.0f || k.opponent_distance > 7.0f || angle(k.opponent_way, k.opponent_facing) < 80.0f || angle(k.direction, k.opponent_way) > 90.0f || !allows(strong())) return false;
  if (k.action == kShot) return k.shot_kmh < 65.0f && fits(k.shot_kmh < 55.0f ? 117 : 116, strong());
  const float limit = k.action == kGroundPass && k.wish != KickWish::through_air ? 20.0f : k.cross ? 27.0f : 25.0f;
  return limit > k.distance && fits(limit * 0.5f >= k.distance ? 117 : 116, strong());
}

// Round an opponent: with the inside of one foot, or the outside of the other. (The original also asks for the ability in low passes, without effect.)
bool KickSearch::curled() {
  if (k.wish == KickWish::turned_pass || k.ball_passes || turn() > 120.0f || !in(k.bend, 1, 2)) return false;
  const bool into_box = with_backspin(static_cast<int>(k.wish)) && in_box(k.aim), pinpoint = view.abilities.has(Skill::PinpointCrossing), curler = view.abilities.has(Skill::OutsideCurler);
  bool outside_only = false;
  float more = 0;
  if (into_box) {
    if (pinpoint) {
      more = 5.0f;
    } else {
      if (k.kmh > 19.0f) return false;
      if (random.below(50) != 0) {
        if (!curler) return false;
        outside_only = true;
      }
    }
  }
  const bool swings = into_box && pinpoint && k.kmh > 13.5f, inside_left = k.bend == 1, near = !k.cross || k.length < 27.0f;
  const KickFoot inside = only(inside_left), outside = only(!inside_left);
  if (k.right_footed == inside_left && near && k.foot != inside) {
    if (curler && k.length >= 24.0f && k.length < 45.0f) {
      if (fits(103, outside)) return true;
    } else if (k.length > 10.0f && k.length < 24.0f && fits(104, outside)) {
      return true;
    }
  }
  if (outside_only || k.foot == outside) return false;
  if (inside_left ? k.length < 15.0f : k.length < 25.0f && near) return fits(102, inside);
  if (!(more + 45.0f > k.length)) return false;
  const float turns = inside_left ? k.turn * -1.0f : k.turn;
  return (swings && turns > 15.0f && turns < 75.0f && fits(101, inside)) || (near && fits(100, inside));
}

// Two movements that let an opponent run past, for those who stand.
bool KickSearch::scotch() {
  const float z = p.position.z, to = k.aim.z;
  if (behind_middle(p.position.x) || k.wish != KickWish::through_pass || k.in_run || z * to < 0.0f || std::fabs(z) > std::fabs(to) || s.match.pitch.half_width * 0.5f > std::fabs(z)) return false;
  KickFoot foot = k.foot;
  if (!view.abilities.has(Skill::ScotchMove)) {
    if (!allows(towards())) return false;
    foot = towards();
  }
  if (k.ball_moves || (in_kick() && view.now.kicker.motion.type != 113) || k.kmh > 16.0f || std::fabs(k.opponent_turn) > 45.0f) return false;
  if (k.opponent_distance < 2.0f || k.opponent_distance > 8.0f || std::fabs(math::turn(k.opponent_way, k.opponent_facing)) < 90.0f || somebody_behind()) return false;
  return (k.action == kShot ? 10.0f : 13.0f) > k.distance && fits(113, foot);
}

bool KickSearch::past_opponent() {
  if (behind_middle(p.position.x) || k.ball_moves || in_kick() || k.kmh > 16.0f || std::fabs(k.opponent_turn) > 45.0f || k.opponent_distance < 0.5f || k.opponent_distance > 3.0f) return false;
  if (std::fabs(math::turn(k.opponent_way, math::direction_degrees(k.opponent_step))) < 135.0f || angle(k.opponent_way, k.opponent_facing) < 135.0f) return false;
  if (const MoveNeighbour* other = opponent(); other && other->action_counts && other->action != 13) return false;
  return !somebody_behind() && !k.in_run && (k.action == kShot ? 10.0f : 13.0f) > k.distance && fits(114, k.foot);
}

// Backwards without a look, when no opponent is near him or the receiver.
bool KickSearch::no_look_pass() {
  if (k.wish != KickWish::pass || !on_pitch(k.receiver) || k.ball_moves || in_kick() || k.kmh > 19.0f || angle(90.0f * attacks(), k.direction) < 135.0f) return false;
  for (const MoveOpponent& o : s.opponents) {
    if (!on_pitch(o.player)) continue;
    if (o.distance_squared < 64.0f) return false;
    break;
  }
  for (const Neighbour& n : view.pitch->near[static_cast<size_t>(k.receiver)][static_cast<size_t>(1 - team())]) {
    if (!on_pitch(n.player)) continue;
    if (n.distance_squared < 64.0f) return false;
    break;
  }
  // One player, by his number as in the original, needs no skill for it.
  return (view.number == 4522 || view.abilities.has(Skill::NoLookPass)) && k.in_run && k.distance < 13.0f && fits(115, k.foot);
}

// A turn with the ball round an opponent who runs across.
bool KickSearch::marseille() {
  const MoveNeighbour* other = opponent();
  if (!other || !view.abilities.has(Skill::MarseilleTurn) || in_kick() || !k.in_run || k.distance > (k.action == kShot ? 10.0f : 13.0f)) return false;
  if (p.position.x * attacks() < 0.0f || behind_middle(p.position.x) || k.opponent_to_ball >= 2.5f) return false;
  const float later = (rate() * 16.0f / 60.0f + 0.5f) * 1.6f;
  const Vec3 then = plus(k.opponent_at, later, k.opponent_step);
  const float now = direction(k.ball, k.opponent_at), at_touch = direction(k.ball, k.opponent_then), after = direction(k.ball, then);
  const float a = math::turn(p.facing, now), b = math::turn(p.facing, at_touch), c = std::fabs(math::turn(p.facing, after));
  const bool same_way = angle(math::direction_degrees(last_step), math::direction_degrees(k.opponent_step)) < 75.0f;
  const bool on_side = (k.turn > 0.0f && a > 0.0f && b > 0.0f) || (k.turn < 0.0f && a < 0.0f && b < 0.0f);
  const bool passes = turn() > c && std::fabs(b) > c;
  const bool runs = other->kmh > 22.0f && in(view.pitch->players[static_cast<size_t>(k.opponent)].gait, 3, 4) && std::fabs(math::turn(k.direction, after)) > std::fabs(math::turn(k.direction, at_touch));
  return same_way && on_side && passes && runs && fits(112, k.foot);
}

// An opponent leaves him no time.
bool KickSearch::pressed_pass() {
  if (k.ball_passes) return false;
  // The other order of the feet when the ball lies at the foot that may not kick alone.
  const float side = k.ball_side.x;
  const KickFoot foot = side >= 0.2f ? (k.foot == KickFoot::right ? KickFoot::neither : KickFoot::left_first) : side < -0.2f ? (k.foot == KickFoot::left ? KickFoot::neither : KickFoot::right_first) : k.foot;

  int32_t pressure = 0;
  bool same_way = false;
  if (ball_shoots_past() && (!in_kick() || view.now.kicker.clip_request != 19)) {
    pressure = 2;
  } else if (const int32_t by_opponent = pressed(); by_opponent == 2) {
    pressure = 2;
  } else if (s.kmh > 20.0f && turn() > 25.0f) {
    pressure = k.opponent_to_ball < 2.0f && turn() > 30.0f ? 2 : 1;
  } else if (by_opponent == 1 || (k.wish == KickWish::through_pass && KickRules(k, p, view, random).runs_offside(k.receiver))) {
    pressure = 1;
  } else if (s.kmh > 22.0f && k.ball_kmh > 22.0f) {
    const float off = std::fabs(math::turn(math::direction_degrees(last_step), k.ball_way));
    if (off < 90.0f && found.reason == kTooSlow) pressure = 1, same_way = off < 30.0f;
  }

  const bool to_keeper = on_pitch(k.receiver) && view.to_keeper;
  const bool acrobatic = !to_keeper && view.abilities.has(Skill::AcrobaticFinishing), heels = !to_keeper && view.abilities.has(Skill::HeelTrick);
  const bool standing = standing_free();
  if (k.length < 13.0f && acrobatic && ((heels && fits(134, foot)) || (standing && turn() < 30.0f && fits(131, foot, Try::other_pace)))) return true;
  if (pressure >= 2 && turn() > 135.0f && (fits(132, foot) || fits(133, foot))) return true;
  if (pressure == 0) return false;
  if (k.length < 11.0f && turn() < 60.0f && fits(130, foot, Try::other_pace)) return true;
  if (!same_way && ((k.length < 22.0f && fits(129, foot, Try::other_pace)) || (k.kmh < 16.0f && fits(124, foot)) || fits(125, foot))) return true;
  if (pressure < 2) return false;
  if (fits(121, k.foot) || (k.length < 18.0f && standing && fits(127, foot, Try::other_pace))) return true;
  return k.length > 12.0f && k.length < 22.0f && turn() < 45.0f && fits(123, foot, Try::other_pace);
}

bool KickSearch::turned_pass() {
  if (k.ball_moves && way() > 135.0f && turn() > 90.0f && std::fabs(k.look_turn) > 100.0f && allows(towards()) && (fits(120, towards(), Try::other_pace) || found.reason == kTooSlow)) return true;
  if (k.length < 15.0f && (in_kick() ? fits(119, k.foot, Try::other_pace) : !found.air_tried && fits(119, KickFoot::right_first, Try::other_pace))) return true;
  return found.reason == kTooSlow;
}

// With the heel, the sole or the outside, behind him.
bool KickSearch::backwards() {
  if (k.wish == KickWish::through_air || s.match.phase != 1 || (ball_at(0).y >= 1.5f && k.ball_kmh_relative < 30.0f)) return false;
  if (turn() < 100.0f && s.action != 5 && !k.ball_moves) return false;
  if (k.ball_moves && k.ball_kmh_relative > 40.0f && one_of(s.match.touch_kind, {1, 2, 3, 16})) {
    const int by = in(s.match.touch_player, 11, 21) ? 1 : 0;
    if (by != team()) return false;
  }
  return !k.ball_passes && backwards(k.length < 13.0f && k.distance < 16.0f, !k.ball_moves && k.length < 20.0f, false);
}

bool KickSearch::backwards(bool near, bool far, bool shot_first) {
  const bool slowly = k.wish == KickWish::through_pass && k.asked_speed < 30.0f;
  if (!k.ball_moves && near && (k.wish == KickWish::through_pass ? slowly : k.distance < 8.0f) && k.squeezed && turn() > 100.0f) {
    const KickFoot foot = only(k.turn > 0.0f);
    if (allows(foot) && fits(111, foot)) return true;
  }
  if (near && k.action == kGroundPass && k.ball_kmh_at_touch < 30.0f && (k.distance < 5.0f || (k.length < -15.0f && k.distance < 10.0f) || slowly) && fits(86, k.foot, Try::other_pace)) return true;
  const bool rolls = far && !k.ball_moves;
  if (shot_first && rolls && fits(83, only(k.turn < 0.0f), Try::other_pace)) return true;
  if (near && k.ball_moves) {
    if (way() <= 135.0f) {
      const int32_t skilled = view.abilities.has(Skill::HeelTrick) ? 4 : 0;
      const float side = k.ball_way_side;
      if (fits((side > 120.0f ? 91 : side > 0.0f ? 90 : 88) + skilled, KickFoot::right) || fits((side > 120.0f ? 89 : side > 0.0f ? 88 : 90) + skilled, KickFoot::left)) return true;
    } else if (turn() > 90.0f && fits(87, k.foot)) {
      return true;
    }
  } else if (near) {
    if (turn() > 130.0f) {
      KickSearch other(*this);
      other.k.in_run = k.kmh > 8.0f;
      if (other.fits(85, k.foot)) return true;
    }
    if (fits(84, k.foot)) return true;
  }
  return !shot_first && rolls && fits(83, only(k.turn < 0.0f), Try::other_pace);
}

bool KickSearch::side_foot() {
  if (s.match.phase == 3) return false;
  if (k.ball_moves && way() > 160.0f) {
    if (turn() < 45.0f || attacks() * lines(team()).middle > attacks() * k.aim.x) return false;
    if (k.kmh > 11.0f) {
      const float sideways = angle(0.0f, math::direction_degrees(k.own_step));
      if (sideways > 45.0f && sideways < 135.0f) return false;
    }
    const KickFoot foot = only(k.turn > 0.0f);
    return allows(foot) && k.length < 18.0f && k.distance < 25.0f && side_foot(foot, true, true);
  }
  if (k.ball_moves ? way() > 120.0f && std::fabs(math::turn(k.ball_way, k.direction)) > 80.0f && k.opponent_to_ball > 2.1f : turn() > 75.0f) return false;
  KickFoot foot = k.foot;
  if (!k.ball_moves && std::fabs(k.ball_side.x) > 0.2f) {
    foot = only(k.ball_side.x > 0.0f);
    if (!allows(foot)) return false;
  }
  if (turn() > 15.0f) {
    const KickFoot turns = only(k.turn > 0.0f), other = only(!(k.turn > 0.0f));
    if (k.foot == other || foot == other) return false;
    foot = turns;
  }
  const float more = s.action == 5 ? 5.0f : 0.0f;
  return (k.ball_moves || k.length > 5.0f) && more + 16.0f > k.length && side_foot(foot, true, k.length < 10.0f);
}

bool KickSearch::side_foot(KickFoot feet, bool longer, bool shorter) {
  if (!k.ball_moves) {
    if ((longer && fits(75, feet, Try::other_pace)) || (shorter && (fits(82, feet) || fits(77, feet, Try::other_pace)))) return true;
    return way() > 100.0f && shorter && fits(78, feet, Try::other_pace);
  }
  if (beyond_ball()) return false;
  if (!from_side()) return shorter && fits(78, feet, Try::other_pace);
  for (const bool left : {false, true}) {
    if (feet == only(!left)) continue;
    const bool comes_to_it = left == (k.ball_way_side > 0.0f);
    if ((longer && fits(comes_to_it ? 76 : 75, only(left), Try::other_pace)) || (shorter && fits(comes_to_it ? 80 : 79, only(left), Try::other_pace))) return true;
  }
  return false;
}

bool KickSearch::side_foot_quick() {
  if (!k.ball_moves) return fits(75, k.foot, Try::other_pace);
  return way() <= 90.0f && !beyond_ball() && by_side(k.foot, 76, 75);
}

// The usual pass: a short kick, or one with the instep.
bool KickSearch::plain_pass() {
  if (k.ball_passes) return false;
  const auto why_waits = [](int32_t why) { return one_of(why, {kSideways, kTooSlow, kSidewaysTooSlow}); };

  // Whether the pass goes far ahead, towards the space behind the opponents' lines.
  bool ahead = false;
  if (k.wish != KickWish::turned_pass && turn() < 60.0f && k.distance > 15.0f && k.distance < 35.0f && (!k.ball_moves || way() > 90.0f)) {
    const float side = attacks();
    const TeamLines& theirs = lines(1 - team());
    if (side * (k.aim.x - p.position.x) > 20.0f || side * (k.aim.x - theirs.back) > 0.0f || k.aim.x * side - s.match.pitch.penalty_area_x > 0.0f) ahead = true;
    else if (side * (k.aim.x - theirs.middle) > 0.0f && side * (theirs.middle - p.position.x) > 0.0f && side * (k.aim.x - p.position.x) > 8.0f && k.wish == KickWish::through_pass) ahead = true;
    else if (k.runs_up) ahead = angle(90.0f * side, k.direction) < 45.0f;
  }

  // A ball that rolls past his standing leg goes to the foot behind it.
  KickFoot foot = k.foot;
  bool other_foot = false;
  if (k.opponent_to_ball > 2.0f && k.ball_moves && way() > 120.0f && turn() > 20.0f && turn() < 160.0f) {
    const Vec3 from = ball_at(0), to = ball_at(whole_rate() + 1);
    Vec3 beside = p.position;
    go(beside, math::wrapped_degrees(direction(p.position, from) + (k.turn >= 0.0f ? 90.0f : -90.0f)), 0.2f);
    const Crossing met = crossing(from, to, beside, 0.8f);
    const auto on_way = [](float share) { return share > 0.0f && share < 1.0f; };
    if ((on_way(met.first) || on_way(met.second)) && ((k.turn > 0.0f) != k.right_footed || random.chance(std::min(100, 90 * view.weak_foot_use + 10)))) {
      const KickFoot turns = only(k.turn > 0.0f);
      if (allows(turns)) foot = turns, other_foot = true;
    }
  }

  float limit = other_foot ? -5.0f : 12.0f;
  int32_t why_short = 0, why_long = 0;
  bool tried_short = false, tried_long = false;
  if (alone(why_short, [&] {
        if (!(limit >= k.length)) return false;
        tried_short = true;
        return short_kick(foot, false);
      }))
    return true;
  if (why_short == kNoClip && turn() > 100.0f) limit = 0.0f;
  const bool middling = k.length > limit && k.length <= 25.0f;
  if (ahead && middling) {
    if (k.turn > 15.0f && k.turn < 60.0f && k.foot != KickFoot::right && !k.right_footed && k.ball_side.x > -0.05f) {
      if (fits(99, KickFoot::left, Try::other_pace)) return true;
    } else if (k.turn < -15.0f && k.turn > -60.0f && k.foot != KickFoot::left && k.right_footed && k.ball_side.x < 0.05f) {
      if (fits(99, KickFoot::right, Try::other_pace)) return true;
    }
  }
  if (alone(why_long, [&] {
        if (!middling) return false;
        if (ahead) return fits(98, k.foot, Try::other_pace) || fits(46, k.foot, Try::other_pace);
        tried_long = true;
        return instep(foot, false, false);
      }))
    return true;
  if (other_foot) {
    if (why_waits(why_short) || why_waits(why_long)) return true;
    const KickFoot back = foot == KickFoot::left ? KickFoot::right : KickFoot::left;
    if (allows(back) && ((tried_short && short_kick(back, false)) || (tried_long && instep(back, false, false)))) return true;
  }

  if (!(k.length > 25.0f)) return false;
  if (k.opponent_to_ball > 4.0f && turn() > 100.0f && allows(towards())) {
    const KickFoot side = towards();
    if (!k.ball_moves) {
      if (k.in_run ? fits(41, side) : turn() > 120.0f && fits(40, side)) return true;
    } else if (!from_side()) {
      if (fits(k.in_run ? 41 : 40, side)) return true;
    } else if (k.in_run && side == only(k.ball_way_side > 0.0f) && fits(41, side)) {
      return true;
    }
  }
  if (fits(70, k.foot, Try::other_pace)) return true;
  if (ahead ? fits(97, k.foot, Try::other_pace) : fits((k.asked_speed >= 90.0f || k.distance > 35.0f || k.runs_up) && turn() < 60.0f ? 28 : 39, k.foot, Try::other_pace)) return true;
  return fits(66, k.foot, Try::other_pace);
}

bool KickSearch::short_kick(KickFoot feet, bool hard) {
  if (!k.ball_moves) return k.squeezed ? fits(63, feet) : fits(57, feet, Try::other_pace);
  if (from_side()) return by_side(feet, 60, 61, 62);
  if (k.squeezed) return fits(64, feet);
  if (free_turn(100.0f) && (fits(62, feet) || stretches(146, 140, feet))) return true;
  return fits(hard || k.length > -10.0f ? 58 : 59, feet, Try::other_pace);
}

bool KickSearch::instep(KickFoot feet, bool at_goal, bool lifted) {
  if (!k.ball_moves) {
    if (lifted) return fits(46, feet, Try::other_pace);
    if (k.squeezed) return fits(55, feet);
    if (at_goal) return fits(50, feet, Try::other_pace);
    const bool round_him = (feet == KickFoot::left && k.turn > 0.0f) || (feet == KickFoot::right && k.turn <= 0.0f);
    return (!round_him && no_look_kick()) || fits(42, feet, Try::other_pace);
  }
  if (from_side()) return by_side(feet, at_goal ? 52 : 44, at_goal ? 53 : 45, 54);
  if (lifted) return fits(47, feet, Try::other_pace);
  if (k.squeezed) return fits(56, feet);
  if (free_turn(100.0f) && (fits(54, feet) || stretches(143, 138, feet))) return true;
  return fits(at_goal ? 51 : 43, feet, Try::other_pace);
}

// To the side without a look, when a team-mate and an opponent are ahead to mislead.
bool KickSearch::no_look_kick() {
  if ((k.wish != KickWish::pass && k.wish != KickWish::through_pass) || !view.abilities.has(Skill::NoLookPass) || angle(p.facing, s.to_line) > 45.0f) return false;
  if (turn() <= 60.0f || turn() >= 120.0f || k.opponent_to_ball <= 2.5f) return false;
  const auto ahead = [&](float way_to) { return std::fabs(math::turn(p.facing, math::wrapped_degrees(way_to))) <= 45.0f; };
  const auto& near = view.pitch->near[static_cast<size_t>(s.player)];
  const auto& bearing = view.pitch->bearing[static_cast<size_t>(s.player)];
  const auto somebody = [&](int of_team, float least, float most) {
    return std::any_of(near[static_cast<size_t>(of_team)].begin(), near[static_cast<size_t>(of_team)].end(), [&](const Neighbour& n) {
      return on_pitch(n.player) && n.player != s.player && n.distance_squared >= least && n.distance_squared <= most && ahead(bearing[static_cast<size_t>(n.player)]);
    });
  };
  return somebody(team(), 225.0f, 900.0f) && somebody(1 - team(), 9.0f, 625.0f) && fits(109, towards(), Try::other_pace);
}

bool KickSearch::turning_pass() {
  if (k.ball_passes) return false;
  const bool pressure = (k.ball_moves && k.ball_kmh_relative > 25.0f && k.ball_kmh_relative > k.kmh) || pressed() != 0;
  const KickFoot foot = foot_at_ball();
  if (foot == KickFoot::neither || !pressure || (k.ball_moves && k.turn * k.ball_way_side != 0.0f && turn() > way())) return false;
  return k.length >= 12.0f ? k.length < 25.0f && fits(144, foot, Try::other_pace) : fits(147, foot, Try::other_pace);
}

// With a long last step.
bool KickSearch::stretched_pass() {
  const bool runs_away = k.ball_moves && k.ball_kmh_relative > (k.in_run ? 25.0f : 35.0f) && k.ball_kmh_relative > k.kmh && way() < 150.0f && !found.keeps_up;
  const int32_t pressure = runs_away ? 2 : pressed();
  if (pressure == 0 && found.keeps_up) return false;
  KickSearch other(*this);
  other.k.in_run = forward_kmh() > 5.0f;
  KickFoot foot = k.foot;
  if (k.ball_moves && way() <= 135.0f) {
    foot = only(k.ball_way_side <= 0.0f);
    if ((k.turn * k.ball_way_side != 0.0f && turn() > way()) || !allows(foot)) return heel();
  }
  if (pressure != 0 && k.length < 24.0f && other.fits(k.length < 8.0f ? 141 : 139, foot)) return true;
  if (k.length > 20.0f && pressure == 2 && other.fits(137, foot)) return true;
  return heel();
}

bool KickSearch::heel() {
  if (!view.abilities.has(Skill::HeelTrick)) return false;
  const bool at_goal = k.action == kShot, clears = k.wish == KickWish::clearance;
  if (at_goal ? k.distance > 7.0f : !clears && k.length > 20.0f) return false;
  if (!clears && (behind_middle(p.position.x) || behind_middle(k.aim.x))) return false;
  if (!k.ball_moves || way() >= 90.0f) return false;
  return ((at_goal || clears) && fits(136, k.foot, Try::other_pace)) || fits(135, k.foot, Try::other_pace);
}

}  // namespace pes::match
