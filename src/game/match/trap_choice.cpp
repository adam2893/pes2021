#include "match/trap_choice.h"

#include <algorithm>
#include <cmath>

#include "match/body_height.h"
#include "match/player_move_rules.h"
#include "match/section_reader.h"
#include "match/trap_rules.h"
#include "math/ramp.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
TrapConstants decode_trap_constants(std::span<const uint8_t> section) {
  TrapConstants c;
  SectionReader root(section);
  SectionReader release = root.part();
  release.read(c.release.after_touch);
  release.part().read_flags(c.release.feet, c.release.shins, c.release.thighs);
  SectionReader fades = root.part(), leaving = root.part();
  fades.read(c.fade), fades.read(c.fade_share), fades.read(c.fixed_fade);
  leaving.read(c.leaving.from_touch), leaving.read(c.leaving.kicks), leaving.read(c.leaving.others), leaving.read(c.leaving.applies);
  root.skip(1);
  TrapConstants::Touch& touch = c.after_touch;
  root.read(touch.control), root.read(touch.weak_foot_loss);
  SectionReader after = root.part();
  after.read(touch.later);
  SectionReader lengths = after.part(), single = after.part(), asked_long = after.part();
  for (TrapConstants::Touch::ByPace* l : {&touch.sprinting, &touch.walking}) lengths.read(l->runs_on), lengths.read(l->stays), lengths.read(l->goes_on);
  lengths.read(touch.running.stays), lengths.read(touch.running.goes_on), lengths.read(touch.running.runs_on);
  single.read(touch.single.asked_long), single.read(touch.single.asked_runs_on), single.read(touch.single.metres), single.skip(2), single.read(touch.single.applies);
  const auto factor = [](SectionReader from, TrapConstants::Touch::Factor& to) { from.read(to.most), from.read(to.least), from.read(to.share); };
  factor(asked_long, touch.asked_long);
  after.skip(2);
  SectionReader chasing = after.part();
  chasing.read(touch.chasing.runs_on), chasing.read(touch.chasing.stays), chasing.read(touch.chasing.goes_on);
  after.skip(1);
  factor(after.part(), touch.asked_runs_on);
  SectionReader sides = root.part();
  sides.read_flags(c.wide_sides, c.strict_sides);
  SectionReader rebound = root.part();
  rebound.read(c.rebound.seconds), rebound.read(c.rebound.passes_too), rebound.read(c.rebound.running_degrees), rebound.read(c.rebound.degrees), rebound.read(c.rebound.applies);
  SectionReader jumping = root.part();
  jumping.part().read(c.leaves_jump);
  root.skip(1);
  SectionReader going_on = root.part();
  going_on.read(c.going_on.later), going_on.read(c.going_on.latest);
  SectionReader abilities = going_on.part();
  abilities.read(c.going_on.to), abilities.read(c.going_on.from);
  SectionReader reach = root.part(), juggling = root.part();
  reach.read(c.reach_kmh), reach.skip(1), reach.read(c.reaches);
  const auto limits = [](SectionReader from, TrapConstants::JuggleLimits& to) {
    const auto pair = [](SectionReader both, TrapConstants::Limit& best, TrapConstants::Limit& worst) {
      for (TrapConstants::Limit* l : {&best, &worst}) {
        SectionReader one = both.part();
        one.read(l->kmh), one.read(l->seconds);
      }
    };
    pair(from.part(), to.high_best, to.high_worst), pair(from.part(), to.low_best, to.low_worst);
    from.read(to.applies);
  };
  juggling.read(c.juggle_seconds);
  limits(juggling.part(), c.after_deflection), limits(juggling.part(), c.after_opponent);
  juggling.read(c.always_reaches);
  limits(juggling.part(), c.after_mate);
  juggling.read(c.judges_juggling);
  root.read(c.low_ball);
  root.skip(2);
  SectionReader waiting = root.part();
  waiting.read(c.waiting.after_others), waiting.skip(1), waiting.read(c.waiting.after_mate), waiting.read(c.waiting.after_shot), waiting.read(c.waiting.after_fast_shot);
  root.skip(1);
  SectionReader skipped = root.part();
  skipped.read(c.most_skipped), skipped.read(c.short_skipped);
  return c;
}

float TrapRules::play_speed_extra(const Runner& runner) {
  const int32_t tired = runner.short_energy <= 20 ? runner.short_energy - 20 : 0;
  const float share = math::ramp_up(static_cast<float>(runner.acceleration + tired), 40.0f, 99.0f);
  return share * share * 0.1f + faster_when_small(runner.body);
}
int32_t TrapRules::soonest(const Runner& runner, float rate) { return frames_at(20.0f, play_speed_extra(runner) + kUsualSpeed, rate); }

float TrapRules::ball_kmh(int32_t match_frames) const {
  const Vec3 step = ball_at(match_frames + 1) - ball_at(match_frames);
  return kmh_from(std::sqrt(squared(step)), rate());
}

// The point of the path nearest to a place: between two bounces by halving, then the best of the parts.
int32_t TrapRules::nearest_frame(const Vec3& place) const {
  const auto far = [&](int32_t i) { return level_squared(ball_at(i), place); };
  const auto within = [&](int32_t from, int32_t to) {            // 0x140A54770
    const int32_t last = to - 1;
    int32_t part = (to - from) / 2 + (to - from) % 2, at = std::min(part + from, last);
    while (part != 1) {
      const bool ahead = far(at) > far(at + 1);
      part = part % 2 + part / 2;
      at = ahead ? std::min(part + at, last) : std::max(at - part, from);
    }
    if (far(at) > far(at + 1)) return at + 1;
    return at > from && far(at) > far(at - 1) ? at - 1 : at;
  };
  constexpr int32_t kLast = BallPath::kPoints - 1;
  int32_t from = 0, best = -1;
  while (from < kLast) {                                         // 0x140A54910
    const auto& bounces = s.ball.bounces.frames;
    const auto next = std::find_if(bounces.begin(), bounces.end(), [&](int32_t f) { return f > from; });
    const int32_t to = next == bounces.end() ? kLast : *next, found = within(from, to);
    if (best < 0 || far(best) > far(found)) best = found;
    from = to + 1;
  }
  return best;
}

int32_t TrapRules::pace() const {
  const float side = std::fabs(math::turn(p.facing, math::direction_degrees(last_step())));
  const bool moves = one_of(s.action, {2, 3}), stands = view.gait == 1 || view.gait == 5;
  if (s.action == 4) return view.dribble_class < 2 || view.dribble_class > 4 || s.kmh < 11.0f ? 0 : s.kmh > 22.0f ? 4 : 3;
  if (side >= 130.0f) return 0;
  if (side >= 45.0f) return moves ? !stands && s.kmh > 13.5f : s.kmh >= 13.5f;
  const float ahead = kmh_ahead();
  if (ahead < 16.0f) {
    if (!moves && s.action != 21) return ahead < 5.0f ? 0 : ahead >= 11.0f ? 3 : 2;
    return view.gait == 1 || (view.gait == 5 && ahead < 13.5f) || ahead <= 8.0f ? 0 : ahead >= 13.5f ? 3 : 2;
  }
  if (ahead > 22.0f) return 4;
  return moves && view.gait == 1 ? 0 : 3;
}

int32_t TrapRules::height_class(float metres) const {
  switch (body_part(metres, body())) {
    case 0: case 1: return 1;
    case 2: case 3: return 2;
    case 4: return 3;
    case 5: return metres * body() > 1.1f ? 4 : 3;
    case 6: return 4;
    case 7: case 8: return 5;
    default: return 6;
  }
}

bool TrapRules::ball_is_ahead(int32_t touch) const {
  const Vec3 now = ball_at(0);
  const float side = std::fabs(math::turn(p.facing, direction(p.position, now))), then = std::fabs(math::turn(p.facing, direction(p.position, ball_at(touch + 1))));
  if (touch == 0) return side <= 60.0f;
  const float far = square(p.position.y - now.y) + square(p.position.x - now.x) + square(p.position.z - now.z);
  return side <= 55.0f || (side <= 85.0f && then <= 60.0f && far >= 0.48999998f);
}

int32_t TrapRules::ball_position(int32_t touch) const {
  const Vec3 now = ball_at(0);
  const float to_ball = math::turn(p.facing, direction(p.position, now)), flies = math::turn(p.facing, direction(now, ball_at(touch + 1)));
  const bool ahead = ball_is_ahead(touch);
  const float across = std::fabs(flies);
  if (across > (ahead ? 50.0f : 35.0f)) {
    if (across > 130.0f) return std::fabs(to_ball) > 5.0f ? to_ball >= 0.0f : flies >= 0.0f;
    return (flies < 0.0f) + 2;
  }
  if (!ahead) {
    const auto beside = [&](float turn) {
      const Vec3 off = math::turned({0.0f, 0.0f, 0.4f}, p.facing + turn);
      return Vec3{p.position.x + off.x, 0.0f, p.position.z + off.z};
    };
    const Vec3 later = ball_at(std::min(static_cast<int32_t>(rate()) * touch, BallPath::kPoints - 1));
    if (cross({now.x, 0.0f, now.z}, {later.x, 0.0f, later.z}, beside(-90.0f), beside(90.0f))) return 4;
  }
  return (to_ball >= 0.0f) + 5;
}

BallComes TrapRules::ball_comes(int32_t pace, float facing, int32_t touch, int32_t position) const {
  using enum BallComes;
  int32_t at = touch + 1 == BallPath::kPoints ? touch : touch + 1, bounce = 0;
  for (size_t i = 0; i < 3 && bounce == 0; ++i) bounce = s.ball.bounces.frames[i];
  if (bounce && bounce < at && at - bounce < static_cast<int32_t>(rate() * 0.5f)) at = bounce;
  const float way = direction(ball_at(0), ball_at(at));
  const Vec3 step = ball_step(at), own = last_step(), relative = step - own;
  const float kmh = kmh_from(1.0f, rate()) * std::sqrt(step.y * step.y + step.x * step.x + step.z * step.z);
  const auto slower = [&](const Vec3& v, float limit) { return square(per_frame(limit, rate())) > squared(v); };
  const auto side_of = [](float turn) { return turn > 0.0f ? to_side_9 : to_side_7; };

  if (pace <= 1) {
    if (slower(step, 8.0f) || slower(relative, 5.0f)) return kmh >= 44.0f ? ahead : slow;
    const float side = math::turn(math::wrapped_degrees(facing), wrapped_sum(way, 180.0f)), off = std::fabs(side);
    if (off < 65.0f || off > 170.0f) return kmh >= 22.0f || bounce ? ahead : slow;
    if (one_of(position, {0, 2, 5})) return to_side_7;
    if (one_of(position, {1, 3, 6})) return to_side_9;
    return side_of(side);
  }
  const float off = std::fabs(math::turn(math::wrapped_degrees(facing), wrapped_sum(way, 180.0f)));
  const float limit = off > 75.0f && off < 105.0f ? 16.0f : 22.0f;
  if (std::fabs(seen(step).x) <= per_frame(11.0f, rate()) && kmh < limit) return slow;
  if (position == 2 || position == 3) {
    if (squared(relative) <= square(per_frame(16.0f, rate()))) return slow;
    return math::turn(math::wrapped_degrees(facing), way) < 0.0f ? to_side_9 : to_side_7;
  }
  if (position < 4 || position > 6) return ahead;
  if (squared(step) > squared(own) && squared(own - step) > square(per_frame(22.0f, rate()))) {
    if (position == 4) return side_of(math::turn(p.facing, direction(p.position, ball_at(nearest_frame(p.position)))));
    const float beside = math::turn(math::direction_degrees(own), way);
    if (std::fabs(beside) >= 5.0f) return beside < 0.0f ? to_side_9 : to_side_7;
    return position == 6 ? to_side_9 : to_side_7;
  }
  Vec3 along{own.x, 0.0f, own.z};
  if (const float length = std::sqrt(own.x * own.x + own.z * own.z); length != 0.0f) along = {own.x / length, 0.0f, own.z / length};
  const auto part = [&](const Vec3& v) { return kmh_from(v.x * along.x + v.y * along.y + v.z * along.z, rate()); };
  if (ball_peaks_above(0.5f) || (part(step) >= 16.0f && std::fabs(part(relative)) >= 5.0f)) return position == 5 ? to_side_7 : position == 6 ? to_side_9 : slow;
  return slow;
}

TrapChoice::Opponent TrapRules::opponent(const Vec3& ball) const {
  TrapChoice::Opponent o;
  const int32_t player = nearest_opponent();
  if (player > 21) return o;
  const MoveNeighbour& other = s.players[static_cast<size_t>(player)];
  const Vec3 way = other.position - ball;
  o.player = player, o.position = other.position;
  o.distance = std::sqrt(way.x * way.x + way.z * way.z);
  const float to_him = math::direction_degrees(way);
  o.side = math::wrapped_degrees(math::wrapped_degrees(to_him) - p.facing);
  o.facing = math::turn(wrapped_sum(to_him, 180.0f), other.facing);
  o.own_side = math::turn(p.facing, direction(p.position, other.position));
  Vec3 unit = way;
  if (const float length = std::sqrt(way.y * way.y + way.x * way.x + way.z * way.z); length != 0.0f) unit.x = way.x / length, unit.z = way.z / length;
  const Vec3 step = other.expected_step(rate());
  const float closing = 28.0f - rate() * -60.0f * 60.0f / 1000.0f * (unit.z * step.z + unit.x * step.x);
  o.seconds = o.distance / 7.7777781f;
  if (closing > 0.0f) o.seconds = closing * 0.001f + o.seconds;
  return o;
}

bool TrapRules::may_juggle(float since_touch) const {
  const TrapConstants& c = view.constants;
  if (!c.judges_juggling) return true;
  const int32_t by = s.match.touch_player, team = by <= 21 ? by / 11 : 2;
  const TrapConstants::JuggleLimits* limits = nullptr;
  if (c.after_deflection.applies && s.match.touch_kind >= 9 && s.match.touch_kind <= 14) limits = &c.after_deflection;
  else if (c.after_mate.applies && team == s.player / 11) limits = &c.after_mate;
  else if (c.after_opponent.applies && team != s.player / 11) limits = &c.after_opponent;
  if (!limits || since_touch < 0.0f) return true;
  const bool high = ball_peaks_above(kBodyHeights[1] * body());
  const TrapConstants::Limit &best = high ? limits->high_best : limits->low_best, &worst = high ? limits->high_worst : limits->low_worst;
  const float share = math::ramp_up(view.tight_possession, 40.0f, 99.0f);
  if (square(((best.kmh - worst.kmh) * share + worst.kmh) * 0.27777779f) > squared(s.match.ball_velocity)) return true;
  return since_touch > (best.seconds - worst.seconds) * share + worst.seconds;
}

bool TrapRules::chips_from_wing() const {
  if (!skill(4) || !skill(16) || !skill(21) || view.weak_foot_use >= 3 || !ball_peaks_above(2.5f)) return false;
  if (s.match.pitch.goal_area_half_width > std::fabs(p.position.z)) return false;
  return std::fabs(math::turn(p.position.z > 0.0f ? 180.0f : 0.0f, p.facing)) <= 90.0f;
}

float TrapRules::turn_through(const TrapChoice& c, float way) const {
  if (c.comes != BallComes::ahead && c.comes != BallComes::to_side_7 && c.comes != BallComes::to_side_9) return c.wanted_turn;
  return math::turn(wrapped_sum(c.facing, c.ball_side), way) + c.ball_side;
}

int32_t TrapRules::column_of(const TrapChoice& c) const {
  if (c.comes == BallComes::to_side_7 && c.pace == 0) return turn_class(turn_between(c.ball_side + 90.0f, c.wanted_turn));
  if (c.comes == BallComes::to_side_9 && c.pace == 0) return turn_class(turn_between(c.ball_side - 90.0f, c.wanted_turn));
  if (c.comes != BallComes::ahead) return turn_class(c.wanted_turn);
  if (std::fabs(c.turn_through) <= 180.0f) return turn_class(c.turn_through);
  const float turn = c.wanted_turn - c.ball_side;
  return turn_class(turn > 180.0f ? turn - 360.0f : turn < -180.0f ? turn + 360.0f : turn);
}

void TrapRules::turn_to(TrapChoice& c, float turn) const {
  c.wanted_turn = turn;
  c.turn_through = turn_through(c, wrapped_sum(c.facing, turn));
  c.column = column_of(c);
}

void TrapRules::adjust_ahead(TrapChoice& c) const {
  if (c.pace_after == 0 && ball_kmh(1) < 22.0f) c.height = 1;
  if (c.pace == 1) c.pace = 0;
  else if (c.pace == 4 && c.pace_after == 2 && (c.column < 6 || c.column > 11)) c.pace_after = 0;
  else if (c.pace == 0 && c.pace_after != 2 && s.action != 7 && !c.opponent.near(1.2f) && chips_from_wing()) c.pace_after = 0, c.wanted_turn = 0, c.column = turn_class(0);
  if (c.height != 1 && (c.pace == 0 || c.pace == 3) && c.pace_after == 2) c.pace_after = 1;
}

void TrapRules::adjust_across(TrapChoice& c, float side) const {
  if (c.pace >= 2 && c.pace <= 4 && !c.settled && c.pace_after == 0) c.pace_after = 1;
  if (c.pace == 4 && c.pace_after == 2 && c.wanted_turn * side > 22.5f && c.wanted_turn * side < 67.5f) c.wanted_turn = 22.5f * side, c.column = side > 0.0f ? 10 : 7;
}

void TrapRules::adjust_slow(TrapChoice& c) const {
  if (c.pace == 1) c.pace = 0;
  if (c.pace == 0 && c.height > 2) c.height = 2;
  if (c.height != 1 && (c.pace == 0 || c.pace == 3) && c.pace_after == 2) c.pace_after = 1;
  if (c.pace == 4 && c.pace_after == 2) {
    const float turn = c.wanted_turn;
    if ((turn > -90.0f && turn < -45.0f) || (turn > 45.0f && turn < 90.0f)) c.wanted_turn = turn < 0.0f ? -45.0f : 45.0f, c.column = turn_class(c.wanted_turn);
    else if (c.column < 4 || c.column > 13) c.pace_after = 0;
  } else if (c.pace == 4 && c.pace_after == 0 && straight(c.column)) {
    c.pace_after = 1;
  }
  if (c.pace_after == 0 && ball_kmh(1) < 22.0f) c.height = 1;
}

void TrapRules::look_at_ball(TrapChoice& c) const {
  c.ball_side = math::turn(p.facing, wrapped_sum(s.match.ball_way, 180.0f));
  c.own_step = seen(last_step());
  const float most = highest_pace(s.runner) * 33.0f;
  c.step_share = s.kmh <= most ? 1.0f : most / s.kmh;
  c.since_touch = static_cast<float>(s.match.frame - s.match.touch_frame) / rate();
  c.may_juggle = may_juggle(c.since_touch), c.own_touch = s.match.touch_player == s.player;
}

TrapChoice TrapRules::fill(const TrapOrder& order) const {
  TrapChoice c;
  c.faster = play_speed_extra();
  const int32_t touch = std::min(frames(20.0f, c.faster + kUsualSpeed), 248);
  const Vec3 ball = ball_at(touch + 1);
  c.pace = pace(), c.pace_after = trap_pace(order.pace_after);
  c.asked_after = c.pace_after, c.runs_on = c.pace_after == 2;
  c.ball_position = ball_position(touch), c.height = std::min(height_class(ball.y), 5);
  c.comes = ball_comes(c.pace, p.facing, touch, c.ball_position);
  c.facing = p.facing, c.aim = order.aim, c.left = view.left_footed;
  c.stops = order.stops, c.settled = order.settled, c.steady = order.steady, c.aimed = order.aimed;
  c.ball_kmh = kmh_from(1.0f, rate()) * std::sqrt(squared(ball_step(touch + 1)));
  look_at_ball(c);
  c.wanted_turn = math::turn(p.facing, order.aim), c.turn_through = turn_through(c, order.aim), c.column = column_of(c);
  c.opponent = opponent(ball);
  adjust(c);
  return c;
}

void TrapRules::adjust(TrapChoice& c) const {
  switch (c.comes) {
    case BallComes::ahead: return adjust_ahead(c);
    case BallComes::to_side_7: return adjust_across(c, 1.0f);
    case BallComes::to_side_9: return adjust_across(c, -1.0f);
    case BallComes::slow: return adjust_slow(c);
    default: return;
  }
}

}  // namespace pes::match
