#include "match/kick_search.h"

#include <algorithm>
#include <array>

#include "match/body_height.h"
#include "match/player_move_rules.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
namespace {
float against(float degrees) { return math::wrapped_degrees(degrees * -1.0f); }
}  // namespace

// Shared rules.

int32_t KickSearch::part_at(float of_60) const { return body_part(ball_at(frames(of_60) + 1).y, s.height / 180.0f); }

bool KickSearch::in_box(const Vec3& place) const {
  return place.x * attacks() > s.match.pitch.penalty_area_x && s.match.pitch.penalty_area_half_width > std::fabs(place.z);
}

KickFoot KickSearch::foot_at_ball() const {
  const float side = k.ball_side.x;
  if (side < -0.2f) return allows(KickFoot::right) ? KickFoot::right : KickFoot::neither;
  if (side > 0.2f) return allows(KickFoot::left) ? KickFoot::left : KickFoot::neither;
  return k.foot;
}

bool KickSearch::standing_free() const {
  if (std::fabs(k.to_ball_side) < 45.0f && way() > 135.0f && turn() < 45.0f) return false;
  return k.ball_moves || turn() <= 100.0f;
}

int32_t KickSearch::pressed() const {
  const float from = std::fabs(k.opponent_turn);
  if (!k.in_run && reach() > k.opponent_to_ball && from > 135.0f && way() < 135.0f) return 2;
  if (k.in_run && reach() > k.opponent_to_ball && from < 135.0f) return 2;
  return k.opponent_to_ball < 2.5f && from < 135.0f ? 1 : 0;
}

bool KickSearch::ball_shoots_past() const { return k.ball_moves && k.kmh > 10.0f && k.ball_kmh_relative > 25.0f && way() < 120.0f && !found.keeps_up; }

bool KickSearch::somebody_behind() const {
  for (const MoveOpponent& o : s.opponents) {
    if (!on_pitch(o.player)) continue;
    if (o.distance_squared > 9.0f) break;
    const Vec3 at = seen_by(p, s.players[static_cast<size_t>(o.player)].position, 0.0f, rate());
    if (at.z <= -0.1f && std::fabs(at.x) <= 1.5f) return true;
  }
  return false;
}

float KickSearch::forward_kmh() const { return kmh(math::turned(last_step, against(p.facing)).z); }

// An aimed shot counts with the place where its way crosses the goal line. For the original every kick of more than 35 m is out.
bool KickSearch::bends_in() const {
  Vec3 end = k.aim;
  if (k.as_aimed) {
    const float line = attacks() * s.match.pitch.goal.line, side = s.match.pitch.half_width;
    const Vec3 a{line, 0.0f, side}, b{line, 0.0f, side * -1.0f}, far = plus(p.position, 100.0f, math::unit(k.aim - p.position));
    if (cross(p.position, far, a, b))
      if (const auto share = meeting(p.position, far, a, b)) end = plus(p.position, *share, far - p.position);
  }
  if (k.distance > 35.0f || std::fabs(end.z) < 1.0f) return false;
  if (p.position.z * end.z <= 0.0f || std::fabs(p.position.z) <= std::fabs(end.z)) return true;
  const float off = math::turn(direction(p.position, end), direction(p.position, {end.x, 0.0f, p.position.z}));
  return !(std::fabs(off) > 10.0f);
}

bool KickSearch::by_side(KickFoot feet, int32_t type, int32_t other_foot, int32_t wide) {
  for (const bool left : {false, true}) {
    if (feet == only(!left)) continue;
    const bool comes_to_it = left == (k.ball_way_side > 0.0f);
    if (comes_to_it && wide != 0 && room() && (left ? k.turn < -100.0f : k.turn > 100.0f) && k.wish != KickWish::clearance && fits(wide, only(left))) return true;
    if (fits(comes_to_it ? type : other_foot, only(left), Try::other_pace)) return true;
  }
  return false;
}

// Longer steps to the ball, when the reason of the last failure asks for them.
bool KickSearch::stretches(int32_t near, int32_t far, KickFoot feet) {
  const int32_t why = found.reason;
  const bool both = why == kSidewaysTooClose || why == kSidewaysTooFast;
  return ((why == kSideways || both) && fits(near, feet)) || ((why == kTooClose || why == kTooFast || both) && fits(far, feet));
}

// Which families are worth a try depends on why the usual ones have failed.
bool KickSearch::by_reason(Family pressed_by, Family turning, Family stretching) {
  if (k.runs_up) return false;
  const auto tries = [&](Family family) { return (this->*family)(); };
  switch (found.reason) {
    case kSideways:
      if (tries(turning) || tries(pressed_by) || tries(stretching)) return true;
      break;
    case kTooSlow:
      if (tries(pressed_by) || (k.ball_moves && way() < 150.0f && tries(turning))) return true;
      break;
    case kTooClose: case kTooFast:
      if (tries(stretching) || tries(turning)) return true;
      break;
    case kNoClip: case kSidewaysTooClose: case kSidewaysTooFast:
      if (tries(turning) || tries(stretching)) return true;
      break;
    case kSidewaysTooSlow:
      if (tries(pressed_by) || tries(turning)) return true;
      break;
    default: break;
  }
  return found.again && tries(pressed_by);
}

// The ball is about to leave the pitch after a touch of his own team: he goes for it with a kick that only just reaches it, or falls short.
bool KickSearch::rescue() {
  if (k.runs_up || !k.in_run) return false;
  const PitchMeasures& pitch = s.match.pitch;
  const auto outside = [&](const Vec3& at) { return std::fabs(at.x) >= pitch.goal.line || std::fabs(at.z) >= pitch.half_width; };
  const int by = on_pitch(s.match.touch_player) ? team_of(s.match.touch_player) : 2;
  if (outside(ball_at(0)) || !outside(ball_at(frames(21.0f) + 1)) || by != team()) return false;
  const float to_aim = direction(ball_at(frames(20.0f) + 1), k.aim);
  if (fits(angle(p.facing, to_aim) < 22.5f ? 127 : 121, k.foot, Try::chases)) return true;
  if (body_part(k.ball.y, s.height / 180.0f) > 1 || view.singled_out) return false;
  if (!one_of(found.reason, {kSideways, kTooClose, kTooFast, kNoClip, kSidewaysTooClose, kSidewaysTooFast})) KickRules(k, p, view, random).come_near(found);
  return false;
}

// What is asked for.

bool KickSearch::lofted_pass() {
  if (long_turn()) return true;
  switch (k.wish) {
    case KickWish::through_air: case KickWish::lofted: case KickWish::high:
      if (rabona() || curled()) return true;
      if (k.cross && view.abilities.has(Skill::PinpointCrossing) && !k.ball_moves && !k.opponent_close && ball_stays_low() && found.reason == kTooSlow && turn() < 100.0f) return true;
      if (lofted() || by_reason(&KickSearch::pressed_lofted, &KickSearch::turning_lofted, &KickSearch::stretched_lofted) || ball_in_air()) return true;
      break;
    case KickWish::low_cross:
      if (k.length <= 10.0f) {
        if (fits(39, k.foot, Try::other_pace) || fits(46, k.foot, Try::other_pace)) return true;
      } else if ((turn() < 60.0f && k.length < 24.0f && curled()) || fits(65, k.foot, Try::other_pace)) {
        return true;
      }
      if (by_reason(&KickSearch::pressed_lofted, &KickSearch::turning_lofted, &KickSearch::stretched_lofted)) return true;
      break;
    case KickWish::clearance:
      if (clearance() || ball_in_air()) return true;
      if (k.ball_kmh > 60.0f && found.reason == kTooClose) {
        const bool aside = (k.ball_kmh_relative >= 5.0f || turn() >= 90.0f) && way() <= 135.0f;
        if (aside ? fits(24, only(k.ball_way_side <= 0.0f)) : fits(23, KickFoot::right)) return true;
      }
      break;
    default: break;
  }
  return rescue();
}

bool KickSearch::ground_pass() {
  if (k.dives && turn() < 60.0f && fits(130, k.foot, Try::other_pace)) return true;
  if (((s.kmh >= 20.0f && !k.ball_moves && turn() > 25.0f) || (k.opponent_to_ball < 1.0f && k.wish != KickWish::through_air)) && pressed_pass()) return true;
  if (k.wish == KickWish::through_air) {
    if (k.clears_opponent) {
      if (allows(strong()) && k.length < 30.0f && fits(k.length < 12.0f ? 107 : 106, strong(), Try::other_pace)) return true;
      if ((k.length < 12.0f && fits(38, k.foot, Try::other_pace)) || (k.length < 30.0f && fits(108, k.foot, Try::other_pace))) return true;
    }
    return lofted_pass();
  }
  if (long_turn() || (k.wish == KickWish::turned_pass && turned_pass()) || scotch() || past_opponent() || no_look_pass() || rabona() || curled() || marseille()) return true;

  // A pass backwards waits for a better moment when he would only have to be a little faster.
  const auto waits = [&](int32_t why) {
    return ball_stays_low() && (why == kTooSlow || why == kSidewaysTooSlow) && turn() > 110.0f && k.length < 12.0f && s.match.phase == 1 && k.opponent_to_ball > 3.0f;
  };
  const TeamLines& own = lines(team());
  const float middle = own.middle * attacks(), aim = k.aim.x * attacks();
  const bool near_opponent = k.opponent_to_ball < 2.5f && std::fabs(k.opponent_turn) < 135.0f;
  bool tried = false;
  int32_t why = 0;
  if (aim >= middle && ((k.aim.x - p.position.x) * attacks() > 0.0f || aim >= (own.middle + own.front) * 0.5f * attacks())) {
    KickSearch other(*this);
    if (k.weak_foot) other.k.foot = strong();
    if (alone(why, [&] { return other.backwards(); }) || waits(why)) return true;
    tried = true;
  }
  if (k.flicks && ball_in_air()) return true;
  if (lobs_over_opponent(*view.pitch, s.player, view.abilities.low_pass, k.aim, false, view.ground.lob) || k.with_backspin)
    if (k.length < 25.0f && fits(k.length >= 10.0f ? 33 : 36, k.foot, Try::other_pace)) return true;
  if (!k.weak_foot) {
    if (plain_pass() || side_foot()) return true;
  } else {
    if (alone(why, [&] { return side_foot(); })) return true;
    // The place is not turned to the side he attacks: as in the original.
    if (near_opponent || !k.ball_moves || turn() <= 100.0f || way() <= 150.0f || why != kTooSlow || p.position.x < middle) {
      if (!near_opponent && tried && (alone(why, [&] { return backwards(); }) || waits(why))) return true;
      if (plain_pass()) return true;
    }
  }
  if (!tried && near_opponent && backwards()) return true;
  if (!k.flicks && ball_in_air()) return true;
  return by_reason(&KickSearch::pressed_pass, &KickSearch::turning_pass, &KickSearch::stretched_pass) || rescue();
}

bool KickSearch::shot() {
  if (long_turn()) return true;
  if (k.wish == KickWish::chip_shot)
    return lofted() || by_reason(&KickSearch::pressed_lofted, &KickSearch::turning_lofted, &KickSearch::stretched_lofted) || ball_in_air() || acrobatic_shot() || rescue();

  // Type 105, a dipping kick: of a ball that comes down slowly, or by those who have the skill, in three frames of ten.
  if (k.ball_moves) {
    if (ball_at(1).y > 2.0f * kBallRadius && k.ball_kmh_at_touch <= 30.0f && s.ball.step(frames(20.0f) + 1, rate()).y < 0.0f && k.opponent_distance > 2.5f && k.kmh < 22.0f && view.goal_squared > 144.0f &&
        view.goal_squared < 1225.0f && fits(105, k.foot, Try::other_pace))
      return true;
  } else if (k.kmh < 22.0f && k.distance < 30.0f && k.shot_kmh >= 90.0f && view.abilities.has(Skill::DippingShot) && k.wish != KickWish::controlled_shot && static_cast<uint32_t>(k.first_frame) % 10u < 3 &&
             (!view.now.special_action || !view.abilities.has(Skill::RisingShot) || turn() <= 22.5f)) {
    const KickFoot foot = view.abilities.weak_foot == 3 ? k.foot : strong();
    const bool other_foot = (k.foot == KickFoot::left && foot == KickFoot::right) || (k.foot == KickFoot::right && foot == KickFoot::left);
    if (!other_foot && (fits(105, foot, Try::other_pace) || (found.reason == kTooSlow && k.opponent_to_ball > 2.5f && view.now.special_action))) return true;
  }
  if (rabona() || scotch() || past_opponent() || marseille()) return true;
  if (k.flicks && ball_in_air()) return true;
  if (k.wish == KickWish::controlled_shot ? controlled_shot() : plain_shot()) return true;
  if (by_reason(&KickSearch::pressed_shot, &KickSearch::turning_shot, &KickSearch::stretched_shot)) return true;
  if (!k.flicks && ball_in_air()) return true;
  return acrobatic_shot() || rescue();
}

// Out of action 18 the foot goes on that has begun.
bool KickSearch::after_feint() {
  if (k.action == kAirPass || k.distance >= 20.0f) return false;
  const int32_t type = view.feinted;
  if (one_of(type, {8, 55, 56})) return fits(118, only(p.mirrored), Try::other_pace);
  if (in(type, 9, 11) || one_of(type, {53, 54, 57, 58}) || in(type, 73, 78)) return fits(118, only(!p.mirrored), Try::other_pace);
  return false;
}

namespace {

// In which order the feet are tried: with one foot after the other, or only as the situation has it.
enum class FootOrder : uint8_t { as_given, right_left, left_right };
struct Order {
  FootOrder feet = FootOrder::as_given;
  bool stops = false;  // the second foot is not tried when he keeps up with the ball
};

Order order_of(const KickSearch& search, const PlayerMovement& p, const KickView& view, MatchRandom& random) {
  const KickSituation& k = search.k;
  const MoveSituation& s = view.around;
  const FootOrder strong = k.right_footed ? FootOrder::right_left : FootOrder::left_right;
  const float turn = std::fabs(k.turn), rate = s.match.rate;
  if (k.squeezed || k.opponent_to_ball < 0.5f) return {};
  if (s.match.phase == 3 && s.match.restart == 1) return {k.turn > 30.0f ? FootOrder::right_left : k.turn < -30.0f ? FootOrder::left_right : strong};
  if (!k.ball_moves && turn < 20.0f && std::fabs(k.ball_side.x) > 0.5f) return {k.ball_side.x > 0.0f ? FootOrder::left_right : FootOrder::right_left};
  if (turn < 20.0f && (view.weak_foot_use != 3 || !search.bends_in()) && s.ball.point(0).position.y <= 0.5f && std::fabs(kmh_from(1.0f, rate) * s.ball.step(1, rate).y) <= 10.0f) {
    Vec3 ahead = p.position;
    go(ahead, p.facing, 1.0f);
    const Crossing met = crossing(s.ball.point(0).position, s.ball.point(static_cast<int32_t>(rate) / 2).position, ahead, 1.0f);
    if (met.first != -1.0f || met.second != -1.0f) return {strong, true};
  }
  if ((turn <= 100.0f || view.weak_foot_use == 0) && (!k.ball_moves || turn <= 20.0f) && !random.chance(33 * view.weak_foot_use)) return {strong};
  return {};
}

// He dribbles and is about to touch the ball anyway, on his way round to where the kick goes: then he waits.
bool waits_for_touch(const KickSituation& k, const PlayerMovement& p, const KickView& view) {
  const MoveSituation& s = view.around;
  if (!in(s.action, 4, 7) || k.wish == KickWish::clearance || !(k.opponent_to_ball > 5.0f) || view.touch_frame == 0) return false;
  const int32_t early = std::max(static_cast<int32_t>(s.match.rate) / 10, 1);
  return view.touch_frame - early < s.clip_frames && s.clip_frames < view.touch_frame && std::fabs(k.turn) > 110.0f && std::fabs(k.turn) - 45.0f > angle(p.way, direction(p.position, k.aim));
}

// A clearance that fits nowhere may go into another direction.
void clear_anywhere(KickSituation& k, KickFit& found, const PlayerMovement& p, const KickView& view, MatchRandom& random) {
  using Try = KickSearch::Try;
  const auto aimed = [&](float heading, float metres) {
    KickSearch other(k, found, p, view, random);
    other.k.exact_frame = true;
    other.k.aim = p.position;
    go(other.k.aim, heading, metres);
    other.k.direction = direction(p.position, other.k.aim);
    other.k.turn = math::turn(p.facing, other.k.direction);
    return other;
  };
  const float side = k.turn >= 0.0f ? 1.0f : -1.0f;
  for (const float off : {side * -30.0f, side * 30.0f, side * -60.0f, side * 60.0f}) {
    KickSearch other = aimed(math::wrapped_degrees(k.direction + off), 35.0f);
    if (!other.clearance()) {
      found.air_tried = false;
      if (!other.ball_in_air()) continue;
    }
    k = other.k;
    break;
  }
  if (found.type != kNoKick) return;
  const float with_ball = math::turn(p.facing, math::direction_degrees(view.around.ball.step(1, view.around.match.rate))) * 0.8f;
  KickSearch other = aimed(math::wrapped_degrees(p.facing + limited(with_ball, -90.0f, 90.0f)), 60.0f);
  if (!(k.ball_kmh_relative > 30.0f)) return;
  const bool aside = std::fabs(k.ball_way_side) <= 135.0f;
  const KickFoot foot = aside ? only(k.ball_way_side <= 0.0f) : KickFoot::right;
  if (!other.fits(aside ? 12 : 10, foot, Try::plain)) other.fits(aside ? 13 : 11, foot, Try::plain);
}

}  // namespace

// 0x1408364D0
KickFit choose_kick(KickSituation& situation, const PlayerMovement& motion, const KickView& view, MatchRandom& random) {
  KickFit found;
  if (waits_for_touch(situation, motion, view)) return found;
  KickSearch search(situation, found, motion, view, random);
  KickSituation& k = search.k;
  const KickFoot given = k.foot;
  const Order order = order_of(search, motion, view, random);

  // Twice: the second time he does not go to the ball first any more.
  bool at_once = false, over = false;
  for (int32_t round = 0; round < 2; ++round) {
    for (int32_t n = 0; n < 2 && !(order.stops && n == 1 && found.keeps_up); ++n) {
      if (round == 1) {
        if (k.runs_up) {
          if (k.ball_moves) k.may_begin = true;
          else if (!one_of(found.reason, {kTooClose, kTooFast, kSidewaysTooClose, kSidewaysTooFast, 16})) break;
          k.runs_up = false, at_once = true;
        } else if (!at_once) {
          break;
        }
      }
      if (!k.runs_up && !k.may_begin) continue;
      if (order.feet == FootOrder::as_given) {
        if (n == 1) break;
      } else {
        const bool left = (order.feet == FootOrder::left_right) == (n == 0);
        if (given == only(!left)) continue;
        if (n == 1 && !k.ball_moves && k.opponent_to_ball > 2.5f && std::fabs(k.turn) < 20.0f && found.reason == kTooSlow) continue;
        k.foot = only(left);
      }
      if (found.reason == 0) continue;
      if (view.around.action == 18) search.after_feint();
      if (found.reason == 0) continue;
      over = k.action == kAirPass ? search.lofted_pass() : k.action == kGroundPass ? search.ground_pass() : k.action == kShot && search.shot();
      if (over) break;
    }
  }
  k.foot = given;
  if (!k.as_aimed && found.type == kNoKick && k.wish == KickWish::clearance && std::fabs(k.turn) >= 45.0f && !is_open_play_kick(view.around.action) && k.ball_moves) clear_anywhere(k, found, motion, view, random);
  situation = k;
  return found;
}

}  // namespace pes::match
