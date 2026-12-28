#include "match/kick_situation.h"

#include <algorithm>
#include <cmath>

#include "match/ball_contacts.h"
#include "match/body_height.h"
#include "match/kick_choice.h"
#include "match/player_move_rules.h"
#include "math/ramp.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
namespace {
using math::ramp_down;
using math::ramp_up;

float root(float v) { return std::sqrt(v); }
float in_kmh(float v, float rate) { return kmh_from(1.0f, rate) * v; }
float against(float degrees) { return math::wrapped_degrees(degrees * -1.0f); }  // 0x140581CE0: the turn back

// Metres of the kick: the user's own length and the way to the receiver, mixed by how much help he has.
float helped_length(float distance, float gauge, float ability, int32_t help, const std::array<float, 4>& strong, const std::array<float, 4>& weak, float ability_adds, float threshold) {
  const auto level = static_cast<size_t>(help);
  const float own = own_length_share(help, distance, gauge, ramp_up(ability, 40.0f, 99.0f), {gauge > distance ? strong[level] : weak[level], ability_adds, threshold});
  return (1.0f - own) * distance + own * gauge;
}

// Nobody stands or runs in the way of a shot.
bool nobody_in_the_way(const KickSituation& k, const PlayerMovement& p, const MoveSituation& s, const Vec3& start, float reach) {
  int32_t seen = 0;
  for (const MoveOpponent& o : s.opponents) {
    if (seen++ >= 5) break;
    if (o.player > 21) continue;
    if (o.distance_squared > 625.0f || o.distance_squared > k.distance * k.distance) break;
    const MoveNeighbour& other = s.players[static_cast<size_t>(o.player)];
    if (level_squared(start, other.position) < 6.25f) return false;
    if (std::fabs(turn_between(k.direction, o.way)) > 20.0f) continue;
    const auto later = static_cast<float>(2 * static_cast<int32_t>(s.match.rate) / 3);
    const Vec3 then{later * other.step.x + other.position.x, later * other.step.y + other.position.y, later * other.step.z + other.position.z};
    const Crossing met = crossing(other.position, then, p.position, reach);
    if ((met.first > 0.0f && met.first < 1.0f) || (met.second > 0.0f && met.second < 1.0f)) return false;
  }
  return true;
}
}  // namespace

KickWish kick_wish(int32_t action, int32_t aim_kind, const KickCommand& c) {
  switch (action) {
    case kAirPass: return aim_kind == kAimClearance ? KickWish::clearance : c.loft == 0 ? KickWish::low_cross : c.high() ? KickWish::high : KickWish::lofted;
    case kGroundPass: return c.through_air() ? KickWish::through_air : c.turned ? KickWish::turned_pass : aim_kind == kAimThroughPass ? KickWish::through_pass : KickWish::pass;
    case kShot: return c.through == 1 ? KickWish::controlled_shot : c.through == 2 ? KickWish::chip_shot : KickWish::shot;
    default: return KickWish::unknown;
  }
}

Vec3 seen_by(const PlayerMovement& p, const Vec3& place, float seconds, float rate) {
  const Vec3 step = p.position - p.position_before;
  const float frames = rate * seconds;
  return math::turned({place.x - (frames * step.x + p.position.x), place.y - (frames * step.y + p.position.y), place.z - (frames * step.z + p.position.z)}, against(p.facing));
}

bool kicks_in_run(const PlayerMovement& p, const KickView& view, std::optional<float> look_turn) {
  Vec3 step = p.position - p.position_before;
  if (view.glide_extra && view.around.action != 7) step = step - *view.glide_extra;
  float least = !look_turn ? 12.0f : std::fabs(*look_turn) >= 60.0f ? 16.0f : 11.0f;
  if (view.dribbles_past_early) least = 20.0f;
  return least < in_kmh(math::turned(step, against(p.facing)).z, view.around.match.rate);
}

KickSituation judge_kick(const KickOrder& order, const PlayerMovement& p, const KickView& view, MatchRandom& random) {
  const MoveSituation& s = view.around;
  const MoveMatch& match = s.match;
  const KickCommand& c = order.command;
  const float rate = match.rate;
  const auto ball = [&](int32_t i) { return s.ball.point(i).position; };
  const auto frames = [&](float of_60) { return frames_of(of_60, rate); };
  const Vec3 step = p.position - p.position_before;
  const bool in_kick = is_open_play_kick(s.action), shot = order.action == kShot;

  KickSituation k;
  k.action = order.action;
  k.wish = kick_wish(order.action, order.aim_kind, c);
  k.cross = order.aim_kind == kAimCross;
  if (k.cross) k.low_cross = c.wish.low_cross;
  k.with_backspin = c.wish.with_backspin, k.clears_opponent = c.wish.clears_opponent;
  k.attacks = s.attack_side < 0.0f ? -1 : 1;
  if (k.wish == KickWish::turned_pass) k.look_turn = std::clamp(turn_between(p.facing, direction(p.position, order.look_at)), -135.0f, 135.0f);
  k.in_run = kicks_in_run(p, view, k.wish == KickWish::turned_pass ? std::optional(k.look_turn) : std::nullopt);

  // Where the ball will be, and where the kick goes.
  k.aim = c.wish.note.aim;
  int32_t ahead = frames(18.0f);
  if (in_kick && view.touch_ahead) ahead = *view.touch_ahead;
  else if (!shot && level_squared(p.position, k.aim) < 100.0f) ahead = frames(14.0f);
  if (k.aim.y < 0.0f) {
    k.aim = p.position;
    go(k.aim, math::wrapped_degrees(c.direction), 30.0f);
  } else if (!on_pitch(c.wish.receiver) && !k.cross) {
    if (order.action == kGroundPass && !c.chip) k.aim = gauge_point(p.position, c.power, c.direction, view.ground);
    else if (order.action == kAirPass && k.wish != KickWish::clearance) k.aim = lofted_gauge(p.position, c.power, c.direction, view.lofted);
  }
  if (shot && c.as_aimed) k.aim = lofted_gauge(p.position, c.power, c.direction, view.lofted);
  k.power = c.power;
  k.may_begin = in_kick || k.power > 0.75f || std::fabs(k.power - view.power_before) < 0.001f;
  k.ball = ball(ahead + 1);
  k.ball_side = seen_by(p, k.ball, 0.0f, rate);
  const auto speed_at = [&](int32_t i) {
    const Vec3 v = i == 0 ? s.ball.step(0, 1.0f) : ball(i + 1) - ball(i);
    return i == 0 ? in_kmh(root(v.y * v.y + v.x * v.x + v.z * v.z) / rate, rate) : in_kmh(root(v.z * v.z + v.x * v.x), rate);
  };
  const Vec3 now = s.ball.step(0, rate);
  const auto against_him = [&](int32_t i) {
    const Vec3 v = s.ball.step(i, rate) - step;
    return in_kmh(root(v.y * v.y + v.x * v.x + v.z * v.z), rate);
  };
  k.ball_kmh = speed_at(0), k.ball_kmh_relative = in_kmh(root(now.z * now.z + now.x * now.x), rate);
  k.ball_kmh_at_touch = speed_at(ahead + 1), k.ball_kmh_relative_at_touch = against_him(ahead + 1);
  k.ball_way = math::direction_degrees(now);
  k.distance = root(level_squared(k.ball, k.aim));
  k.to_ball = math::wrapped_degrees(direction(ball(0), p.position) + 180.0f);
  k.to_ball_side = math::turn(p.facing, k.to_ball);
  k.ball_way_side = math::turn(p.facing, k.ball_way);
  k.as_aimed = c.as_aimed, k.chip = c.chip;
  if (view.help.by_user) {
    const auto level = [&](int32_t tuned) { return help_level(view.help, c, c.wish.receiver, tuned); };
    if (view.ground.gauge_manual_test && (k.wish == KickWish::pass || k.wish == KickWish::turned_pass)) {
      const GroundPassConstants& g = view.ground;
      k.distance = helped_length(k.distance, root(level_squared(gauge_point(ball(1), k.power, c.direction, g), ball(1))), view.abilities.low_pass, level(g.assist_level), g.manual_rate_strong,
                                 g.manual_rate_weak, g.manual_para_max_add, g.manual_threshold);
    } else if (view.lofted.gauge_manual_test && !k.cross && (k.wish == KickWish::lofted || k.wish == KickWish::high)) {
      const LoftedPassConstants& l = view.lofted;
      const int32_t help = level(l.assist_level);
      const bool full = help <= 2 && k.power >= 0.95f;
      k.distance = helped_length(k.distance, root(level_squared(lofted_gauge(ball(1), k.power, c.direction, l), ball(1))), view.abilities.lofted_pass, help, full ? l.manual_rate_max : l.manual_rate_strong,
                                 full ? l.manual_rate_max : l.manual_rate_weak, l.manual_para_max_add, l.manual_threshold);
    }
  }
  k.direction = direction(k.ball, k.aim);
  k.turn = math::turn(p.facing, k.direction);
  if (k.wish == KickWish::turned_pass) {
    const float sign = k.turn >= 0.0f ? 1.0f : -1.0f;
    const auto eighth = [&](float turn) { return static_cast<int32_t>((sign * 22.5f + turn) / 45.0f); };
    if (eighth(std::clamp(k.turn, -90.0f, 90.0f)) == eighth(k.look_turn)) k.look_turn += k.turn <= k.look_turn ? 45.0f : -45.0f;
  }
  if (c.chip && order.action == kGroundPass) k.distance *= 1.5f;

  k.right_footed = !view.abilities.left_footed;
  k.foot = k.right_footed ? KickFoot::right_first : KickFoot::left_first;
  const float across = std::fabs(math::turn(direction(p.position, ball(0)), k.ball_way));
  const float too_fast = ramp_down(across, 90.0f, 135.0f) * 100.0f * 6.0f / 100.0f + 22.0f;
  if (k.ball_kmh_at_touch > too_fast) {
    k.ball_moves = true;
  } else {
    const Vec3 v = step - s.ball.step(1, rate);
    k.ball_moves = in_kmh(root(v.z * v.z + v.x * v.x), rate) > too_fast;
  }
  if (!k.ball_moves && std::fabs(k.turn) < 10.0f && std::fabs(k.ball_side.x) < 0.15f) k.foot = only(!k.right_footed);
  if (shot) {
    k.flicks = k.distance < 15.0f && !view.singled_out && (view.abilities.has(Skill::Heading) || view.abilities.heading - 10 > view.abilities.finishing);
    k.way_free = (!k.ball_moves || level_squared(p.position, s.players[static_cast<size_t>(s.player)].position) <= 1.0f) && nobody_in_the_way(k, p, s, p.position, 2.5f);
  }
  k.kmh = s.kmh;
  k.own_step = math::turned(step, against(p.facing));

  // May he go to the ball first?
  const auto third = ball(static_cast<int32_t>(rate) / 3 + 1);
  const Vec3 then = ball(ahead + 1);
  if (in_kick) {
    if (view.runs_up) k.runs_up = true, k.run_up_facing = view.run_up_facing;
  } else if (k.wish == KickWish::clearance) {
    k.may_begin = true;
  } else {
    bool at_once;
    if (shot && std::fabs(then.x) > match.pitch.penalty_area_x && match.pitch.penalty_area_half_width > std::fabs(then.z)) {
      const ShotGauge gauge{false, view.keeper_distance, view.abilities.has(Skill::LongRangeDrive), view.abilities.kicking_power};
      const float kmh = shot_gauge(view.shot, gauge, third, static_cast<float>(k.attacks) * match.pitch.goal.line, k.power);
      at_once = kmh > 60.0f || k.ball_moves;
    } else {
      at_once = (match.phase == 3 && match.restart == 1) || std::fabs(third.x) > match.pitch.goal.line || std::fabs(third.z) > match.pitch.half_width ||
                (ball(0).y > 3.0f && third.y > 1.5f && k.ball_kmh >= 1.0f && k.ball_kmh_relative / k.ball_kmh < 0.7f);
      if (!at_once && in_kmh(k.own_step.z, rate) >= -5.0f) k.runs_up = true;
      else at_once = at_once || k.ball_moves;
    }
    if (at_once) k.may_begin = true;
  }

  // The opponent who will be nearest to the ball.
  float nearest = 50.0f;
  for (size_t i = 0; i < 3; ++i) {
    const MoveOpponent& o = s.opponents[i];
    if (o.player > 21 || o.down) continue;
    const MoveNeighbour& other = s.players[static_cast<size_t>(o.player)];
    const auto later = static_cast<float>(ahead);
    const Vec3 place{later * other.step.x + other.position.x, later * other.step.y + other.position.y, later * other.step.z + other.position.z};
    const float squared = level_squared(k.ball, place);
    if (!(nearest * nearest > squared)) continue;
    k.opponent = o.player;
    k.opponent_distance = root(o.distance_squared);
    k.opponent_way = math::wrapped_degrees(o.way);
    k.opponent_turn = math::turn(p.facing, k.opponent_way);
    k.opponent_at = other.position;
    k.opponent_side = seen_by(p, other.position, 0.0f, rate);
    k.opponent_step = other.expected_step(rate);
    k.opponent_then = place;
    k.opponent_to_ball = nearest = root(squared);
    k.opponent_facing = other.facing;
  }
  k.opponent_close = k.opponent_to_ball < 2.0f && std::fabs(k.opponent_turn) < 135.0f;
  k.ignores_opponents = order.ignores_opponents, k.dives = order.dives;
  k.owner = match.ball_owner == s.player;
  k.head_low = s.head.y <= kBodyHeights[4] * (s.height / 180.0f);
  k.past = view.dribbles_past;
  Vec3 on = ball(0);
  go(on, k.ball_way, 10.0f);
  const float own_line = static_cast<float>(k.attacks) * match.pitch.goal.line * -1.0f;
  k.ball_to_own_goal = cross(ball(0), on, {own_line, 0.0f, match.pitch.goal.half_width}, {own_line, 0.0f, -match.pitch.goal.half_width});
  k.others_touch_in = view.others_touch_in;
  if (k.ball_moves && std::fabs(k.ball_way_side) < 22.5f) {
    const Vec3 off = math::turned(p.position - ball(0), against(k.ball_way));
    k.ball_passes = std::fabs(off.x) < 1.0f && off.z > 0.0f;
  }

  // How much the kick still has to add to what the ball brings along.
  if (shot) {
    const ShotGauge gauge{k.wish == KickWish::controlled_shot, view.keeper_distance, view.abilities.has(Skill::LongRangeDrive), view.abilities.kicking_power};
    const float kmh = shot_gauge(view.shot, gauge, then, static_cast<float>(k.attacks) * match.pitch.goal.line, k.power);
    const float fast = against_him(0), back = ramp_up(std::fabs(math::turn(k.ball_way, k.direction)), 100.0f, 160.0f);
    k.shot_kmh = k.ball_moves ? std::fmin(kmh - fast * 0.8f / 5.0f * back, (kmh - fast * 0.8f) * 10.0f / (back * 0.5f + 0.5f)) : kmh;
    k.length = k.distance;
    if (k.ball_moves) {
      const float brings = k.ball_kmh_at_touch / 10.0f, more = k.ball_kmh_at_touch * 0.375f - 11.25f;
      k.length = std::fmin(k.distance - std::clamp(brings, 0.0f, 5.0f), (k.distance - (more <= 30.0f ? std::fmax(0.0f, more) : 30.0f)) * 5.0f);
    }
  } else {
    const float distance = k.cross ? c.wish.shot_most_speed * 3.6f / 3.5f : k.distance;
    k.length = distance;
    if (k.ball_moves) {
      const float brings = k.ball_kmh_at_touch / 10.0f, more = k.ball_kmh_at_touch * 0.325f + 2.25f;
      k.length = std::fmin(distance - std::clamp(brings, 0.0f, 5.0f), (distance - (more <= 30.0f ? std::fmax(0.0f, more) : 30.0f)) * 5.0f);
    }
  }
  k.asked_speed = c.wish.asked_speed;
  if (body_part(k.ball.y, s.height / 180.0f) >= 2) k.length *= 0.8f;
  k.receiver = c.wish.receiver;
  k.bend = c.wish.asked_bend == 0 || c.wish.asked_bend == 5 ? view.bend : c.wish.asked_bend;
  if (view.pushed_from) k.pushed = true, k.push_side = math::turn(p.facing, direction(p.position, *view.pushed_from));
  k.squeezed = !k.in_run && std::fabs(k.opponent_turn) > 60.0f && (s.action == 72 || k.pushed || k.opponent_distance < 1.0f);
  k.first_frame = view.first_frame;
  if (k.squeezed) return k;

  // The weaker foot: at once, or only after the stronger one has not found a movement.
  const bool comes_from_front = k.ball_moves && std::fabs(k.ball_way_side) > 150.0f;
  if (s.action == 5) {
    k.weak_foot = true;
  } else if (comes_from_front) {
    k.weak_foot = std::fabs(k.turn) > 100.0f && k.right_footed == (k.turn < 0.0f);
  } else {
    const int32_t use = view.weak_foot_use, rest = (4 - use) * (4 - use);
    const bool natural = (k.turn >= -15.0f || !k.right_footed) && (k.turn <= 15.0f || k.right_footed);
    k.weak_foot = random.chance(natural ? 3 * use * use : rest + 2 * (rest + 25));
  }
  return k;
}

}  // namespace pes::match
