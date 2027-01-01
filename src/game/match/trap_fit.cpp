// Whether a movement of the first touch brings a player to the ball: where the ball has to be, how far his speed may change for it, how much of the
// movement's beginning he may leave out, and what becomes of the ball when it does not work.
#include <algorithm>
#include <cmath>

#include "match/body_height.h"
#include "match/player_pace.h"
#include "match/trap_rules.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
namespace {

constexpr std::array<int32_t, 18> kReasonRank = {0, 1, 2, 1, 1, 1, 1, 3, 2, 3, 1, 1, 1, 2, 2, 2, 2, 4};  // 0x1425F20C0
constexpr std::array<int32_t, 6> kVerdictRank = {3, 0, 1, 2, 4, 5};                                       // 0x1425F2108

}  // namespace

bool TrapFit::take_better(const TrapFit& other) {
  const auto rank = [](const TrapFit& f) { return kReasonRank[static_cast<size_t>(f.reason)]; };
  const auto length = [](const TrapFit& f) { return f.miss.z * f.miss.z + f.miss.x * f.miss.x; };
  const bool height = reason == kWrongHeight || other.reason == kWrongHeight;
  bool take = rank(*this) > rank(other) && (!height || other.verdict == TrapVerdict::later || verdict != TrapVerdict::later);
  if (!take) {
    if (rank(*this) < rank(other) && (!height || verdict == TrapVerdict::later || other.verdict != TrapVerdict::later)) return false;
    const int32_t now = kVerdictRank[static_cast<size_t>(verdict)], then = kVerdictRank[static_cast<size_t>(other.verdict)];
    take = now > then || (now == then && rank(*this) <= 1 && rank(other) <= 1 && length(*this) > length(other));
  }
  if (take) *this = other;
  return take;
}

// What all tries of one movement share.
struct TrapRules::Meeting {
  anim::Choice clip;
  float speed = 1.0f;
  Box box;
  PaceChange pace;
};

bool TrapRules::stretched(int32_t clip) const {
  const anim::Touch touch = animation.info.touches.at(clip);
  return touch.reach_from != touch.reach_to && clip != 3298;
}

bool TrapRules::with_foot(int32_t clip) const { return one_of(animation.info.touches.at(clip).part, {3, 6}); }

TrapRules::Box TrapRules::box(const TrapChoice& c, anim::Choice clip) const {
  constexpr float kNear = kBallRadius, kFar = 0.21737187f;
  Box b;
  b.reaches = stretched(clip.clip);
  b.ball = ball_from_start(animation, clip.clip, clip.mirrored, 0, body());

  std::array<float, 6> own = animation.info.touches.at(clip.clip).margins;                 // 0x14084B930, 0x1406B0C00
  if (b.reaches && std::any_of(own.begin(), own.end(), [](float v) { return v != 0.0f; })) {  // 0x1408653E0
    for (float& v : own) v = std::max(0.03f, std::fabs(v) * 0.01f);
    if (clip.mirrored) std::swap(own[0], own[1]);
    const auto least = [&](size_t side, float v) { own[side] = std::max(v, own[side]); };
    switch (clip.clip) {
      case 3365: break;
      case 3397: case 3398: case 3497: least(2, 0.2f); break;
      case 3498: least(3, 0.4f); break;
      case 3520: least(0, 0.2f), least(2, 0.3f); break;
      case 3594: least(2, 0.1f); break;
      case 639: case 932: case 1080: case 1222: case 1224: least(2, 0.3f); break;
      default: if (b.ball.y > 0.25f && b.ball.y < 0.6f) least(3, b.ball.y - 0.2f);
    }
    b.right = own[0], b.left = own[1], b.above = own[2], b.below = own[3], b.ahead = own[4], b.behind = own[5];
  } else if (const auto listed = trap_ball_margins(clip.clip)) {
    b.right = (*listed)[clip.mirrored ? 1 : 0], b.left = (*listed)[clip.mirrored ? 0 : 1];
    b.above = (*listed)[2], b.below = (*listed)[3], b.ahead = (*listed)[4], b.behind = (*listed)[5];
  } else {
    if (b.reaches) {                                             // 0x140865840
      switch (c.comes) {
        case BallComes::ahead:
          b.right = b.left = b.ahead = b.behind = kNear;
          if (c.pace == 0) b.left = 0.32605779f, b.behind = kFar;
          if (c.set == 2) b.left = 0.01f;
          break;
        case BallComes::to_side_7: case BallComes::to_side_9: case BallComes::slow:
          b.behind = kNear, b.right = b.left = kFar, b.ahead = c.set == 2 ? 0.01f : kFar;
          break;
        case BallComes::dribble: b.right = b.left = b.ahead = b.behind = c.height == 1 ? kNear : kFar; break;
        default: break;
      }
    } else {
      const int32_t part = animation.info.touches.at(clip.clip).part;
      b.right = part == 7 ? 0.1630289f : part == 8 ? kFar : kNear, b.left = part == 7 ? 0.1630289f : kNear;
      b.ahead = 0.0f, b.behind = kNear;
    }
    if (rolls_ball(c.row, clip.clip)) {  // 0x140865A30
      b.above = b.below = 0.03f;
    } else if (b.reaches) {
      b.above = c.height == 3 ? 0.05f : c.height == 4 ? 0.01f : kFar;
      b.below = clip.clip == 3413 ? 0.0f : kFar;
    } else {
      b.above = c.height == 4 || c.height == 5 ? 0.0543429665f : kFar;
      b.below = c.height == 4 ? 0.32605779f : c.height == 5 ? 0.43474373f : kFar;
    }
  }
  if (b.reaches) {                                               // 0x14085F460
    const bool on = std::fabs(c.turn) <= 45.0f;
    if (c.comes == BallComes::ahead) b.ahead = 0.0f;
    else if (c.comes == BallComes::to_side_7) (on ? b.left : b.ahead) = 0.0f;
    else if (c.comes == BallComes::to_side_9) (on ? b.right : b.ahead) = 0.0f;
  }
  for (float* v : {&b.right, &b.left, &b.above, &b.below, &b.ahead, &b.behind}) *v = body() * *v;
  return b;
}

// 0x140863180 with 0x1408641F0: for clips 3650 and 3964 the limits follow from the speeds themselves, and he goes the clip's way only.
static TrapRules::PaceChange pace_change_by_speed(const TrapChoice& c, anim::Choice clip, Vec3 own, Vec3 first, float most, float rate, bool stretched) {
  const auto held = [&](Vec3& v) {
    const float squares = v.x * v.x + v.z * v.z;
    if (squares > most * most) v = scaled(v, most / std::sqrt(squares));
  };
  held(first), held(own);
  const float whole = kmh_from(1.0f, rate), want = whole * own.z, begins = whole * first.z;
  TrapRules::PaceChange out;
  if (begins * want >= 0.0f) {
    const float keeps = c.pace == 2 ? want : c.pace == 3 ? 13.5f : c.pace == 4 ? 22.0f : 0.0f;
    if (std::fabs(want) <= std::fabs(begins)) {
      out.slower = want <= keeps ? std::fabs(begins - want) : begins - keeps;
      out.backwards = out.slower;
    } else {
      const float more = want - begins;
      (more <= 0.0f ? out.backwards : out.faster) = std::fabs(more);
      out.slower = begins <= keeps ? 0.0f : begins - keeps;
    }
  } else {
    const float sum = begins + want;
    (sum <= 0.0f ? out.backwards : out.faster) = std::fabs(sum);
  }
  const float across = whole * own.x, side = whole * first.x;
  if (side * across >= 0.0f) {
    if (std::fabs(across) <= std::fabs(side)) {
      out.sideways_slower = std::fabs(side - across);
      (side <= 0.0f ? out.to_right : out.to_left) = out.sideways_slower;
    } else {
      const float more = across - side;
      (more <= 0.0f ? out.to_left : out.to_right) = std::fabs(more);
      out.sideways_slower = 1.0f;
    }
  } else {
    const float sum = side + across;
    (sum <= 0.0f ? out.to_left : out.to_right) = std::fabs(sum);
    out.sideways_slower = std::fabs(side);
  }
  if (c.pace == 4) out.slower = begins - 22.0f <= 0.0f ? 6.0f : std::max(out.slower, begins - 22.0f);

  float sides = 0, faster = 0, slower = 0, backwards = 0;        // the least that is allowed anyway
  const auto within = [&](int32_t from, int32_t to) { return (c.column >= from && c.column <= to) || (c.column >= 17 - to && c.column <= 17 - from); };
  const bool aside = is_aside(c.comes);
  switch (c.pace) {
    case 0:
      backwards = begins < -8.0f || begins > 8.0f ? 0.0f : begins <= 0.0f ? begins + 8.0f : 8.0f - begins;
      slower = std::max(begins > 0.0f ? 8.0f : begins >= -8.0f ? -begins : -begins - 8.0f, 2.0f);
      faster = c.pace_after != 0 ? 5.0f : begins < -5.0f ? -begins : 2.0f;
      if (within(0, 3)) backwards = std::max(5.0f, backwards), sides = 7.0f;
      else if (within(4, 4)) backwards = std::max(5.5f, backwards), sides = 8.0f;
      else sides = within(5, 5) ? 8.0f : within(6, 6) ? 6.0f : c.pace_after != 0 ? 3.0f : 5.0f;
      break;
    case 2: case 3:
      if (c.pace == 3) slower = 5.5f, faster = 5.0f;
      else slower = begins > 5.0f ? std::min(std::fabs(begins - 5.0f), 5.0f) : 0.0f, faster = begins < 13.5f ? std::fabs(begins - 13.5f) : 0.0f;
      sides = within(0, 0) ? 9.0f : within(1, 3) ? 12.0f : within(4, 6) ? 5.0f : 3.5f;
      if (c.pace_after == 0) sides = std::max(aside ? 6.0f : 6.5f, sides);
      else if (c.pace_after == 2) faster = c.runs_on ? std::max(faster, 5.0f) : faster;
      else if (aside) sides = std::max(8.0f, sides);
      break;
    case 4:
      slower = begins > 22.0f ? std::fabs(begins - 22.0f) : 0.0f, faster = begins < 28.0f ? std::min(std::fabs(begins - 28.0f), 4.0f) : 0.0f;
      if (c.pace_after == 0) faster = std::max(faster, 10.0f);
      sides = within(0, 6) ? 7.0f : within(7, 7) ? 6.0f : 3.0f;
      if (aside) sides = std::max(6.0f, sides);
      else if (c.height > 2) sides = std::max(5.0f, sides);
      break;
    default: break;
  }
  if (!stretched) sides = std::max(1.5f, sides);
  std::array<float, 6> least = trap_pace_margins(clip.clip).value_or(std::array<float, 6>{});
  if (clip.mirrored) std::swap(least[0], least[1]);
  if (c.comes != BallComes::to_side_7) least[0] = std::max(least[0], sides);
  if (c.comes != BallComes::to_side_9) least[1] = std::max(least[1], sides);
  if (!aside) least[2] = std::max(least[2], sides);
  least[3] = std::max(least[3], backwards), least[4] = std::max(least[4], faster), least[5] = std::max(least[5], slower);
  out.sideways_slower = std::max(out.sideways_slower, least[2]);
  out.to_right = std::max(out.to_right, c.comes == BallComes::to_side_9 ? least[1] * 0.5f : least[1]);
  out.to_left = std::max(out.to_left, c.comes == BallComes::to_side_7 ? least[0] * 0.5f : least[0]);
  out.backwards = std::max(out.backwards, least[3]), out.faster = std::max(out.faster, least[4]), out.slower = std::max(out.slower, least[5]);
  return out;
}

TrapRules::PaceChange TrapRules::pace_change(const TrapChoice& c, anim::Choice clip) const {
  const float speed = c.play_speed + c.faster;
  const Vec3 first = first_step(animation, clip.clip, clip.mirrored, speed, body(), rate());
  const Vec3 last = step_at_touch(animation, clip.clip, clip.mirrored, 0, speed, body(), rate());
  PaceChange out;
  const auto halves = [&] {
    for (float* v : {&out.faster, &out.backwards, &out.slower, &out.to_left, &out.to_right, &out.sideways_slower}) *v = *v * 0.5f;
  };
  if (one_of(clip.clip, {3650, 3964})) {
    out = pace_change_by_speed(c, clip, c.own_step, first, per_frame(highest_pace(s.runner) * 28.0f, rate()), rate(), stretched(clip.clip));
    halves();
    out.step = math::turned(last, c.facing);
    return out;
  }
  const Vec3 own = scaled(c.own_step, c.step_share), begins = math::turned(first, math::wrapped_degrees(c.turn));
  const Vec3 ends = math::turned(last, math::wrapped_degrees(c.turn)), off = own - begins;
  float share = 0.5f;                                            // 0x140860D00
  if (c.pace == 4 && c.pace_after == 2) {
    if (c.column == 6 || c.column == 11) share = c.set == 2 ? 0.9f : 0.75f;
    if (c.column == 7 || c.column == 10) share = c.set == 2 ? 1.0f : 0.9f;
    if (straight(c.column)) share = 1.0f;
  }

  std::array<float, 6> least = trap_pace_margins(clip.clip).value_or(std::array<float, 6>{});
  if (clip.mirrored) std::swap(least[0], least[1]);
  const float left = std::max(4.0f, std::max(least[0], least[2])), right = std::max(4.0f, std::max(least[1], least[2]));
  const float ahead = std::max(4.0f, std::max(least[4], least[5])), back = std::max(4.0f, std::max(least[3], least[5]));
  const float z = own.z * kmh_from(1.0f, rate()), x = own.x * kmh_from(1.0f, rate());
  if (z <= 0.0f) {
    out.backwards = back, out.slower = ahead, out.faster = -z <= ahead ? ahead + z : 0.0f;
  } else {
    const float top = std::fabs(turn_angle(clip)) <= 90.0f ? 18.0f : highest_pace(s.runner) * 33.0f, room = top - (ahead + z);
    const float less = room <= 0.0f ? std::max(-ahead, room) : 0.0f;
    out.faster = std::max(ahead + less, 0.0f), out.slower = std::max(back - less, 0.0f), out.backwards = z <= out.slower ? out.slower - z : 0.0f;
  }
  if (x <= 0.0f) out.to_left = left, out.sideways_slower = right, out.to_right = -x <= right ? right + x : 0.0f;
  else out.to_right = right, out.sideways_slower = left, out.to_left = x <= left ? left - x : 0.0f;
  halves();
  const Vec3 more = math::turned(off, c.facing);
  out.step = plus(math::turned(ends, c.facing), share, more);
  out.drift = scaled(more, share * 0.5f + 0.5f);
  return out;
}

TrapRules::Skips TrapRules::skips(const TrapChoice& c, anim::Choice clip, float longer) const {
  const TrapConstants& k = view.constants;
  const int32_t touch = anim::match_frames(animation.info.touches.at(clip.clip).frame, 1.0f, 60.0f);
  if (touch < static_cast<int32_t>(static_cast<float>(k.most_skipped) * longer) || c.comes == BallComes::fast) return {0, k.short_skipped};
  // After a movement with the ball he comes into the next one the later, the less of it is left.
  const auto of_60 = [](int32_t frame) { return static_cast<float>(frame) / 30.0f * 60.0f; };
  float share = 1.0f, played = 0.0f;
  if (one_of(s.action, {4, 7}) && !animation.info.touches.of(p.clip).empty()) {
    const float touched = of_60(animation.info.touches.at(p.clip).frame), leaves = of_60(animation.info.cancels.at(p.clip).frame), out = of_60(animation.info.ends.at(p.clip).blend_out);
    played = view.clip_seconds * 60.0f;
    if (s.action == 4 || touched <= played) {
      if (leaves > played) share = 0.0f;
      else if (out >= played) share = out != leaves ? (played - leaves) / (out - leaves) : out > played ? 0.0f : 1.0f;
    }
    if (played > touched) played = 0.0f;
  }
  const bool stretches = c.comes == BallComes::ahead && c.wanted_turn == 0.0f && c.pace == 0 && c.pace_after == 0 && is_trap_clip(clip.clip, TrapClipFlag::stretches);  // 0x14084B3E0
  Skips out;
  out.first = static_cast<int32_t>((stretches ? 5.0f : 0.0f) * share);
  const int32_t most = std::max(clip.clip >= 3869 && clip.clip <= 3873 ? 10 : k.most_skipped, static_cast<int32_t>(60.0f / rate() + played));  // 0x14084B760
  out.last = std::min(static_cast<int32_t>(static_cast<float>(most) * share), touch);
  const int32_t task = view.task;
  if ((task >= 18 && task <= 22) || (task >= 24 && task <= 26) || (task == 27 && view.task_variant != 14 && view.task_variant != 16 && s.ball.peak.y <= 0.25f))
    out.first = std::max(out.first, 4);
  out.first = std::min(out.first, out.last);
  return out;
}

int32_t TrapRules::skipped_for(int32_t match_frames, int32_t clip, float speed) const {
  const int32_t touch = anim::match_frames(animation.info.touches.at(clip).frame, 1.0f, 60.0f);
  const int32_t want = std::min(match_frames, touch);
  const float each = rate() / (speed * 60.0f);
  int32_t skipped = std::max(touch - static_cast<int32_t>(static_cast<float>(want) / each), 0);
  while (skipped > 0 && static_cast<int32_t>(static_cast<float>(touch - skipped) * each) < want) --skipped;
  return skipped;
}

bool TrapRules::height_counts(const TrapChoice& c, int32_t clip) const {
  if (!((c.pace == 0 && c.pace_after == 0) || (c.pace == 3 && c.pace_after == 1) || (c.pace == 4 && c.pace_after == 2))) return true;
  const int32_t part = animation.info.touches.at(clip).part;
  if (c.height == 3) return !one_of(part, {1, 2, 4, 5, 7, 8, 9, 10});
  return c.height != 4 || part < 7 || part > 10;
}

bool TrapRules::holds(const Box& b, int32_t frame) const {
  const float now = ball_at(frame).y;
  if (b.reaches) return b.holds(now);
  const float next = ball_at(frame + 1).y;
  return std::max(now, next) >= b.ball.y - b.below && !(b.ball.y + b.above < std::min(now, next));
}

bool TrapRules::rise_fits(const TrapChoice& c, anim::Choice clip, const Vec3& ball) const {
  const bool steep = squared(ball) <= ball.y * ball.y;
  const anim::BallWay way = animation.info.ball_ways.at(clip.clip);
  if ((is_for_falling_ball(c.row) || way.height_least >= 5.0f) && !(ball.y <= 0.0f && steep)) return false;
  if (clip.clip != 3650 && way.height_most <= 0.0f && per_frame(-5.0f, rate()) > ball.y) return false;
  switch (c.row) {
    case 2504: case 2512: case 2519: case 2546: case 2569: case 2654: return ball.y >= 0.0f && steep;
    case 2509: case 2565: case 2708: case 2714: case 2731: case 2737: case 2738: case 2741: case 2745: case 2752: case 2772: case 2776: case 2780: case 2904: case 2913: case 2976:
      return ball.y >= 0.0f;
    case 2517: case 2520: return per_frame(-5.0f, rate()) <= ball.y;
    case 2617: case 2618: case 2619: case 2621: return ball.y < 0.0f;
    default: return true;
  }
}

bool TrapRules::meets(const TrapChoice& c, anim::Choice clip, const Vec3& ball, int32_t& contact) const {
  const bool steep = squared(ball) <= ball.y * ball.y;
  contact = 10;
  if ((ball.y <= 0.0f && steep) || c.from_above_only) {
    if (is_trap_clip(clip.clip, TrapClipFlag::ball_from_above)) contact = 3;
    else if (is_trap_clip(clip.clip, TrapClipFlag::ball_level)) contact = 2;
  } else if (ball.y >= 0.0f && steep) {
    if (is_trap_clip(clip.clip, TrapClipFlag::ball_from_below)) contact = 5;
  }
  return contact != 10 || rise_fits(c, clip, ball);
}

bool TrapRules::ball_suits(const TrapChoice& c, anim::Choice clip, int32_t frame) const {
  if (c.again && !turned_as_far(c, clip)) return false;
  const Vec3 step = ball_step(frame), ball = ball_at(frame);
  if (view.flight_kind == 5) {
    const float knee = kBodyHeights[8] * body(), high = ball.y > 0.0f ? ball.y < knee ? ball.y / knee : 1.0f : 0.0f;
    if (squared(step) > square(per_frame(high * 30.0f / 100.0f + 60.0f, rate()))) return false;
  }
  switch (clip.clip) {
    case 3356: return !(squared(step) > square(per_frame(22.0f, rate())));
    case 3511: case 3515: return !(level_squared(ball, p.position) > level_squared(ball_at(frame + 1), p.position)) && angle(p.facing, s.match.ball_way) >= 140.0f;
    case 3512: case 3522: case 3526: case 3583: case 3591: case 3600: {
      const float side = seen(ball - p.position).x;
      return clip.mirrored ? !(side > -0.21737187f) : !(side < 0.21737187f);
    }
    default: return true;
  }
}

bool TrapRules::on_pitch(const Vec3& ball) const {
  const PitchMeasures& pitch = s.match.pitch;
  return s.match.phase == 1 || s.match.restart != 3 || std::fabs(ball.x) <= pitch.penalty_area_x - kBallRadius || pitch.penalty_area_half_width + kBallRadius <= std::fabs(ball.z);
}

bool TrapRules::comes_by(const TrapChoice& c, const Meeting& m, int32_t from, int32_t to, TrapFit& result) const {
  const auto fits = [&](int32_t n) { return m.box.reaches ? m.box.holds(ball_at(n + 1).y) : holds(m.box, n); };
  result.reason = kWrongHeight, result.verdict = TrapVerdict::no_movement;
  int32_t n = from;
  while (n <= to + 1 && !fits(n)) ++n;
  if (n > to + 1) return false;
  // About where he will be, half on his own way and half on the clip's.
  const float way = wrapped_sum(c.facing, c.turn) * 0.017453292f * kDegrees;
  const Vec3 ball = math::turned(m.box.ball, way), first = math::turned(first_step(animation, m.clip.clip, m.clip.mirrored, m.speed, body(), rate()), way), own = last_step();
  const float half = static_cast<float>(to) * 0.5f;
  const Vec3 place{(ball.x + p.position.x) + (own.x - first.x) * half, 0.0f, (ball.z + p.position.z) + (own.z - first.z) * half};
  const float most = to >= static_cast<int32_t>(rate() * 0.30000001f) ? 4.0f : 1.0f;
  for (n = from; n <= to + 1; ++n) {
    if (!fits(n)) continue;
    const float then = level_squared(place, ball_at(n + 1));
    if (most > then) return true;
    result.reason = level_squared(place, ball_at(n)) <= then ? kGonePast : kNotThereYet;
  }
  return false;
}

TrapFit TrapRules::at(const TrapChoice& c, const Meeting& m) const {
  TrapFit out;
  const int32_t frames = frames_to_touch(m.clip.clip, c.skipped, m.speed);
  if (frames <= 0 || std::fabs(c.turn + body_angle(m.clip)) / static_cast<float>(60 * frames / static_cast<int32_t>(rate())) > 10.0f) return out;  // 0x140847440, in whole 60ths
  const Vec3 ball = ball_at(frames + 1), before = ball_at(frames);
  const auto fail = [&](int32_t reason) { return out.reason = reason, out; };
  if (height_counts(c, m.clip.clip) && ball.y > c.highest) return fail(kWrongHeight);
  if (!(m.box.reaches ? m.box.holds(ball.y) : holds(m.box, frames))) return fail(kWrongHeight);
  if (!ball_suits(c, m.clip, frames + 1)) return out;
  int32_t contact = 10;
  if (!meets(c, m.clip, ball_step(frames + 1) - last_step(), contact)) return out;
  if (contact != 10 && m.box.reaches && !m.box.holds(contact == 3 ? ball.y - kBallRadius : contact == 5 ? ball.y + kBallRadius : ball.y)) return fail(kWrongHeight);
  if (!on_pitch(before)) return fail(kBallOut);

  BallReach reach{.clip = m.clip.clip, .mirrored = m.clip.mirrored, .ball = ball, .turn = c.turn, .frames = frames};
  reach.faster = m.pace.faster, reach.backwards = m.pace.backwards, reach.slower = m.pace.slower;
  reach.to_left = m.pace.to_left, reach.to_right = m.pace.to_right, reach.sideways_slower = m.pace.sideways_slower;
  reach.margins = BallReach::Margins{.ahead = m.box.ahead, .behind = m.box.behind, .left = m.box.left, .right = m.box.right};
  reach.drift = m.pace.drift, reach.turns_at_once = true, reach.play_speed = m.speed, reach.fade = 0.0f;
  const bool foot = with_foot(m.clip.clip);
  if (!m.box.reaches && !foot) {                                 // 0x1406E7120: he may meet it on its last step, as far as its height allows
    const Vec3 way = before - ball;
    float share = 1.0f;
    if (way.y > 0.0f) share = way.y > m.box.above ? m.box.above / way.y : 1.0f;
    else if (-way.y > m.box.below) share = -(m.box.below / way.y);
    reach.ball_before = share == 1.0f ? before : Vec3{way.x * share + ball.x, share * way.y + ball.y, way.z * share + ball.z};
  }
  const ReachResult r = reach_ball(reach, {p.position, p.facing, own_glide_step(), body(), rate()}, animation);
  out.reason = r.reason, out.place = r.place, out.miss = r.change, out.placed = m.box.reaches || !foot;
  out.step = m.pace.step, out.contact = contact, out.turn = c.turn;
  out.verdict = r.reaches ? TrapVerdict::fits : TrapVerdict::untried;
  return out;
}

// Where the ball passes him on the way he then goes: the first frame in which it is as near as it gets. -1: never at the right height, `last`: it is still coming.
int32_t TrapRules::passes(const TrapChoice& c, const Meeting& m, int32_t frames, Vec3 place, const Vec3& step, int32_t last, float& squares) const {
  int32_t best = -1;
  float least = 100.0f;
  if (holds(m.box, frames)) best = frames + 1, least = level_squared(place, ball_at(frames + 1));
  float before = least;
  squares = least;
  for (int32_t n = frames + 2; n < last; ++n) {
    place.x = place.x + step.x, place.z = place.z + step.z;
    squares = level_squared(place, ball_at(n));
    if (before <= squares && square(0.21737187f) <= squares && least <= squares) return squares = least, best;
    before = squares;
    if (least > squares && holds(m.box, n - 1) && ball_suits(c, m.clip, n - 1)) best = n, least = squares;
  }
  return best == -1 ? -1 : last;
}

void TrapRules::judge_miss(const TrapChoice& c, const Meeting& m, TrapFit& result) const {
  const float side = std::fabs(c.ball_side), off = result.miss.z * result.miss.z + result.miss.x * result.miss.x;
  const int32_t reason = result.reason;
  const auto say = [&](TrapVerdict verdict) { result.verdict = verdict; };
  if (c.comes == BallComes::ahead) {
    const bool hard = s.ball.peak.y > 1.0f && squared(s.ball.velocity) > 192.90125f;
    if (side <= (c.pace != 0 ? 10.0f : 70.0f) && !hard && (reason == kNotFastEnough || (reason == kTooFast && result.miss.z > 0.0f))) return say(TrapVerdict::later);
  } else if (c.comes == BallComes::slow) {
    if ((reason == kNotThereYet && side > 45.0f) || (reason == kNotFastEnough && side < 5.0f)) return say(TrapVerdict::later);
  }
  if (result.near() && kmh_from(seen(ball_step(1)).x, rate()) < 11.0f && off < 4.0f) return say(TrapVerdict::later);

  const int32_t frames = frames_to_touch(m.clip.clip, c.skipped, m.speed), last = frames - static_cast<int32_t>(rate() * -0.5f);
  Vec3 place = plus(math::turned(m.box.ball, wrapped_sum(c.facing, c.turn)), static_cast<float>(frames), m.pace.drift);
  place = {place.x + p.position.x, 0.0f, place.z + p.position.z};
  float squares = 0;
  const int32_t when = passes(c, m, frames, place, s.recent_step, last, squares);
  if (when == last && squares < 4.0f) return say(TrapVerdict::later);
  if (when == -1) {
    const bool rolls_on = c.comes == BallComes::slow && s.ball.peak.y < 0.5f && (reason == kNotFastEnough || reason == kAsideNotFastEnough) && std::fabs(result.miss.x) < 8.0f;
    return say(rolls_on ? TrapVerdict::later : TrapVerdict::lost);
  }
  const bool past_side = is_aside(c.comes) || c.comes == BallComes::slow || (c.comes == BallComes::ahead && side > 45.0f);
  if (!past_side && c.pace == 0 && c.pace_after != 0 && result.miss.z > 0.0f && squares < 0.0625f) return say(TrapVerdict::later);
  const bool soon = when - frames < static_cast<int32_t>(rate() * 0.075000003f + 0.5f);
  if (squares > (soon ? 0.047250528f : c.height == 1 ? 0.42525473f : 0.5625f)) return;
  const Vec3 then = ball_at(when);
  if (!within_lines(then)) return say(TrapVerdict::lost);
  if (holds(m.box, when - 1)) say(TrapVerdict::later);
}

bool TrapRules::fit(TrapChoice& c, TrapFit& result) const {
  Meeting m;
  m.clip = clip_of(c), m.speed = c.play_speed + c.faster;
  m.box = box(c, m.clip);
  const int32_t kept = c.skipped;
  Skips range;
  if (c.again) {                                                 // 0x140858D40
    range = skips_again(c, m.clip);
  } else {
    range = skips(c, m.clip);
    const anim::BodyTurn turn = animation.info.turns.at(m.clip.clip);
    range.last = std::min(range.last, anim::match_frames(std::fabs(turn_angle(m.clip)) > 0.1f ? turn.from : turn.to, m.speed, rate()));  // 0x1408610E0
    range.first = std::min(std::max(range.first, kept), range.last);
  }
  m.pace = pace_change(c, m.clip);

  const auto fails = [&] {
    if (!runs_back_to_slow_ball(c)) {
      c.skipped = range.first;
      judge_miss(c, m, result);
      if (result.verdict == TrapVerdict::lost) result.reason = kNoMovement;
    }
    c.skipped = kept;
    return false;
  };

  // The frames in which the ball has the right height, from the shortest movement on; 0x14085B4F0.
  const auto right_height = [&](int32_t n) { return m.box.reaches ? m.box.holds(ball_at(n + 1).y) : holds(m.box, n); };
  int32_t from = frames_to_touch(m.clip.clip, range.last, m.speed), to = frames_to_touch(m.clip.clip, range.first, m.speed);
  for (int32_t n = from; n <= to; ++n)
    if (from = n; right_height(n)) break;
  for (int32_t n = to; n > from; --n)
    if (to = n; right_height(n)) break;
  c.skipped = range.first;
  if (!comes_by(c, m, from, to, result)) return fails();

  const auto length = [](const TrapFit& f) { return (f.miss.y * f.miss.y + f.miss.x * f.miss.x) + f.miss.z * f.miss.z; };
  const auto level = [](const Vec3& v) { return v.z * v.z + v.x * v.x; };
  const auto put_right = [](float v) { return std::fabs(v) < 0.5f; };
  const auto slow = [&](float step) { return std::fabs(kmh_from(step, rate())) < 0.2f; };
  const auto side_allowed = [&](float x) {                       // 0x14085BDC0
    if (put_right(x)) return true;
    const float own = c.own_step.x, most = slow(own) || own > 0.0f ? m.pace.to_right : m.pace.sideways_slower, least = !slow(own) && own > 0.0f ? m.pace.sideways_slower : m.pace.to_left;
    return x >= -least && most >= x;
  };
  const auto ahead_allowed = [&](float z) {                      // 0x14085BEB0
    if (put_right(z)) return true;
    const float own = c.own_step.z, most = slow(own) || own > 0.0f ? m.pace.faster : m.pace.slower, least = !slow(own) && own > 0.0f ? m.pace.slower : m.pace.backwards;
    return z >= -least && most >= z;
  };

  // First the longest movement and the shortest one.
  c.skipped = skipped_for(to, m.clip.clip, m.speed);
  TrapFit best = at(c, m), now = best;
  bool found = best.verdict == TrapVerdict::fits;
  int32_t skipped = found ? c.skipped : range.first;
  Vec3 before = now.near() ? now.miss : Vec3{100.0f, 0.0f, 100.0f};
  const bool nearly = now.near();
  c.skipped = skipped_for(from, m.clip.clip, m.speed);
  now = at(c, m);
  if (now.verdict == TrapVerdict::fits && !(found && length(now) > length(best))) best = now, found = true, skipped = c.skipped;
  if (now.near() && !found && nearly) {
    // When both miss it far on the same side, so does everything between them.
    const auto same_side = [](float a, float b) {
      const float low = std::min(a, b), high = std::max(a, b);
      return std::fabs(low) >= 1.0f && std::fabs(high) >= 1.0f && (low >= 0.0f || high <= 0.0f);
    };
    const auto only_ahead = [](int32_t reason) { return reason >= kNotFastEnough && reason <= kTooFast; };
    if ((same_side(before.x, now.miss.x) && !only_ahead(best.reason) && !only_ahead(now.reason)) || (same_side(before.z, now.miss.z) && best.reason != kAside && now.reason != kAside)) {
      result = now, result.take_better(best), result.verdict = TrapVerdict::none;
      return fails();
    }
  }
  int32_t tried = to;
  for (int32_t n = range.first + 1; n < range.last; ++n) {
    c.skipped = n;
    const int32_t frames = frames_to_touch(m.clip.clip, n, m.speed);
    if (frames == tried || frames == from || frames == to) continue;
    tried = frames;
    now = at(c, m);
    if (now.verdict == TrapVerdict::fits) {
      if (found && length(now) > length(best)) break;
      best = now, found = true, skipped = n;
    } else if (found) {
      continue;
    } else {
      best.take_better(now);
      if (now.near()) {
        const bool side = side_allowed(now.miss.x), ahead = ahead_allowed(now.miss.z);
        if ((!side && side_allowed(before.x)) || (!ahead && ahead_allowed(before.z))) break;
        if ((!side || !ahead) && level(now.miss) > level(before)) break;
      }
    }
    if (now.near()) before = now.miss;
  }
  result = best;
  if (!found) return fails();
  c.skipped = skipped;
  c.place = result.placed ? std::optional(result.place) : std::nullopt;
  c.turn = result.turn;
  if (result.contact == 3) c.contact = 3, c.from_above = true;   // 0x14084F080
  if (result.contact == 5) c.contact = 5, c.from_below = true;
  c.way_after = way_after(c, m.clip);
  c.step = result.step;
  return true;
}

}  // namespace pes::match
