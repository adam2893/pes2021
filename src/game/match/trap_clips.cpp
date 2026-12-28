// Which movements a player may use for a first touch, and which way the ball may come for them. Rules for single clips and rows are the original's, number by number.
#include <algorithm>
#include <cmath>

#include "match/player_move_rules.h"
#include "match/trap_rules.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
namespace {

float once_round(float v) { return v > 360.0f ? v - 360.0f : v < -360.0f ? v + 360.0f : v; }
int32_t team_of(int32_t player) { return player > 10 && player < 22; }

}  // namespace

anim::Choice TrapRules::clip_of(const TrapChoice& c) const {
  if (c.row == TrapChoice::kNoRow) return {};
  anim::Choice clip = animation.choices.at(c.row, c.mirrored ? mirrored_column(c.column) : c.column);
  if (one_of(c.row, {2573, 2575})) clip.mirrored = !clip.mirrored;
  clip.mirrored = clip.mirrored != c.mirrored;
  return clip;
}

float TrapRules::turn_angle(anim::Choice clip) const { return static_cast<float>(animation.info.turns.at(clip.clip).angle) * (clip.mirrored ? -1.0f : 1.0f); }
float TrapRules::body_angle(anim::Choice clip) const { return (clip.mirrored ? -1.0f : 1.0f) * animation.info.touches.at(clip.clip).body_angle; }

int32_t TrapRules::frames_to_touch(int32_t clip, int32_t skipped, float speed) const {
  return static_cast<int32_t>(rate() / (speed * 60.0f) * static_cast<float>(anim::match_frames(animation.info.touches.at(clip).frame, 1.0f, 60.0f) - skipped));
}

float TrapRules::way_after(const TrapChoice& c, anim::Choice clip) const {
  if (one_of(clip.clip, {1800, 1802, 3613, 3614})) return wrapped_sum(wrapped_sum(c.facing, c.turn), turn_angle(clip));
  return wrapped_sum(c.facing, c.wanted_turn);
}

// Whether a place lies that way, no farther than so many metres; 0x140851F10.
bool TrapRules::lies(const Vec3& place, float way, float within, float metres) const {
  return metres * metres > level_squared(place, p.position) && within > std::fabs(math::turn(way, direction(p.position, place)));
}

// 0x140851FF0
bool TrapRules::opponent_ahead(float seconds) const {
  return std::any_of(s.opponents.begin(), s.opponents.end(), [&](const MoveOpponent& o) {
    return o.player <= 21 && std::fabs(math::turn(p.facing, math::wrapped_degrees(o.way))) <= 45.0f && square(seconds * 7.7777781f) > o.distance_squared;
  });
}

// Movements that take the ball past an opponent who is in this direction from his front (clips 1231 and 1232). The original looks at where the opponent will be.
bool TrapRules::goes_past(const TrapChoice& c, float side) const {
  const int32_t nearest = nearest_opponent();
  if (nearest > 21) return false;
  const MoveNeighbour& other = s.players[static_cast<size_t>(nearest)];
  const float way = wrapped_sum(c.facing, side);
  if (square(per_frame(5.0f, rate())) > squared(other.expected_step(rate()))) return lies(other.position, way, 30.0f, 1.2f);
  const float away = angle(other.way, direction(other.position, p.position));
  if (away > 30.0f) return false;
  const float later = static_cast<float>(static_cast<int32_t>(rate() * 0.33000001f));
  const Vec3 place{later * other.step.x + other.position.x, later * other.step.y + other.position.y, later * other.step.z + other.position.z};
  if (away < 5.0f && level_squared(other.position, place) > level_squared(other.position, p.position)) return 30.0f > std::fabs(math::turn(way, direction(place, other.position)));
  return lies(place, way, 30.0f, 2.0f);
}

bool TrapRules::clip_wants(const TrapChoice& c, anim::Choice clip) const {
  const bool alone = c.opponent.player > 21, juggler = view.number == 1631 || (skill(28) && view.trickster && skill(3));
  const float level = squared(s.ball.velocity);
  switch (clip.clip) {
    case 606: case 612: case 669: case 709: case 3491: {         // 0x140851C70
      const Vec3 to_ball = ball_at(0) - p.position;
      return squared(to_ball) >= 0.047250528f && std::fabs(math::turn(p.facing, math::direction_degrees(to_ball))) < 85.0f;
    }
    case 644: case 645: {
      const float line = s.attack_side < 0.0f ? s.match.pitch.goal.line : -s.match.pitch.goal.line;
      return std::fabs(line - p.position.x) >= 20.0f || alone || c.opponent.seconds >= 2.0f;
    }
    case 676: case 680: case 861: return view.usual_dribbling >= 80;
    case 930: case 931: case 1218: {
      const int32_t nearest = nearest_opponent();
      if (nearest > 21) return true;
      const Vec3& there = s.players[static_cast<size_t>(nearest)].position;
      const float side = math::turn(wrapped_sum(c.facing, c.turn), direction(p.position, there));
      if (135.0f > std::fabs(side)) return true;
      return side < 0.0f ? !(turn_angle(clip) < 0.0f) : !(turn_angle(clip) > 0.0f);
    }
    case 1055: return skill(0) && !alone && 0.5f > c.opponent.seconds;
    case 1231: return goes_past(c, clip.mirrored ? 160.0f : 200.0f);
    case 1232: return c.stops && goes_past(c, clip.mirrored ? 240.0f : 120.0f);
    case 1798: case 1802: return view.usual_possession >= 84 && !c.opponent.near(0.69999999f);
    case 1799: return view.usual_possession >= 84;
    case 1800: return !c.opponent.near(0.5f) && view.usual_possession >= 84 && c.since_touch <= 0.75f;
    case 3298: return c.since_touch <= 1.0f && !c.own_touch && view.steered && level >= 69.444458f;
    case 3347: return !c.opponent.near(0.34999999f) || !(80.0f > std::fabs(math::turn(180.0f, c.opponent.side)));
    case 3377: case 3576: return view.has(Skill::MarseilleTurn);
    case 3392: case 3410: case 3440: return !opponent_ahead(1.0f);
    case 3407: return c.own_touch && s.ball.peak.y <= 0.5f;
    case 3436: return view.usual_possession >= 79;
    case 3513: return view.request_mode != 5;
    case 3579: return view.usual_possession >= 86;
    case 3559: case 3580: case 3587: case 3597: case 3869: case 3870: case 3871: case 3872: case 3873: {
      if (level < 1.9290125f || !c.steady) return false;
      if (c.row == 2642) return true;
      const float most = clip.clip >= 3871 ? 33.75f : 22.5f, off = turn_between(turn_angle(clip), once_round(c.turn_through - c.ball_side));
      if (std::fabs(off) > most) return false;
      if (clip.clip != 3559 && clip.clip != 3869) return true;
      const float side = math::turn(wrapped_sum(s.match.ball_way, 180.0f), c.aim);
      return side < 0.0f ? !clip.mirrored : side > 0.0f ? clip.mirrored : true;
    }
    case 3650: return juggler && level <= 19.753088f;
    case 3959: case 3960: return view.number == 4522 || (skill(28) && view.trickster);
    case 3962: {
      if (view.number == 1631 || view.number == 34908) return true;
      const Vec3& v = s.ball.velocity;
      return skill(32) && (v.x * v.x + v.y * v.y + v.z * v.z >= 123.4568f || skill(28));
    }
    case 3964: return juggler && level <= 60.493832f;
    case 4302: {
      if (!c.aimed || (view.number != 114584 && !(view.has(Skill::MarseilleTurn) && skill(4))) || team_of(s.match.touch_player) != team_of(s.player)) return false;
      if (math::turn(s.attack_side < 0.0f ? 270.0f : 90.0f, c.aim) > 80.0f) return false;  // to one side any angle will do, as in the original
      if (c.asked_after == 0 || std::fabs(math::turn(c.aim, way_after(c, clip))) > 45.0f || c.since_touch > 0.75f) return false;
      return squared(ball_step(frames_to_touch(4302, c.skipped, c.faster + c.play_speed))) >= square(per_frame(18.0f, rate()));
    }
    default: return !is_trap_clip(clip.clip, TrapClipFlag::juggles) || skill(32) || std::fabs(s.ball.velocity.y) <= 4.166667f;
  }
}

bool TrapRules::stride_allows(const TrapChoice& c, anim::Choice clip) const {
  const Vec3& own = c.own_step;
  const float aside = std::fabs(own.x), ahead = std::fabs(own.z);
  switch (clip.clip) {
    case 776: case 3512: return aside > ahead && (clip.mirrored ? -2000.0f / (rate() * 3600.0f) > own.x : own.x > 2000.0f / (rate() * 3600.0f));
    case 3496: {
      const Vec3 step = last_step();
      const float side = math::turn(p.facing, math::direction_degrees(step)) * (clip.mirrored ? 1.0f : -1.0f);
      return side > 45.0f && side < 135.0f && squared(step) > square(per_frame(8.0f, rate()));
    }
    case 3502: case 3503: case 3504: case 3505: case 3506: case 3507:
      return aside > ahead && (clip.mirrored ? own.x > per_frame(5.0f, rate()) : per_frame(-5.0f, rate()) > own.x);
    default: return true;
  }
}

bool TrapRules::opponent_suits(const TrapChoice& c, anim::Choice clip) const {
  const TrapChoice::Opponent& o = c.opponent;
  const float beside = clip.mirrored ? -120.0f : 120.0f;
  switch (clip.clip) {
    case 1219: return o.player <= 21 && o.seconds <= 0.2f && angle(beside, o.side) <= 70.0f;
    case 650: case 651: case 654: case 656: case 658: case 660: case 662: case 731: case 3615: case 3616: case 3617: case 3618: case 3619:
      return o.player <= 21 && o.seconds <= 0.2 && angle(beside, o.side) <= 60.0f;
    case 725: case 726: case 864: case 865: case 866: case 867: case 868: case 869: case 870: case 871: case 3494: case 3517: case 3613: case 3614: case 4312: case 4315:
      return o.player <= 21 && o.seconds <= 0.30000001f && angle(180.0f, o.side) <= 70.0f && std::fabs(o.facing) <= 40.0f && std::fabs(o.own_side) >= 90.0f;
    default: return true;
  }
}

bool TrapRules::row_allows(const TrapChoice& c, anim::Choice clip) const {
  const float level = squared(s.ball.velocity), side = c.ball_side;
  const auto alone_for = [&](float seconds) { return !c.opponent.near(seconds); };
  switch (c.row) {
    case 2526: return clip.mirrored ? !(side > 45.0f) : !(side < -45.0f);
    case 2592: return clip.mirrored ? !(side < -45.0f) : !(side > 45.0f);
    case 2528: case 2608: return view.has(Skill::MarseilleTurn) && view.usual_possession >= 85;
    case 2532: return level <= 37.345684f;
    case 2536: case 2562: case 2678: case 2709:
      if (!skill(32)) return false;
      [[fallthrough]];
    case 2533: case 2534: case 2535: case 2675: case 2676: case 2679: return alone_for(1.0f) && !c.runs_on && level <= 94.52161f;
    case 2541: case 2547: case 2613: return level <= 19.753088f;
    case 2617: case 2618: case 2619: case 2621: return alone_for(1.2f) && chips_from_wing() && c.left == view.left_footed;
    case 2636: case 2637: return alone_for(2.0f) && !c.runs_on && level <= 79.01235f;
    case 2638: case 2639: return alone_for(1.5f) && !c.runs_on;
    case 2672: case 2674:
      if (c.runs_on || c.stops) return false;
      [[fallthrough]];
    case 2687: case 2713: return level >= 4.938272f && std::abs(static_cast<int32_t>(side)) <= 45;
    case 2762: case 2763: case 2922: case 2923: {
      const Vec3 later = ball_at(static_cast<int32_t>(rate() * 0.5f));
      const bool on_pitch = s.match.pitch.goal.line > std::fabs(later.x) && s.match.pitch.half_width > std::fabs(later.z);
      return team_of(s.match.touch_player) == team_of(s.player) && alone_for(0.7f) && !on_pitch;
    }
    case 2965: return kmh_from(c.own_step.z, rate()) <= 16.0f;
    case 2986: return clip.clip != 554;
    default: return true;
  }
}

bool TrapRules::allowed(const TrapChoice& c, anim::Choice clip) const {
  using enum TrapClipFlag;
  if (c.again && !allowed_again(c, clip)) return false;
  if (!clip_wants(c, clip)) return false;
  if (one_of(p.clip, {932, 1080, 1222, 1224}) && view.touch == 0 && !(clip.clip == 1224 && c.left == p.mirrored)) return false;  // 0x140851750
  if (c.since_touch >= 0.0f) {
    if (view.constants.judges_juggling && view.constants.juggle_seconds > c.since_touch) return false;
    if (one_of(clip.clip, {3392, 3440}) && c.since_touch < 0.5f) return false;
  }
  if (!c.may_juggle && (one_of(clip.clip, {3509, 3513}) || is_trap_clip(clip.clip, juggles))) return false;
  if (!opponent_suits(c, clip) || !row_allows(c, clip)) return false;
  if (c.from_above_only && is_trap_clip(clip.clip, not_from_above)) return false;
  if (is_trap_clip(clip.clip, needs_skill) && !skill(4)) return false;
  if (is_trap_clip(clip.clip, needs_room) && c.opponent.near(1.0f)) return false;
  if (is_trap_clip(clip.clip, stands) && c.own_step.z > 0.0f && !is_trap_clip(p.clip, stands)) return false;  // 0x140850DD0
  if (!stride_allows(c, clip)) return false;
  if (!one_of(clip.clip, {644, 645})) return true;
  return level_squared(c.opponent.position, ball_at(frames_to_touch(clip.clip, c.skipped, c.play_speed + c.faster))) >= 0.25f;  // 0x14084F920
}

float TrapRules::rest_of_turn(const TrapChoice& c, anim::Choice clip) const {
  float turned = clip.clip == 4315 && c.pace_after == 0 ? 0.0f : turn_angle(clip);
  const float want = clip.clip != 3606 && one_of(c.row, {2876, 2877, 2950, 2951}) ? c.turn_through : c.wanted_turn;
  if (c.pace_after != 0 && turned * want < 0.0f && turned != 0.0f) turned = want <= 0.0f ? turned - 360.0f : turned + 360.0f;
  float rest = once_round(want - turned);
  if (clip.clip == 3606) return rest;
  rest = half_turn(rest);

  float most = 180.0f, least = -180.0f;                          // 0x1408517F0
  bool near_only = false;
  if (const auto range = trap_turn_range(clip.clip)) {
    most = clip.mirrored ? -range->right : range->left, least = clip.mirrored ? -range->left : range->right;
  } else if (const auto from = animation.info.ball_ways.of(clip.clip); !from.empty()) {
    const BallSides sides = ball_sides(clip);
    most = half_turn(c.ball_side - sides.least), least = half_turn(c.ball_side - sides.most);
    near_only = clip.clip != 3869 && clip.clip != 3870;
  }
  const float turn = rest > most ? most : std::max(least, rest);
  if (near_only && ((std::fabs(turn) > 22.5f && std::fabs(turn) > std::fabs(rest)) || std::fabs(turn_between(rest, turn)) > 11.25f)) return rest;
  return turn;
}

TrapRules::BallSides TrapRules::ball_sides(anim::Choice clip) const {
  const anim::BallWay way = animation.info.ball_ways.at(clip.clip);
  return clip.mirrored ? BallSides{-way.level_most, -way.level_least} : BallSides{way.level_least, way.level_most};
}

// The directions from which the ball may come for a movement, in the axes of the clip that is not mirrored. 0x140846550
TrapRules::BallRange TrapRules::ball_range(const TrapChoice& c, anim::Choice clip) const {
  BallRange range;
  range.tolerance = one_of(clip.clip, {3441, 3600}) ? 30.0f : one_of(clip.clip, {629, 639, 3440}) ? 0.0f : clip.clip == 3415 ? 10.0f : 180.0f;
  if (animation.info.ball_ways.of(clip.clip).empty() && clip.clip != 3298) return range;
  BallSides sides = ball_sides({clip.clip, false});              // 0x1408547E0
  if (clip.clip == 776) sides.most = 35.0f;
  if (clip.clip == 3298) sides = {45.0f, 135.0f};
  if (clip.clip == 3523) sides.most = -22.5f;
  float &least = sides.least, &most = sides.most;

  if (c.height == 4 || c.height == 5) {                          // 0x140846700
    if (least > -157.5f && least <= -112.5f) least = -157.5f;
    else if (least > -45.0f && least <= -22.5f) least = -45.0f;
    if (most >= 112.5f && most < 157.5f) most = 157.5f;
    else if (most >= 22.5f && most < 45.0f) most = 45.0f;
  }
  if (c.row != 2891 && !one_of(clip.clip, {629, 3407, 3440, 3442, 3449, 3473})) {       // 0x140846800
    const bool wide = view.constants.wide_sides;
    const float far = one_of(c.row, {2746, 2748, 2883, 2885, 2902, 2916, 2917, 2955, 2956, 2984}) ? 180.0f : 135.0f;
    if (c.comes == BallComes::ahead && wide && std::fabs(turn_between(least, most)) < 25.0f) {
      float& outer = std::fabs(least) > std::fabs(most) ? least : most;
      outer = outer > 0.0f ? std::max(outer, 45.0f) : std::min(outer, -45.0f);
    } else if ((c.comes == BallComes::to_side_7 || c.comes == BallComes::to_side_9) && wide) {
      if ((c.comes == BallComes::to_side_7) == clip.mirrored) least = std::min(least, 45.0f), most = std::max(most, far);
      else most = std::max(most, -45.0f), least = std::min(least, -far);
    } else if (c.comes == BallComes::slow && !one_of(clip.clip, {599, 3441})) {
      if (clip.clip == 3354) least = 0.0f;
      else if (clip.clip >= 3502 && clip.clip <= 3506) most = 70.0f;
      if (std::fabs(least) > std::fabs(most)) least = 135.0f;
      else most = -135.0f;
    }
  }
  range.from = math::wrapped_degrees(least);                     // 0x140856CC0
  range.width = math::turn(range.from, math::wrapped_degrees(most));
  if (range.width < 0.0f) range.width += 360.0f;
  if (range.width < 22.5f) {
    const float more = 22.5f - range.width;
    range.from = math::wrapped_degrees(range.from - more * 0.5f), range.width = more + range.width;
  }
  return range;
}

bool TrapRules::ball_comes_right(const TrapChoice& c, anim::Choice clip, float tolerance) const {
  if (square(16000.0f / (rate() * 3600.0f)) > squared(ball_step(1))) return true;
  const BallRange range = ball_range(c, clip);
  float side = wrapped_sum(c.ball_side, -c.turn);
  if (clip.mirrored) side = math::wrapped_degrees(side * -1.0f);
  tolerance = std::min(tolerance, range.tolerance);              // 0x140847280
  float off = math::turn(wrapped_sum(range.from, -tolerance), side);
  if (off < 0.0f) off += 360.0f;
  return off <= tolerance + tolerance + range.width;
}

bool TrapRules::turn_is_small(const TrapChoice& c, anim::Choice clip) const {
  if (std::fabs(c.turn) > 135.0f && std::fabs(c.turn + body_angle(clip)) > 180.0f) return false;  // 0x140847390
  const auto within = [&](int32_t from, int32_t to) { return c.column >= from && c.column <= to; };  // 0x140848D30
  const bool asks = c.comes == BallComes::ahead ? within(0, 0) || within(17, 17) : c.comes == BallComes::to_side_7 ? within(11, 13) : c.comes == BallComes::to_side_9 && within(4, 6);
  if (!asks) return true;
  if (c.again) return std::fabs(c.ball_side - (turn_angle(clip) + c.turn + math::turn(c.facing, c.again->facing))) <= 180.0f;  // 0x140851D50
  float side = c.ball_side;                                      // 0x140851E40
  if (c.comes == BallComes::to_side_7 && side > 0.0f) side -= 360.0f;
  if (c.comes == BallComes::to_side_9 && side < 0.0f) side += 360.0f;
  return std::fabs(side - (turn_angle(clip) + c.turn)) <= 180.0f;
}

}  // namespace pes::match
