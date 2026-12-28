#include "match/trap_touch.h"

#include <algorithm>
#include <cmath>

#include "match/trap_rules.h"
#include "math/ramp.h"

// The original has no fused multiply-add. Operation order follows it throughout: regrouping a sum changes the last bit.
#pragma STDC FP_CONTRACT OFF

namespace pes::match {
namespace {

using math::table_sine;
using math::turned;
using math::unit;
using math::wrapped_degrees;

constexpr int32_t kStays = 0, kGoesOn = 1, kRunsOn = 2;  // pace after the touch
constexpr float kTurn = 6.2831855f;                      // radians
constexpr float kLying = 0.13868593f;                    // metres: a ball lower than this lies on the ground (its radius and 3 cm)

Vec3 turned_by(const Vec3& v, float degrees) { return turned(v, wrapped_degrees(degrees)); }  // 0x1404BCAD0
float squared3(const Vec3& v) { return (v.y * v.y + v.x * v.x) + v.z * v.z; }

class Touching {
 public:
  Touching(const TrapMemory& memory, const PlayerMovement& motion, const TouchAround& around, MatchRandom& random)
      : m(memory), p(motion), around(around), view(around.trap.view), s(around.trap.view.around), info(s.animation.info), rules(motion, around.trap.view), random(random),
        clip{motion.clip, motion.mirrored}, ball(s.ball.point(1).position), in(s.ball.step(1, s.match.rate)) {}

  TrapTouch solve();         // 0x14085E3C0
  KickRecord to_next();      // 0x14079BD10, a touch that is not the last

 private:
  const TrapMemory& m;
  const PlayerMovement& p;
  const TouchAround& around;
  const TrapView& view;
  const MoveSituation& s;
  const anim::MotionInfo& info;
  const TrapRules rules;
  MatchRandom& random;
  const anim::Choice clip;
  const Vec3 ball, in;       // where it is in the next frame, and its step there

  Vec3 normal, foot;         // TouchBody, with what the ball's own way changes of them
  float rise = 0;            // of the ball after the touch, metres per frame
  Vec3 spin;                 // as launch_ball takes it, but relative to the direction of `normal`
  bool asked_long = false;
  int32_t asked = 0;         // trap_pace of the request, when he goes about where he means to
  const TrapConstants::Touch& constants = view.constants.after_touch;

  float rate() const { return s.match.rate; }
  float per(float kmh) const { return per_frame(kmh, rate()); }
  float body() const { return s.height / 180.0f; }
  int32_t touches() const { return static_cast<int32_t>(info.touches.of(clip.clip).size()); }
  int32_t part() const {     // 0x1406B0180: 1 to 3 the left leg, 4 to 6 the right one
    const int32_t of = info.touches.at(clip.clip, static_cast<size_t>(view.touch)).part;
    return !clip.mirrored ? of : of >= 1 && of <= 3 ? of + 3 : of >= 4 && of <= 6 ? of - 3 : of;
  }

  // Where to.
  float general_length() const;                      // 0x140855D70
  float length() const;                              // 0x14084BBD0
  struct Aside { float side = 0, further = 0; };
  std::optional<Aside> aside() const;                // 0x1408495B0
  Vec3 drift() const;                                // 0x1406E93C0
  Vec3 place() const;                                // 0x1408626D0
  float share_on_pitch(const Vec3& to, float least, Vec3& inside) const;  // 0x140860B30

  // How.
  void meet();                                       // 0x140860240
  void lift(const Vec3& in);                         // 0x14084B4A0
  bool lifts_by_clip(const Vec3& in);                // 0x1408565D0
  void lift_usual(const Vec3& in) { if (!lifts_by_clip(in)) rise = in.y * 0.5f; }  // 0x140855D10
  void push_down(const Vec3& in);                    // 0x144035D30
  void lift_ahead(const Vec3& in);                   // 0x140856370
  bool lift_aside(const Vec3& in);                   // 0x1408560F0
  bool lift_slow(const Vec3& in);                    // 0x140855B30

  BallState fly(const Vec3& from, const Vec3& velocity, const Vec3& spin, int32_t frames) const;
  float frames_to_place() const;                     // 0x140862370
  template <typename Spin>
  float search_speed(float distance, float frames, Spin spin_at) const;  // 0x14085C550, 0x140862CE0
  float speed_after_bounce() const;                  // 0x140862AE0
  Vec3 spin_of(const Vec3& velocity, float direction, float kept) const;  // 0x140875710

  // How well.
  float control() const;                             // 0x140862530
  float mean(int32_t count) {                        // 0x140861060
    float sum = 0;
    for (int32_t n = 0; n < count; ++n) sum += static_cast<float>(random.below(27277)) / 27277.0f;
    return sum / static_cast<float>(count);
  }
  void err(Vec3& velocity);                          // 0x1408614C0
};

float Touching::general_length() const {
  if (constants.single.applies != 0) {
    float metres = constants.single.metres;          // 0x1408568F0 for a speed of 0
    if (m.pace_after == kGoesOn && asked == kRunsOn) metres += constants.single.asked_runs_on;
    return asked_long ? constants.single.asked_long + metres : metres;
  }
  if (m.pace < 0 || m.pace > 4 || m.pace_after < 0 || m.pace_after > 2) return 0.0f;
  const TrapConstants::Touch::ByPace& of = m.pace <= 1 ? constants.walking : m.pace <= 3 ? constants.running : constants.sprinting;
  const auto times = [](float metres, const TrapConstants::Touch::Factor& f) {
    metres *= f.share;
    if (!(metres > f.least)) metres = f.least;
    return f.most > metres ? metres : f.most;
  };
  if (m.pace_after == kStays) return asked == kRunsOn ? static_cast<float>(static_cast<double>(of.stays) + 1.5) : of.stays;
  float metres = m.pace_after == kGoesOn ? of.goes_on : of.runs_on;
  if (m.pace_after == kGoesOn) {
    if (asked == kRunsOn) metres = times(metres, constants.asked_runs_on);
    if (asked == kRunsOn && m.pace <= 1 && m.height == 1) metres += 0.25f;
  }
  return asked_long ? times(metres, constants.asked_long) : metres;
}

float Touching::length() const {
  if (const auto own = trap_length(clip.clip); own && (own->when == TrapLength::When::always || (own->when == TrapLength::When::in_dribble) == (m.comes == BallComes::dribble)))
    return own->alone ? own->metres : general_length() + own->metres;
  if (!around.trap.next.chases) return general_length();
  return m.pace_after == kStays ? constants.chasing.stays : m.pace_after == kGoesOn ? constants.chasing.goes_on : m.pace_after == kRunsOn ? constants.chasing.runs_on : 0.0f;
}

// Clips after which the ball goes further aside than his body, or that send it further.
std::optional<Touching::Aside> Touching::aside() const {
  if (clip.clip == 1079) return Aside{clip.mirrored ? -75.0f : 75.0f, -0.35f};
  const float off = math::turn(m.way_after, m.aim);
  if (22.5f > std::fabs(off)) return {};
  float further = 0;
  switch (clip.clip) {
    case 591: case 717: case 3341: case 3390: case 3405: case 3406: case 3409: case 3414: case 3437: case 3471: case 3488: case 3500: case 3515: break;
    case 697: case 3501: case 3509: case 3523: further = 0.5f; break;
    default: return {};
  }
  struct Range { int32_t clip; float least, most; };  // 0x140852C00
  constexpr Range kRanges[] = {{580, -60.0f, 45.0f}, {591, -45.0f, 0.0f}, {717, -10.0f, 0.0f}, {3341, -90.0f, 90.0f}, {3390, -10.0f, 10.0f}, {3405, 0.0f, 22.5f},
                               {3406, -22.5f, 0.0f}, {3409, -22.5f, 22.5f}, {3414, -22.5f, 0.0f}, {3437, -10.0f, 22.5f}, {3471, -10.0f, 0.0f}, {3488, -22.5f, 22.5f},
                               {3500, -45.0f, 45.0f}, {3501, -70.0f, 90.0f}};
  float side = clip.mirrored ? -off : off;
  for (const Range& r : kRanges)
    if (r.clip == clip.clip) side = side <= r.least ? r.least : r.most > side ? side : r.most;
  return Aside{clip.mirrored ? -side : side, further};
}

// What he moves beyond the clip's way until it is over: his step now is another than the clip's, and passes into it.
Vec3 Touching::drift() const {
  const TouchBody& of = around.body;
  const int32_t last = touches() - 1;
  if (last < 0) return {};
  const float own = info.touches.at(clip.clip, static_cast<size_t>(last)).body_angle * (clip.mirrored ? -1.0f : 1.0f);
  const Vec3 of_clip = step_at_touch(s.animation, clip.clip, clip.mirrored, last, 1.0f, body(), rate());
  const Vec3 now = of.glide_step ? Vec3{of.glide_step->x, 0.0f, of.glide_step->z} : p.position - p.position_before;
  const Vec3 step = turned(now, wrapped_sum(wrapped_degrees(of.turned.value_or(p.facing) * -1.0f), wrapped_degrees(own))) - of_clip;

  const int32_t slides = std::max(of.slide, 0);
  const int32_t rest = static_cast<int32_t>(static_cast<float>(anim::match_frames(info.ends.at(clip.clip).blend_out, 1.0f, rate()) - s.clip_frames) / p.play_speed + 0.5f);
  if (slides >= rest) return scaled(step, static_cast<float>(slides));
  const int32_t left = rest - slides;
  int32_t settles = of.settling;
  if (settles <= 0 && of.most_change > 0.0f) {
    const Vec3 own_step = p.position - p.position_before;
    const float kmh = kmh_from(std::sqrt(own_step.z * own_step.z + own_step.x * own_step.x), rate());
    settles = static_cast<int32_t>(std::fabs(kmh - kmh_from(std::sqrt(of_clip.x * of_clip.x + of_clip.z * of_clip.z), rate())) / of.most_change + 0.5f);
  }
  settles = std::max(settles, 1);
  const float share = settles > left ? 1.0f - static_cast<float>(left) * 0.5f / static_cast<float>(settles) : 0.5f;
  return scaled(step, static_cast<float>(settles - 1) * share + static_cast<float>(slides));
}

Vec3 Touching::place() const {
  const auto to_side = aside();
  const float metres = (to_side.value_or(Aside{}).further + length()) * body();
  const Vec3 rest = drift() + whole_way(s.animation, clip.clip, clip.mirrored, body());
  const Vec3 after = turned(rest - clip_way(s.animation, clip.clip, clip.mirrored, touches() - 1, body()), m.touch_way);
  if (one_of(clip.clip, {621, 642, 1798}) || std::fabs(half_turn(m.wanted_turn)) <= 90.0f)  // 0x1408492A0
    return (after + p.position) + turned({view.left_footed ? 0.25f : -0.25f, 0.0f, metres}, p.way);
  Vec3 ahead = turned({0.0f, 0.0f, metres}, p.way);
  if (to_side) ahead = turned_by(ahead, to_side->side);
  const float x = ((after.x + p.position.x) + ahead.x) - ball.x, z = ((after.z + p.position.z) + ahead.z) - ball.z;
  // From the ball into the direction he goes, as far as that place lies along it.
  TrapChoice c;
  c.facing = m.turns_from, c.turn = m.turn, c.wanted_turn = m.wanted_turn;
  const Vec3 way = turned({0.0f, 0.0f, 1.0f}, wrapped_sum(rules.way_after(c, clip), to_side.value_or(Aside{}).side));
  const float along = way.x * x + way.z * z;
  return {way.x * along + ball.x, along * 0.0f + ball.y, way.z * along + ball.z};
}

// The part of the way from the ball that stays inside the lines, and where it ends. The original keeps only the later of two shares.
float Touching::share_on_pitch(const Vec3& to, float least, Vec3& inside) const {
  const float line = s.match.pitch.goal.line - 0.4f, side = s.match.pitch.half_width - 0.4f;
  float share = 1.0f;
  inside = to;
  if (std::fabs(to.x) > line && std::fabs(to.x) - std::fabs(ball.x) > 0.0f) {
    share = std::min(1.0f, std::max(((0.0f > to.x ? -line : line) - ball.x) / (to.x - ball.x), least));
    inside.z = (to.z - ball.z) * share + ball.z, inside.x = (to.x - ball.x) * share + ball.x;
  }
  if (std::fabs(inside.z) > side && std::fabs(to.z) - std::fabs(ball.z) > 0.0f) {
    share = std::min(1.0f, std::max(((0.0f > inside.z ? -side : side) - ball.z) / (to.z - ball.z), least));
    inside.x = (to.x - ball.x) * share + ball.x, inside.z = (to.z - ball.z) * share + ball.z;
  }
  return share;
}

void Touching::meet() {
  normal = around.body.normal, foot = around.body.velocity;
  const Vec3& v = s.ball.velocity;
  if (one_of(clip.clip, {956, 1798, 1800, 1802, 3335, 3371, 3509, 3516, 3518, 3543, 3551, 3558, 3665, 3666, 3667})) {
    if (!(0.0f > v.y)) return;
    foot = scaled({v.x / rate(), v.y / rate(), v.z / rate()}, 0.8f), normal = unit(scaled(v, -1.0f));
    return;
  }
  if (!(v.z * v.z + v.x * v.x > 1.9290125f)) return;
  normal = unit(scaled(normal, 0.6f) + scaled(unit(scaled(v, -1.0f)), 0.4f));
  if (one_of(static_cast<int32_t>(m.comes), {0, 7, 9})) foot = scaled(foot, 0.7f) + scaled({v.x / rate(), v.y / rate(), v.z / rate()}, 0.3f);
}

bool Touching::lifts_by_clip(const Vec3& in) {
  switch (clip.clip) {
    case 620: case 640:
      if (m.contact != 1 && m.contact != 3) return false;
      [[fallthrough]];
    case 932: case 1080: case 1222: case 1224: rise = 0.0f; return true;
    case 3361: case 3369: case 3493: rise = in.y * 0.4f; return true;
    case 3390: rise = in.y * 0.25f; return true;
    case 3564: case 3611: rise = in.y * 0.5f; return true;
    case 3586: case 3596: rise = in.y * 0.2f; return true;
    case 3440: rise = in.y > per(3.0f) ? in.y : per(3.0f); return true;
    case 3436: rise = per(2.0f); return true;
    case 3484: rise = std::min(-(in.y * 0.6f), per(-5.0f)); return true;
    case 3474: rise = std::min(-(in.y * 0.5f), per(-4.0f)); return true;
    case 3993:
      if (!(0.0f > in.y)) return false;
      rise = in.y * 0.2f;
      return true;
    default: return false;
  }
}

void Touching::push_down(const Vec3& in) {
  rise = in.y > 0.0f ? -(in.y * 0.5f) : 0.0f;
  if (rise > per(-7.0f)) rise = per(-7.0f);
  spin.x = rules.stretched(clip.clip) ? -2.0f : -1.5f;
}

void Touching::lift_ahead(const Vec3& in) {
  if (is_for_falling_ball(m.row) || m.from_above) return void(rise = 0.0f);
  if (m.from_below) return push_down(in);
  switch (info.touches.at(clip.clip).part) {
    case 1: case 4: rise = 0.0f > in.y ? 0.0f : in.y * 0.75f; return;
    case 8: case 10:
      if (lifts_by_clip(in)) return;
      if (normal.y > -0.2f) rise = in.y > per(5.0f) ? in.y * 0.75f : per(5.0f);
      else {
        const float into = (in.y * normal.y + in.x * normal.x) + in.z * normal.z;
        rise = (in.y - (into + into) * normal.y) * 0.6f;
      }
      return;
    default: lift_usual(in);
  }
  if (m.pace == 0) rise = 0.0f > in.y ? (m.pace_after == kStays ? 0.0f : in.y * 0.3f) : in.y * 0.5f;
}

bool Touching::lift_aside(const Vec3& in) {
  if (m.from_below) return push_down(in), true;
  if (is_for_falling_ball(m.row) || m.from_above) return rise = 0.0f, true;
  if (lifts_by_clip(in)) return true;
  const bool falls = 0.0f > in.y;
  bool known = true;
  switch (clip.clip == 4389 ? 8 : info.touches.at(clip.clip).part) {
    case 1: case 4: rise = in.y * (falls ? 0.2f : 0.75f); break;
    case 2: case 5: rise = in.y * (falls ? 0.2f : 0.6f); break;
    case 7: case 8: rise = in.y * (falls ? 0.4f : 0.75f); break;
    case 10: rise = in.y * (falls ? 0.6f : 0.75f); break;
    default: known = false;
  }
  if (known && (m.stops || m.runs_on)) rise = per(6.0f) + rise;
  return known;
}

bool Touching::lift_slow(const Vec3& in) {
  if (m.from_below) return push_down(in), true;
  if (is_for_falling_ball(m.row) || m.from_above) return rise = 0.0f, true;
  if (m.height != 1) return lift_usual(in), true;
  if (m.pace_after == kRunsOn && m.runs_on) return rise = per(5.0f), spin.x = -3.0f, true;
  if (m.pace_after != kGoesOn && m.pace_after != kRunsOn) return false;
  spin.x = 2.0f;
  return true;
}

void Touching::lift(const Vec3& in) {
  if (clip.clip == 3382) return rise = 0.0f, void(spin.x = 1.0f);  // 0x140855150
  if (clip.clip >= 3485 && clip.clip <= 3493) return push_down(in);
  if (clip.clip == 3514) return void(rise = std::sqrt(squared3(in)) * -0.25f);
  if (clip.clip == 3962) return void(spin.x = -5.0f);
  bool done = false;
  switch (static_cast<int32_t>(m.comes)) {
    case 0: return lift_ahead(in);
    case 4: case 19: return void(rise = 0.0f);
    case 7: case 9: done = lift_aside(in); break;
    case 11: case 13: done = lift_slow(in); break;
    case 12: return push_down(in);
    default:
      if (m.from_below) return push_down(in);
  }
  if (!done) lift_usual(in);
}

BallState Touching::fly(const Vec3& from, const Vec3& velocity, const Vec3& turns, int32_t frames) const {
  BallState b = launch_ball(from, {velocity.x * rate(), velocity.y * rate(), velocity.z * rate()}, turns, nullptr, false, s.ball, around.ball, around.world);
  for (int32_t n = 0; n == 0 || n < frames; ++n) step_ball(b, around.ball, 1.0f / rate(), {.launch_step = n == 0});
  return b;
}

float Touching::frames_to_place() const {
  const float speed = around.trap.dribbling.clip_speed;
  const float rest = speed != 0.0f ? static_cast<float>(anim::match_frames(info.ends.at(clip.clip).blend_out, 1.0f, rate()) - s.clip_frames) / speed : 0.0f;
  return rate() * static_cast<float>(constants.later) / 60.0f + rest;
}

// The speed over the ground with which the ball has gone so far after so many frames.
template <typename Spin>
float Touching::search_speed(float distance, float frames, Spin spin_at) const {
  if (0.0001f > std::fabs(distance)) return 0.0f;
  float step = distance / frames, speed = 0.0f;
  if (step > per(100.0f)) return 0.0f;
  const auto too_far = [&] {
    const Vec3 at = fly({0.0f, ball.y, 0.0f}, {0.0f, rise, speed}, spin_at(speed), static_cast<int32_t>(frames)).position;
    return (0.0f > distance) == (0.0f > at.z) && at.x * at.x + at.z * at.z > distance * distance;
  };
  for (int32_t n = 0; n < 20; ++n) {
    speed += step;
    if (too_far()) {
      step *= 0.5f, speed -= step;
      break;
    }
    step = speed;
  }
  while (!(0.0001f > step)) {
    const bool back = too_far();
    step *= 0.5f;
    speed = back ? speed - step : speed + step;
  }
  return speed;
}

// The ball drops, and its spin alone moves it when it comes up again.
float Touching::speed_after_bounce() const {
  BallState b = launch_ball({0.0f, ball.y, 0.0f}, {}, spin, nullptr, false, s.ball, around.ball, around.world);
  bool first = true;
  do step_ball(b, around.ball, 1.0f / rate(), {.launch_step = first}), first = false;
  while (!(0.15868594f > ball.y) && !(b.velocity.y > 0.0f));
  return std::sqrt(b.velocity.z * b.velocity.z + b.velocity.x * b.velocity.x) / rate();
}

Vec3 Touching::spin_of(const Vec3& velocity, float direction, float kept) const {
  const Vec3 turns{spin.x * kTurn, spin.y * -1.0f * kTurn, spin.z * -1.0f * kTurn};
  const Vec3 given = turned(turns, math::direction_degrees(normal));
  const Vec3 off = spin_off_body({rate() * velocity.x, rate() * velocity.y, rate() * velocity.z}, {.body_normal = normal, .body_velocity = foot}, s.ball, around.world, kept);
  const Vec3 along = turned(given + off, wrapped_degrees(direction * -1.0f));
  return {along.x / kTurn, along.y / kTurn * -1.0f, along.z / kTurn * -1.0f};
}

float Touching::control() const {
  int32_t skill = (view.tight_possession + view.usual_possession) / 2;
  const int32_t leg = part();
  if ((leg >= 1 && leg <= 3 && !view.left_footed) || (leg >= 4 && leg <= 6 && view.left_footed))
    skill -= std::min(skill, static_cast<int32_t>((1.0f - math::ramp_up(static_cast<float>(around.weak_foot_accuracy), 0.0f, 3.0f)) * constants.weak_foot_loss));
  return math::ramp_up(static_cast<float>(skill), 40.0f, 99.0f) * constants.control;
}

void Touching::err(Vec3& v) {
  const Vec3 planned = v;
  float skill = control();
  const bool high = ball.y > 0.1630289f || std::fabs(in.y) > per(1.5f);

  // The direction.
  const float fast = std::sqrt(squared3(in)), most = per(skill * skill * 20.0f + 15.0f);
  float range = high ? 10.0f : 5.0f;
  if (fast > most) range += (high ? 15.0f : 10.0f) * std::min((fast - most) / per(35.0f), 1.0f);
  range = std::min(range, std::fabs(math::turn(math::direction_degrees(v), math::direction_degrees(in))));
  range = std::min(range, clip.clip == 3438 ? 15.0f : 180.0f);
  const float off = (mean(2) - 0.5f) * (range + range);
  v = turned_by(v, off), spin = turned_by(spin, off);

  // What the ball has to give up against his own way: over a limit it is not killed in full.
  const Vec3 own = s.recent_step;
  Vec3 rel = in - own;
  const float x = (v.x - own.x) - rel.x, z = (v.z - own.z) - rel.z, long_ = std::sqrt(squared3(rel));
  if (long_ != 0.0f) rel.x /= long_, rel.z /= long_;
  const float loss = -kmh_from(rel.z * z + rel.x * x, rate());
  const float side = std::fabs(math::turn(p.facing, s.match.ball_way));
  const float own_kmh = kmh_from(std::sqrt(own.z * own.z + own.x * own.x), rate());
  const float easier = static_cast<float>(static_cast<double>(own_kmh) * 0.25 + static_cast<double>((table_sine(side + 90.0f, 0.5f) + 0.5f) * 30.0f + 0.0f));
  if (0.5f > static_cast<float>(static_cast<uint32_t>(s.match.frame - s.match.touch_frame)) / rate()) skill = std::max(0.0f, skill - 0.3f);
  const float half = easier * skill * 0.5f, lack = 1.0f - skill;
  const float over = std::max(0.0f, loss - (((55.0f - lack * 20.0f) - (easier - half)) - lack * half)) * (high ? 1.0f : 0.3f);
  const float sure = std::min(over * 0.7f, 15.0f), rest = over - sure;
  const float luck = mean(6), up = kmh_from(v.y, rate());
  float room = 15.0f - sure;
  if (room + up > room) room -= up * 0.9f;
  const float jumps = per((room > rest ? rest / room : 1.0f) * luck * room + sure);
  if (v.y > per(-5.0f)) {
    const float rises = v.y + std::max(0.0f, jumps), level = squared3(v) - rises * rises;
    if (!(0.0f > level) && !(ball.y > 0.21737187f)) {
      const float flat = std::max(std::sqrt(level), std::sqrt(planned.z * planned.z + planned.x * planned.x) * 0.8f);
      v = unit({v.x, 0.0f, v.z});
      v.x = flat * v.x, v.z = flat * v.z;
    }
    v.y = rises;
  } else {
    v.y -= jumps;
    if (planned.y > in.y) v.y = std::max(v.y, in.y);
  }

  // His own run carries it on.
  const float further = per(mean(6) * lack * (own_kmh / 10.0f + 2.0f));
  const Vec3 carried = turned({0.0f, 0.0f, further}, p.way);
  v.z = carried.z + v.z, v.x = carried.x + v.x;

  // A fast ball that he turns only a little keeps some of its way.
  if (!(in.z * in.z + in.x * in.x > v.z * v.z + v.x * v.x) || !(80.0f > side)) return;
  const float way = math::direction_degrees(v), came = math::direction_degrees(in);
  if (!(90.0f > std::fabs(math::turn(came, way))) || !(50.0f > rules.turn_angle(clip))) return;
  const Vec3 along = unit(v);
  float kept = (along.z * in.z + along.x * in.x) - std::sqrt(v.z * v.z + v.x * v.x);
  if (0.0f > kept) kept = 0.0f;
  else {
    const float part = 0.8f - mean(2) * 0.1f;
    kept *= (part - skill) * (part - 0.2f) + 0.2f;
  }
  const Vec3 more = turned({0.0f, 0.0f, kept}, way);
  const float share = angle(view.facing_before, came) > 90.0f ? 0.25f : 1.0f;
  v.z = share * more.z + v.z, v.x = share * more.x + v.x;
}

TrapTouch Touching::solve() {
  asked = m.pace_after;
  if (45.0f > std::fabs(math::turn(around.trap.order.aim, m.way_after))) asked_long = around.trap.next.manner == 1, asked = trap_pace(around.trap.order.pace_after);
  Vec3 to = place();
  float distance = std::sqrt(square(to.z - ball.z) + square(to.x - ball.x));
  Vec3 inside;
  if (const float share = share_on_pitch(to, m.pace_after == kStays ? -1.0f : 0.9f, inside); 1.0f > share) distance *= share, to = inside;

  meet();
  const bool rolls = rolls_ball(m.row, clip.clip);
  if (!one_of(clip.clip, {561, 3513}) && !rolls) {
    lift(in);
    if (kLying > s.ball.point(0).position.y && per(5.0f) > std::fabs(rise)) rise = per(5.0f);
    if (asked_long && kLying > to.y && per(7.5f) > rise) rise = per(7.5f), spin.x += -4.0f;
  }

  const float frames = frames_to_place();
  float speed = 0;
  if (rolls) {
    const auto rolling = [&](float v) { return Vec3{rate() * v / 0.68289387f, spin.y, spin.z}; };
    speed = search_speed(distance, frames, rolling);
    if (speed != 0.0f) spin = rolling(speed);
  } else if (one_of(m.row, {2763, 2923}) || one_of(clip.clip, {561, 690, 932, 1222, 3513, 3534, 3535, 3536, 3537, 3539, 3541, 3548, 3550, 3552, 3553})) {  // 0x140849330
    speed = speed_after_bounce();
  } else {
    speed = search_speed(distance, frames, [&](float) { return spin; });
  }

  const float wanted = math::direction_degrees(to - ball);
  Vec3 velocity = turned({0.0f, rise, speed}, wanted);
  TrapTouch out;
  if (!rolls) {
    const float kept = squared3(velocity) >= squared3(in) ? 0.8f : 0.2f;
    // The spin takes it off the straight line: it starts beside.
    const Vec3 straight = velocity;
    float direction = wanted, before = 360.0f, limit = 360.0f;
    for (int32_t n = 0; n < 2; ++n) {
      const Vec3 at = fly(ball, velocity, spin_of(velocity, direction, kept), static_cast<int32_t>(frames_to_place())).position;
      float off = math::turn(math::direction_degrees(at - ball), wanted);
      if (off * before > 0.0f && std::fabs(off) > std::fabs(before + before)) {
        velocity = straight, direction = wanted;
        break;
      }
      if (std::fabs(off) > limit) off = off > 0.0f ? limit : -limit;
      before = off, limit = std::fabs(off * 0.5f);
      velocity = turned_by(velocity, off), direction = wrapped_degrees(direction + off);
    }
    if (!around.never_errs) {
      const Vec3 perfect = velocity;
      err(velocity);
      out.mistake = turned_by(velocity - perfect, -direction);
      const float size = std::sqrt((out.mistake.y * out.mistake.y + out.mistake.x * out.mistake.x) + out.mistake.z * out.mistake.z);
      out.mistake_size = velocity.x * velocity.x + velocity.z * velocity.z > perfect.x * perfect.x + perfect.z * perfect.z ? size : -size;
    }
    spin = spin_of(velocity, math::direction_degrees(velocity), kept);
  }
  KickRecord& kick = out.kick;
  kick.kind = 7, kick.method = KickMethod::Given, kick.note.aim = to, kick.given_velocity = velocity;
  kick.has_roll = kick.has_side_spin = true, kick.roll = spin.x, kick.side_spin = spin.y, kick.spin_about_flight = spin.z;
  return out;
}

KickRecord Touching::to_next() {
  const auto of_60 = [&](int32_t n) { return anim::match_frames(info.touches.at(clip.clip, static_cast<size_t>(n)).frame, 1.0f, 60.0f); };
  const Vec3 way = turned(way_to_next_touch(s.animation, clip.clip, clip.mirrored, view.touch, body()), m.touch_way);
  const float frames = rate() * static_cast<float>(of_60(view.touch + 1) - of_60(view.touch)) / 60.0f / around.trap.dribbling.clip_speed;
  KickRecord kick;
  kick.kind = 7, kick.method = KickMethod::Given;
  kick.note.aim = way + s.ball.point(0).position;
  kick.given_velocity = {way.x / frames, way.y / frames, way.z / frames};
  return kick;
}

}  // namespace

std::optional<TrapTouch> touch_trapped_ball(const TrapMemory& memory, const PlayerMovement& motion, const TouchAround& around, MatchRandom& random) {
  if (memory.kind != 0 || one_of(motion.clip, {3650, 3964})) return {};
  const int32_t touches = static_cast<int32_t>(around.trap.view.around.animation.info.touches.of(motion.clip).size());
  if (touches == 0) return TrapTouch{};
  Touching touching(memory, motion, around, random);
  if (around.trap.view.touch < touches - 1) return TrapTouch{.kick = touching.to_next()};
  return touching.solve();
}

}  // namespace pes::match
