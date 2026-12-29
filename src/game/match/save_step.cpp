#include "match/save_step.h"

#include <algorithm>
#include <cmath>
#include <initializer_list>

#include "match/ball_reach.h"

namespace pes::match {
namespace {

using math::turn;
using math::turned;
using math::wrapped_degrees;

constexpr bool among(int32_t v, std::initializer_list<int32_t> list) { return std::ranges::find(list, v) != list.end(); }
float sign(float v) { return 0.0f > v ? -1.0f : 1.0f; }
float with_sign(float v, float size) { return sign(v) * size; }

// From one direction towards another, `most` degrees at most. 0x140A928C0
float turned_towards(float from, float to, float most) {
  const float by = turn(from, to), side = sign(by);
  return wrapped_degrees(std::fmin(by * side, most) * side + from);
}
// The same on the side that `by` says, also when that is the long way round. 0x140A92AB0
float turned_by(float from, float to, float by) {
  float left = turn(from, to);
  if (left * by < 0.0f) left -= sign(left) * 360.0f;
  return wrapped_degrees(from + (std::fabs(by) > std::fabs(left) ? left : by));
}

// While he turns: slowly or hardly moving.
int32_t slow_turn(const StepSituation& s, float by, float from_step, int32_t reach) {
  const float size = std::fabs(by);
  const Vec3& ball = s.from_turned;
  const bool same_side = sign(by) == sign(ball.x);
  int32_t code = kNoStep;
  if (size >= 157.5f && s.ahead_kmh >= 11.0f) {
    code = 42;
  } else if (size >= 67.5f) {
    if (same_side) code = size >= 135.0f ? 23 : 22;
    else if (reach < 3) code = reach <= 1 && std::fabs(ball.x) > 1.0f ? 23 : 22;
    else code = s.wanted.height >= 2 ? 32 : 31;
  } else if (size >= 22.5f) {
    if (from_step > 80.0f || reach <= 1) code = 21;
    else if (same_side) code = 29;
    else code = reach <= 3 || s.aside_kmh < 5.0f ? 21 : 27;
  }
  if (s.ahead_kmh >= 11.0f && from_step > 100.0f && code != 42) {
    if (same_side && size > 45.0f) return ball.z < 0.0f ? 30 : 28;
    if (size < 30.0f) return std::fabs(s.aside_kmh) <= 13.5f ? 26 : 25;
  }
  return code;
}

int32_t fast_turn(const StepSituation& s, float by, float from_step, int32_t reach) {
  const float size = std::fabs(by);
  const Vec3& ball = s.from_turned;
  const bool same_side = sign(by) == sign(ball.x);
  int32_t code = kNoStep;
  if (size >= 157.5f) code = reach <= 1 || same_side ? 42 : 37;
  else if (size >= 112.5f) code = 41;
  else if (size >= 67.5f) code = reach < 4 ? (reach <= 2 ? 23 : 40) : same_side ? 36 : 35;
  else if (size >= 22.5f) code = reach < 4 || same_side || ball.z >= 1.0f ? 39 : 34;
  if (from_step > 100.0f && code != 42) {
    if (same_side && size > 45.0f) return 38;
    if (size < 30.0f) return 43;
  }
  return code;
}

// The clip's own turn, as far as he really turns with it: a clip for a quarter turn serves from 45 degrees on.
float turn_of_clip(int32_t clip, float angle) {
  const float size = std::fabs(angle);
  if (size > 135.0f) return clip == 1927 ? with_sign(angle, 180.0f) : angle;
  return with_sign(angle, size > 90.0f ? 155.0f : size > 45.0f ? 110.0f : 65.0f);
}

constexpr std::array<int16_t, kNoStep> kStepClips{1886, 1884, 1893, 1885, 1887, 1888, 4357, 4212, 1889, 1892, 1932, 1933, 1891, 1894, 1896, 1895, 1897, 1898, 1890, 1901, 1908, 1905, 1906, 1907,
                                                  1916, 1917, 4358, 1918, 1919, 1921, 1922, 1920, 1915, 1909, 1910, 1911, 1912, 1913, 1914, 1924, 1925, 1926, 1927, 1923, 1928, 1929, 1930, 1931};

class Step {
 public:
  Step(const StepSituation& s, int32_t available, int32_t manner) : s(s), info(s.animation.info), available_(available), manner_(manner), away_(has(s.flags, SaveFlag::turns_away)), turning_(has(s.flags, SaveFlag::turns_first)) {}
  FirstStep run();

 private:
  const StepSituation& s;
  const anim::MotionInfo& info;
  const int32_t available_, manner_;
  const bool away_;          // he turns his back
  bool turning_;             // to the new facing
  float turn_ = 0;           // that the choice counts with
  bool against_way_ = false; // the ball lies against the way he runs
  bool settled_ = false;     // the choice is not to be changed for want of time

  int32_t clip_frames(int32_t clip) const { return anim::match_frames(info.ends.at(clip).blend_out, 1.0f, s.rate); }
  int32_t whole_rate() const { return static_cast<int32_t>(s.rate); }
  int32_t rounded(float seconds) const { return static_cast<int32_t>(s.rate * seconds + 0.5f); }
  bool head_left() const { return turn(s.facing, direction(s.place, s.head)) < 0.0f; }  // 0x14401E8A0

  void limit_turn();
  bool replace_code(int32_t& code) const;
  int32_t enough_time(int32_t code) const;
  void set_facing(FirstStep& r) const;
  int32_t whole_frames(const FirstStep& r) const;
  int32_t least_frames(const FirstStep& r) const;
  void set_way(FirstStep& r) const;
};

void Step::limit_turn() {
  turn_ = s.turn;
  if (available_ <= whole_rate() >> 2 && std::fabs(turn_) < 45.0f) turn_ = turn_ <= 22.0f ? std::max(-22.0f, turn_) : 22.0f;
  if (available_ <= 0 && s.body * -0.3f > s.from_turned.z) {
    const float size = std::fabs(turn_);
    if (size >= 157.5f) turn_ = with_sign(turn_, 156.5f);
    else if (size >= 67.5f) turn_ = with_sign(turn_, 66.5f);
    else if (size >= 22.5f) turn_ = with_sign(turn_, 21.5f);
    if (has(s.flags, SaveFlag::ball_behind) && has(s.flags, SaveFlag::penalty) && std::fabs(turn_) >= 22.5f) turn_ = with_sign(turn_, 21.5f);
    settled_ = true;
  }
  if (s.clip == 2233) turn_ = with_sign(turn_, 22.5f);
}

// What overrules the choice. False: no step at all.
bool Step::replace_code(int32_t& code) const {
  const int32_t reach = s.wanted.reach, height = s.wanted.height, depth = s.wanted.depth;
  const float x = s.from_turned.x, z = s.from_turned.z, aside = std::fabs(s.aside_kmh);
  if (away_) {
    if (depth >= 2) code = 45;
    else if (reach < 3) code = 44;
    else code = (head_left() ? x <= 0.0f : x >= 0.0f) ? 47 : 46;
    return true;
  }
  if (s.close || (s.kind == SaveKind::runs_out && z > s.body)) {
    if (!has(s.flags, SaveFlag::looks_away)) {
      if (s.ahead_kmh < 5.0f) code = aside >= 8.0f ? 20 : 19;
      else if (!(code >= 39 && code <= 42)) code = kNoStep;
    }
    return available_ > 1 || code == 20;
  }
  bool forward = false;
  if (reach <= 3 && depth >= 1 && aside < 5.0f && among(code, {4, 5, 7, 8, 24})) forward = z > s.body * 0.8f;
  if (reach == 0 && depth >= 2 && std::fabs(turn_) < 20.0f) forward = true;
  if ((s.close || s.other_close) && s.body * 1.3f > z && (s.kind != SaveKind::catches || depth < 2 || height < 10)) forward = false;
  if (s.clip == 1894) forward = false;
  if (depth >= 2 && s.ahead_kmh < 5.0f && aside > 11.0f) {
    code = 20;
  } else if (forward) {
    code = 18;
    return !(available_ <= 1 && s.ahead_kmh > 16.0f) && !(s.ahead_kmh > 5.0f);
  } else if (code == 25 && static_cast<float>(available_) >= static_cast<float>(whole_rate()) * 0.4f && height <= 6) {
    code = 9;
  }
  return true;
}

// A step that would last until he has to meet the ball gives way to a shorter one. In the last moments before that he keeps it: the original compares without
// a sign, so that less than no time counts as endless.
int32_t Step::enough_time(int32_t code) const {
  const int32_t clip = step_clip(code), left = s.frames - whole_rate() / 10;
  if (clip == anim::kNoClip || settled_ || left < 0 || clip_frames(clip) < left) return code;
  if (clip == 1907) return 40;
  if (clip == 1915) return 27;
  if ((clip == 1927 || clip == 1913) && s.from_start.z > std::fabs(s.from_turned.x)) return clip == 1927 ? 40 : 35;
  return code;
}

void Step::set_facing(FirstStep& r) const {
  float angle = static_cast<float>(info.turns.at(r.clip).angle);
  r.mirrored = angle * turn_ < 0.0f;
  const float to_way = turn(s.facing, s.way);
  if (std::fabs(angle) > 135.0f && r.clip == 1927 && std::fabs(to_way) > 45.0f) {
    angle = with_sign(angle, 180.0f);
    r.mirrored = to_way * angle < 0.0f;
    angle = with_sign(to_way, 180.0f);
  } else {
    angle = turn_of_clip(r.clip, angle);
  }
  if (r.mirrored) angle = -angle;
  r.facing = turned_by(s.facing, s.new_facing, angle);
  if (sign(angle) == sign(to_way)) r.facing = turned_towards(r.facing, s.new_facing, std::fabs(to_way));
}

int32_t Step::whole_frames(const FirstStep& r) const {
  int32_t frames = r.clip == 1887 ? anim::match_frames(info.cancels.at(1887).frame, 1.0f, s.rate) : clip_frames(r.clip);
  if (r.clip == 1890 && s.kind != SaveKind::catches) frames = 3 * frames / 4;
  if (r.clip == 1888 && s.ahead_kmh > 11.0f) frames >>= 2;
  if (r.clip == 1897 && !(r.mirrored ? s.from_turned.x <= 0.0f : s.from_turned.x >= 0.0f)) frames = 2 * frames / 3;
  if (r.clip == 1898) frames = 8 * frames / 10;
  if (r.clip == 1911 && s.kind == SaveKind::parries) frames = 9 * frames / 10;
  return frames;
}

int32_t Step::least_frames(const FirstStep& r) const {
  const int32_t whole = r.whole, reach = s.wanted.reach;
  const float aside = std::fabs(s.aside_kmh), x = std::fabs(s.from_turned.x);
  const bool at_once = has(s.flags, SaveFlag::close) || s.other_close;
  int32_t least = rounded(0.03f);
  switch (r.code) {
    case 9: case 25: case 26: case 28: case 30: case 36: case 38: case 43: {
      const float speed = s.ahead_kmh > 11.0f ? s.ahead_kmh : aside;
      float part = speed > 0.0f ? speed < 16.0f ? speed * 0.0625f : 1.0f : 0.0f;
      if (reach >= 4) part += 0.5f;
      least = static_cast<int32_t>(std::fmin(1.0f, part) * 0.5f * static_cast<float>(whole) + static_cast<float>(5 * whole / 10));
      break;
    }
    case 11: least = rounded(0.4f); break;
    case 12: least = rounded(0.3f); break;
    case 24: least = rounded(0.05f); break;
    case 16: case 17: case 27: case 29:
      if (!turning_) break;
      if (at_once) least = 9 * whole / 10;
      else least = (r.code == 16 && std::fabs(turn_) < 45.0f) || (r.code == 17 && std::fabs(turn_) < 90.0f) ? 4 * whole / 10 : 6 * whole / 10;
      break;
    case 18: if (s.ahead_kmh < 5.0f) least = 3 * whole / 10; break;
    case 19: least = 0; break;
    case 21: case 22: case 37: case 39: case 40: case 41: least = whole; break;
    case 44: case 45: least = 3 * whole >> 2; break;
    case 46: least = reach <= 3 ? whole >> 1 : 2 * whole / 3; break;
    case 47: least = reach > 3 ? whole >> 1 : whole / 3; break;
    default: if (turning_) least = at_once ? whole : 8 * whole / 10; break;
  }
  if (against_way_ && !turning_) least = std::max(least, rounded(0.1f));

  const float far = s.body * 1.7f;
  if (reach == 3) {
    if (x > far) least = std::max(least, rounded(!against_way_ && aside > 11.0f ? 0.05f : 0.1f));
  } else if (reach == 4 || reach == 5 || ((r.code == 4 || r.code == 5) && std::fabs(s.from_start.x) > far)) {
    const float seconds = against_way_ ? 0.17f : aside > 11.1f ? 0.05f : aside <= 5.0f ? 0.14f : r.code == 10 ? 0.13f : 0.09f;
    least = std::max(least, rounded(seconds));
  } else if ((r.code == 4 || r.code == 5) && s.ahead_kmh > 16.0f && !s.close) {
    least = std::max(least, rounded(0.05f));
  }
  const auto now = static_cast<float>(info.turns.at(s.clip).angle);
  if (has(s.flags, SaveFlag::looks_away)) least = std::max(least, 5 * whole / 10);
  else if (s.clip == 1845 || now >= 40.0f) least = std::max(least, 4 * whole / 10);
  else if (now > 30.0f) least = std::max(least, 3 * whole / 10);

  if (std::fabs(turn_) >= 22.0f) least = std::max(least, whole_rate() / 18);
  return least + std::min((100 - s.skill) / 15 * whole_rate() / 48, rounded(0.07f));
}

void Step::set_way(FirstStep& r) const {
  const int32_t runs_on = std::min(whole_rate() >> 3, r.frames >> 1);
  Vec3 slides = scaled(s.step, static_cast<float>(runs_on));
  if (const float over_ground = slides.x * slides.x + slides.z * slides.z; std::sqrt(over_ground) > 0.3f) {
    const float size = std::sqrt(slides.y * slides.y + slides.x * slides.x + slides.z * slides.z);
    slides = {slides.x / size * 0.3f, slides.y / size * 0.3f, slides.z / size * 0.3f};
  }
  slides = turned(slides, wrapped_degrees(-1.0f * wrapped_degrees(s.facing)));
  Vec3 way = whole_way(s.animation, r.clip, r.mirrored, s.body) + slides;
  const float across = turned(way, wrapped_degrees(wrapped_degrees(s.facing) - r.facing)).x, x = s.from_turned.x;
  const bool same_side = sign(x) == sign(across);
  if (same_side && (r.clip == 1889 || r.clip == 1916) && std::fabs(across) > std::fabs(x)) {
    const float too_far = across / x;
    if (static_cast<float>(r.frames) / static_cast<float>(r.whole) * too_far > 0.9f) {
      r.frames = static_cast<int32_t>(1.0f / too_far * static_cast<float>(r.frames));
      r.frames = r.frames > r.whole ? r.whole : std::max(r.frames, r.least);
    }
  }
  const int32_t tenth = std::max(10 * r.frames / r.whole - 1, 0);
  if (const auto ways = step_ways(); tenth < 10) {
    if (const auto at = std::ranges::find(ways, r.clip, &StepWay::clip); at != ways.end()) {
      const auto n = static_cast<size_t>(tenth);
      way = {(r.mirrored ? at->x[n] * -1.0f : at->x[n]) + slides.x, way.y + slides.y, at->z[n] + slides.z};
    }
  }
  if (same_side && r.clip == 1908 && std::fabs(way.x) > std::fabs(x)) {  // not past the ball, but not much shorter either
    const float least = way.x - with_sign(way.x, 0.6f);
    way.x = way.x >= 0.0f ? std::max(least, x) : std::min(least, x);
  }
  way = turned(way, s.facing);
  if ((r.clip == 1897 || r.clip == 1908) && s.half_length > std::fabs(s.place.x) && std::fabs(way.x + s.place.x) > s.half_length - 0.21737187f) way.x *= 0.2f;
  r.way = way;
}

FirstStep Step::run() {
  FirstStep r;
  if (std::ranges::none_of(std::array{SaveFlag::on_his_way, SaveFlag::sidesteps, SaveFlag::runs_across, SaveFlag::turns_first, SaveFlag::slow_aside, SaveFlag::turns_away}, [&](SaveFlag f) { return has(s.flags, f); })) return r;
  limit_turn();
  const Vec3 to_ball = s.ball - s.place;
  const float ball_way = math::direction_degrees(to_ball);
  const float from_step = std::fabs(turn(math::direction_degrees(s.recent_step), ball_way));
  against_way_ = from_step > 120.0f && std::fabs(s.aside_kmh) > 5.0f;
  int32_t code = choose_step(s, turn_, from_step, manner_);
  if (!replace_code(code)) return r;
  if (s.kind == SaveKind::runs_out && among(code, {24, 25, 33})) code = kNoStep;
  code = enough_time(code);
  const int32_t clip = s.kind == SaveKind::reacts && code == 43 ? anim::kNoClip : step_clip(code);
  if (clip == anim::kNoClip) return r;

  r.clip = clip, r.code = code;
  const bool plain = clip == 1932 || clip == 1933 || away_ || !turning_ || std::fabs(static_cast<float>(info.turns.at(clip).angle)) < 10.0f;
  if (plain) {
    turning_ = false;
    r.facing = s.facing;
    r.mirrored = away_ && clip != 1932 && clip != 1933 ? head_left() : has(s.flags, SaveFlag::mirrored);
  } else {
    set_facing(r);
  }
  r.whole = r.frames = whole_frames(r);
  r.least = rounded(0.03f);
  if (manner_ != 5) {
    r.least = least_frames(r);
    r.frames = std::min(std::max(available_, r.least), r.whole);
  }
  if (plain && r.frames != 0) {
    const float most = away_ ? 2.5f : 2.0f;
    float each = s.turn / static_cast<float>(r.frames);
    if (std::fabs(each) > most) each = with_sign(each, most);
    r.facing = wrapped_degrees(wrapped_degrees(s.facing) + static_cast<float>(r.frames) * each);
  }
  set_way(r);
  if (code == 44 || code == 45) r.facing = turned_towards(r.facing, direction(r.way + s.place, s.ball), 10.0f);
  return r;
}

}  // namespace

int32_t step_clip(int32_t code) { return code < kNoStep ? kStepClips[static_cast<size_t>(code)] : anim::kNoClip; }

int32_t choose_step(const StepSituation& s, float by, float from_step, int32_t manner) {
  if (s.no_steps) return kNoStep;
  const Vec3& ball = s.from_turned;
  const float size = std::fabs(by), aside = std::fabs(s.aside_kmh);
  const int32_t reach = manner != 4 ? s.wanted.reach : 0, height = s.wanted.height;
  const auto to_the_side = [&] { return aside <= 13.5f ? 26 : 25; };
  if (has(s.flags, SaveFlag::turns_first)) {
    int32_t code = kNoStep;
    if (s.ahead_kmh >= 16.0f) {
      code = fast_turn(s, by, from_step, reach);
    } else if (s.ahead_kmh <= 5.0f && aside <= 5.0f) {
      if (size >= 67.5f) return 17;
      if (size >= 22.5f) return sign(by) == sign(ball.x) && ball.z < 0.0f && std::fabs(ball.x) > 0.1f ? 29 : 16;
    } else {
      code = slow_turn(s, by, from_step, reach);
    }
    if (code != kNoStep) return code;
  }
  const bool runs = has(s.flags, SaveFlag::runs_across);
  int32_t code = kNoStep;
  if (reach <= 1 && s.body * 0.5f > std::fabs(ball.x) && s.ahead_kmh < 8.0f && aside <= 8.0f) return runs ? 26 : height >= 8 ? 5 : 4;
  if (size <= 90.0f) {
    if (reach > 3) {
      if (ball.z > 0.5f && s.ahead_kmh >= 5.0f) code = 33;
      else if ((reach >= 5 && manner != 1 && manner != 2) || manner == 3) code = 11;
      else code = (aside > 11.0f && ball.z < 0.0f) || std::fabs(ball.z) >= 0.55f || !has(s.flags, SaveFlag::slow_aside) || manner == 1 || manner == 2 ? 24 : 10;
    } else if (ball.z <= 0.2f) {
      code = aside > 2.5f || reach >= 3 ? 7 : height <= 5 ? 6 : height >= 8 ? 5 : 4;
    } else {
      code = aside <= 5.0f ? 8 : reach > 1 ? 24 : 20;
    }
  }
  if (runs || (from_step > 90.0f && aside > 8.0f && size < 30.0f && reach >= 1)) return to_the_side();
  return code;
}

FirstStep first_step(const StepSituation& s, int32_t available, int32_t manner) { return Step(s, available, manner).run(); }

}  // namespace pes::match
