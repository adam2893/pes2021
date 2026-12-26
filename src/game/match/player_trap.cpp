#include "match/player_trap.h"

#include <algorithm>
#include <cmath>

#include "match/body_height.h"
#include "match/player_dribble_rules.h"
#include "match/trap_rules.h"
#include "math/ramp.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
namespace {

constexpr int32_t kRunsOn = 2, kDribbles = 4;                       // actions
constexpr int32_t kStrikes = 72, kFeints = 18, kDodges = 21;        // the ones the trap treats in their own way (names from the original's classes)

// The times of the clip that plays, in match frames, and what the match tells him.
class TrapClip {
 public:
  TrapClip(const TrapMemory& memory, const PlayerMovement& motion, const TrapView& view, int32_t clip)
      : m(memory), p(motion), view(view), s(view.around), info(view.around.animation.info), clip(clip) {}

  const TrapMemory& m;
  const PlayerMovement& p;
  const TrapView& view;
  const MoveSituation& s;
  const anim::MotionInfo& info;
  int32_t clip;

  float rate() const { return s.match.rate; }
  int32_t frames(float of_60) const { return frames_of(of_60, rate()); }
  int32_t frame_of(int32_t of_30) const { return anim::match_frames(of_30, 1.0f, rate()); }
  int32_t played() const { return s.clip_frames; }
  int32_t touches() const { return static_cast<int32_t>(info.touches.of(clip).size()); }
  int32_t touch_frame(int32_t number) const { return frame_of(info.touches.at(clip, static_cast<size_t>(number)).frame); }
  int32_t cancel_frame(size_t number) const { return frame_of(info.cancels.at(clip, number).frame); }
  int32_t blend_out() const { return frame_of(info.ends.at(clip).blend_out); }
  int32_t jump_from() const { return frame_of(info.jumps.at(clip).from); }
  int32_t jump_to() const { return frame_of(info.jumps.at(clip).to); }
  int32_t turn_from() const { return frame_of(info.turns.at(clip).from); }
  int32_t turn_to() const { return frame_of(info.turns.at(clip).to); }
  float turn_angle() const { return static_cast<float>(info.turns.at(clip).angle) * (p.mirrored ? -1.0f : 1.0f); }
  bool owner() const { return s.match.ball_owner == s.player; }
  Vec3 ball_in(int32_t match_frames) const { return s.ball.point(match_frames).position; }
  Vec3 last_step() const { return p.position - p.position_before; }

  int32_t first_way_out() const;    // 0x140798390
  int32_t turned_by() const {       // when the clip's own turn is over
    const int32_t to = turn_to();
    return turn_angle() == 0.0f && to > blend_out() ? first_way_out() : to;
  }
  int32_t speed_class() const;
};

int32_t TrapClip::first_way_out() const {
  if (clip == 3650) return blend_out();
  int32_t out = cancel_frame(0);
  if (out < 1) return blend_out();
  if (touches() <= 0) return out;
  const int32_t last = touch_frame(touches() - 1);
  out = std::max(out, last + 1);
  const TrapConstants::GoingOn& c = view.constants.going_on;
  const int32_t latest = frames(static_cast<float>(c.latest)) + last;
  if (out >= latest) return out;
  int32_t later = frames(static_cast<float>(c.later));
  later -= static_cast<int32_t>(math::ramp_up(static_cast<float>(view.tight_possession), static_cast<float>(c.from), static_cast<float>(c.to)) * static_cast<float>(later));
  return std::min(out + later, latest);
}

int32_t TrapClip::speed_class() const {
  if (m.kind == 4) return 4;
  if (m.row >= 2636 && m.row <= 2638) return 1;
  if (m.row >= 2628 && m.row <= 2631) return 0;
  const float across = std::fabs(math::turn(p.facing, math::direction_degrees(last_step())));
  const float kmh = kmh_from(math::turned(last_step(), math::wrapped_degrees(p.facing * -1.0f)).z, rate());
  float walks = 11.0f, runs = 13.5f;
  bool may_stand = true;
  if (m.pace_after != 0) {
    const bool to_ball = played() >= first_way_out() && std::fabs(math::turn(p.facing, direction(p.position, ball_in(frames(10.0f))))) < 22.5f;
    if (to_ball || played() >= turned_by()) {
      walks = 0.8333333f, runs = 5.0f;
      may_stand = kmh <= 0.0f;
    } else {
      walks = 5.0f, runs = 8.0f;
    }
  }
  if ((walks > kmh || across > 112.5f) && may_stand) return 0;
  if (runs > kmh) return 2;
  return kmh >= (m.pace_after == 2 ? 20.0f : 22.0f) ? 4 : 3;
}

class Trapping {
 public:
  Trapping(TrapMemory& memory, const PlayerMovement& motion, const TrapAround& around, MatchRandom& random)
      : m(memory), p(motion), around(around), view(around.view), s(around.view.around), now(memory, motion, around.view, motion.clip), random(random) {}

  void frame();  // 0x140797CD0
  TrapResult result;

 private:
  TrapMemory& m;
  const PlayerMovement& p;
  const TrapAround& around;
  const TrapView& view;
  const MoveSituation& s;
  const TrapClip now;      // the clip that plays when the frame begins
  MatchRandom& random;

  float rate() const { return s.match.rate; }
  float clip_speed() const { return around.dribbling.clip_speed; }
  int32_t frames(float of_60) const { return now.frames(of_60); }
  bool passes(int32_t frame) const { return comes_past(frame, around.dribbling.clip_seconds, clip_speed(), rate()); }
  float asked_way() const { return level_squared(p.position, around.next.target) == 0.0f ? p.facing : direction(p.position, around.next.target); }
  DribbleMemory dribble_copy = around.dribble;
  DribbleRules dribbling() { return {around.next, dribble_copy, p, around.dribbling, random}; }
  void enter(TrapStep step) { m.step_before = m.step_now, m.step_now = step; }
  void leave_for(int32_t action) { result.leaves_for = action; }

  void begin();                     // 0x140795A40
  void take_movement();             // 0x140795AB0
  bool look_again();                // 0x1407A0410
  void turn_body();                 // 0x14079CB50
  void touch();                     // 0x14079DD40
  void go_on();                     // 0x140796CE0
  bool asks(bool may_go, bool past);                                 // 0x14079EB70
  bool may_dribble(int32_t first, int32_t last, bool past, int32_t& reason);  // 0x14079EE70
  bool leave(bool asks, bool goes, bool past, int32_t reason);       // 0x14079E5C0
  bool takes_again(int32_t reason, bool goes);                       // 0x14079F440
  bool stumbles_after_ball();       // 0x14079CFD0
  void after_bad_touch();           // 0x140796B30
  void turn_to_ball();              // 0x14079E0B0
};

void Trapping::frame() {
  switch (m.step_now) {
    case TrapStep::entering: return begin();
    case TrapStep::may_look_again:
      if (view.ball_diverted) enter(TrapStep::to_touch);
      if (m.looks_left != 0) --m.looks_left;
      if (m.looks_left != 0 && m.step_now == TrapStep::may_look_again && look_again()) return;
      turn_body();
      [[fallthrough]];
    case TrapStep::to_touch:
      if (m.touches) touch();
      [[fallthrough]];
    case TrapStep::going_on:
      go_on();
      if (result.touches && now.touches() - 1 == view.touch && (m.step_now == TrapStep::may_look_again || m.step_now == TrapStep::to_touch)) enter(TrapStep::going_on);
      return;
    case TrapStep::after_bad_touch: return after_bad_touch();
  }
  result.missing = true;
}

void Trapping::begin() {
  take_movement();
  m.kept = 1.0f, m.mistake = {}, m.bad_touch = false;
  m.aim_at_begin = m.aim;
}

void Trapping::take_movement() {
  const TrapRules rules(p, view);
  TrapChoice c;
  c.row = m.row, c.column = m.column, c.mirrored = m.left != 0;
  const anim::Choice chosen = rules.clip_of(c);
  const int32_t clip = std::max(chosen.clip, 0);
  const TrapClip next(m, p, view, clip);
  const anim::Touch meets = s.animation.info.touches.at(clip);
  const float body = s.height / 180.0f;
  const int32_t touch_60 = anim::match_frames(meets.frame, 1.0f, 60.0f), in = rules.frames_to_touch(clip, m.skipped, m.play_speed);
  const float from = (static_cast<float>(touch_60) - static_cast<float>(in) * 60.0f * m.play_speed / rate()) / 60.0f;

  Vec3 place = m.place;
  if (!m.placed) place = place_for_ball(s.animation, clip, chosen.mirrored, 0, {p.position, p.facing, now.last_step(), body, rate()}, math::wrapped_degrees(m.touch_way), now.ball_in(in + 1));
  m.placed = false;
  const Vec3 step = math::turned(step_at_touch(s.animation, clip, chosen.mirrored, 0, m.play_speed, body, rate()), wrapped_sum(m.turns_from, m.turn)), off = m.step - step;
  const float change = kmh_from(std::sqrt(off.x * off.x + off.y * off.y + off.z * off.z), rate());
  result.glide = {.to = place, .frames = in + 1, .first = now.last_step(), .last = m.step, .settle = static_cast<int32_t>(rate() * (change / 20.0f))};

  // Where in the clip the body turns: with the clip's own turn when there is time for it before the touch.
  const int32_t turns = next.turn_from(), touch = next.touch_frame(0), skipped = static_cast<int32_t>(rate() / 60.0f * static_cast<float>(m.skipped));
  m.spins_at = 1;
  if (turns < touch)
    if (const int32_t at = turns - skipped < touch - turns ? turns : skipped; at != 0) m.spins_at = at;

  // The crossfade.
  const TrapConstants& constants = view.constants;
  const float seconds = static_cast<float>(in + 1) / rate();
  const bool long_one = !s.animation.info.jumps.of(clip).empty() || std::fabs(m.wanted_turn) > 90.0f || (m.pace_after == 0 ? m.pace == 3 || m.pace == 4 : m.pace_after <= 2 && m.pace <= 2);
  float fade = long_one ? (constants.fixed_fade ? constants.fade : 0.5f) * seconds
               : constants.fixed_fade ? seconds * constants.fade_share : seconds > 0.13333334f ? 0.13333334f : std::max(0.06666667f, seconds);
  fade = std::max(0.13333334f, fade);
  if (m.row < 1138 || m.row > 1141) fade = slow_fade(p, s, around.dribbling.frames_since, fade);
  result.clip = ClipStart{.clip = clip, .mirrored = chosen.mirrored, .fade = fade, .speed = m.play_speed, .from = from};
  result.touch = 0, result.way = math::wrapped_degrees(m.way_after);
  if (clip == 3298) m.touches = false;
  // 0x14079D830: the original aims the foot at the ball here, with three random numbers that come to nothing. What they decide is only seen.
  if ((!constants.judges_juggling || constants.always_reaches || m.touches) && rules.stretched(clip) && meets.reach_to > 0)
    for (int n = 0; n < 3; ++n) random.below(2426579);
  enter(m.looks_again ? TrapStep::may_look_again : TrapStep::to_touch);
  m.looks_left = static_cast<int32_t>(rate() / 60.0f * static_cast<float>(touch_60));
}

bool Trapping::look_again() {
  // 0x140798560
  const float aim = around.next.looks == 2 ? direction(p.position, {s.attack_side * s.match.pitch.goal.line, 0.0f, 0.0f})
                    : level_squared(p.position, around.next.target) == 0.0f ? p.facing : around.order.aim;
  const auto choice = TrapRules(p, view).choose_again(m, around, aim, result.missing);
  if (!choice) return false;
  take_trap(*choice, m);
  take_movement();
  m.aim_at_begin = m.aim;
  return true;
}

void Trapping::turn_body() {
  if (m.spins_at == 0) return;
  const float played = around.dribbling.clip_seconds * rate(), soon = played + clip_speed();
  if (static_cast<float>(m.spins_at) > soon) return;
  m.spins_at = 0;
  const auto frames_until = [&](int32_t frame) { return std::max(static_cast<int32_t>((static_cast<float>(frame) - played) / clip_speed()), 1); };
  if (const int32_t turns = now.turn_from(); static_cast<float>(turns) > soon) {
    result.spin = {.to = wrapped_sum(m.turns_from, m.turn), .frames = frames_until(turns)};
    return;
  }
  const float own = s.animation.info.touches.at(now.clip, static_cast<size_t>(view.touch)).body_angle * (p.mirrored ? -1.0f : 1.0f);
  const float to = wrapped_sum(wrapped_sum(m.turns_from, m.turn), own);
  const bool long_way = std::fabs(own + m.turn) >= 180.0f && math::turn(p.facing, to) * own < 0.0f;
  result.spin = {.to = to, .frames = frames_until(now.touch_frame(0)), .long_way = long_way};
}

void Trapping::touch() {
  if (view.touch == now.touches()) return;
  const int32_t frame = now.touch_frame(view.touch);
  const bool meets = passes(frame);
  if (!meets && (TrapRules(p, view).with_head(now.clip) || !passes(frame - 1))) return;
  result.touches = true, result.meets = meets, result.touch = view.touch + 1;
}

void Trapping::go_on() {
  const int32_t last = now.touch_frame(now.touches() - 1), first = now.first_way_out(), out = now.blend_out(), played = now.played();
  const auto cancels = s.animation.info.cancels.of(now.clip);
  const int32_t leaves = cancels.size() >= 2 ? now.cancel_frame(cancels.size() - 1) : m.pace_after == 2 || one_of(now.clip, {3392, 3565, 3578}) ? first : (out + std::max(now.turn_to(), first)) / 2;
  const bool past = leaves <= played;
  if (m.bad_touch) {
    int32_t free = out;                                             // 0x14079F800
    for (size_t n = 0; n < cancels.size(); ++n)
      if (free = now.cancel_frame(n); free > last) break;
    if (played < std::min(std::max(free, last + 1), last + frames(10.0f))) return;
    if (stumbles_after_ball()) return enter(TrapStep::after_bad_touch);
  }
  int32_t reason = 0;
  const bool asked = asks(first <= played && first > 0, past);
  const bool goes = (asked && may_dribble(first, last, past, reason)) || played >= out;
  if (leave(asked, goes, past, reason)) return;
  if (!p.spins && !result.spin && played >= now.jump_to() && past && m.pace_after != 0 && now.owner()) turn_to_ball();
}

bool Trapping::asks(bool may_go, bool past) {
  if (!may_go) return false;
  const DribbleOrder& next = around.next;
  if (next.speed > 0.0f || next.manner == 2) return true;
  if ((next.looks == 1 || next.looks == 2) && (m.pace_after != 0 || angle(p.way, direction(p.position, next.look_at)) > 22.5f)) return true;
  if (level_squared(p.position, now.ball_in(frames_at(20, clip_speed(), rate()) + 1)) > 2.25f && past) return true;
  return dribbling().ball_comes_to_him() || 0.040000003f > level_squared(now.ball_in(frames(10.0f)), p.position);
}

bool Trapping::may_dribble(int32_t first, int32_t last, bool past, int32_t& reason) {
  const int32_t played = now.played(), turned = now.turned_by();
  const bool turns = now.turn_angle() != 0.0f;
  const int32_t least = first > 0 ? first : last + frames(m.pace_after != 0 ? 8.0f : 4.0f);
  const int32_t lands = m.pace_after == 0 && m.height == 1 ? 0 : now.jump_to() + frames(4.0f);
  if (played < least || (lands != 0 && played < lands)) return false;
  if (around.next.work == 5 && played < turned) return false;
  if (!now.owner() || around.next.chases || (per_frame(5.0f, rate()) <= m.mistake.y && !s.ball.bounced)) return false;
  const float distance = level_squared(now.ball_in(frames(10.0f)), p.position);
  if ((played < turned || !turns) && !past && (angle(m.aim, asked_way()) <= 33.75f || now.clip == 958) && distance >= 0.25f) return false;

  result.speed_class = now.speed_class();
  reason = dribbling().can_begin(asked_way(), *result.speed_class, true);
  if (reason == 0) return true;
  if (now.clip == 1078 || !one_of(reason, {3, 5, 6, 8, 11, 12})) return false;
  const float look = std::fabs(math::turn(p.facing, direction(p.position, around.next.look_at)));
  const float reach = played <= turned && look > 11.25f ? 0.4f : 0.7f;
  if (played < turned && !(straight(m.column) && played > last + 1) && !(look < 11.25f && std::fabs(math::turn(p.facing, direction(now.ball_in(0), now.ball_in(1)))) < 22.5f) &&
      (first > played || reach * reach <= distance))
    return false;
  const Vec3 ball = now.ball_in(frames_at(10, clip_speed(), rate()) + 1);
  return body_part(ball.y, s.height / 180.0f) <= 2 && level(p.position, ball) < 2.0f && past;
}

bool Trapping::leave(bool asked, bool goes, bool past, int32_t reason) {
  if (!asked && !goes) return false;
  const auto go_away = [&](bool dribbles) {
    if (!dribbles) result.speed_class = now.speed_class();
    leave_for(dribbles ? kDribbles : kRunsOn);
    return true;
  };
  if (m.step_now != TrapStep::going_on && !now.owner()) {
    leave_for(kRunsOn);
    return true;
  }
  if (takes_again(reason, goes)) return true;
  if (past && !now.owner()) return go_away(false);
  if (goes) return go_away(now.owner());
  if (m.pace_after == 0) return go_away(now.owner());
  const Vec3 ball = now.ball_in(frames(10.0f));
  const float distance = level_squared(p.position, ball), side = std::fabs(math::turn(p.facing, direction(p.position, ball)));
  if (past && (m.pace_after < 2 || side > 22.5f) && distance > 3.0625f && now.clip != 3577) return go_away(true);
  const Vec3& velocity = s.ball.velocity;
  if (0.64000005f > distance && velocity.z * velocity.z + velocity.x * velocity.x > 60.493832f && (side < 22.5f || past)) return go_away(true);
  return false;
}

// The ball has jumped up from his foot, or he faces away from his run: he takes it with another movement.
bool Trapping::takes_again(int32_t reason, bool goes) {
  const bool turned = angle(p.facing, math::direction_degrees(now.last_step())) >= 90.0f || s.kmh <= 4.0f || around.next.work != 4 || !goes;
  if (turned && reason != 8) return false;
  if (body_part(now.ball_in(frames_at(20, clip_speed(), rate()) + 1).y, s.height / 180.0f) <= 1) return false;
  if (around.next.long_touch) {
    result.missing = true;
    return false;
  }
  const TrapDecision again = choose_trap(p, view, {.aim = asked_way(), .pace_after = 3, .highest = around.order.highest});
  if (!again.choice) return false;
  take_trap(*again.choice, m);
  begin();
  return true;
}

bool Trapping::stumbles_after_ball() {
  if (m.pace == 4 && m.pace_after == 2 && std::fabs(now.turn_angle()) < 50.0f) return false;
  const float side = math::turn(p.facing, direction(p.position, now.ball_in(static_cast<int32_t>(rate() * 0.25f)))), wide = std::fabs(side);
  if (wide < 22.5f) return false;
  const Vec3 step = now.last_step();
  const bool slow = step.z * step.z + step.x * step.x <= square(per_frame(13.5f, rate()));
  result.clip = ClipStart{.clip = wide >= 157.5f ? 3047 : wide >= 112.5f ? 3045 : slow ? 3043 : 3692, .mirrored = side < 0.0f, .fade = 0.25f};
  return true;
}

void Trapping::after_bad_touch() {
  if (around.dribbling.clip_seconds <= (one_of(now.clip, {3045, 3047}) ? 0.8f : 0.5f)) return;
  if (!now.owner()) return leave_for(kRunsOn);
  const int32_t reason = dribbling().can_begin(asked_way(), now.speed_class(), true);
  if (!takes_again(reason, true)) leave_for(kDribbles);
}

// The ball lies a little to one side: he turns so that it comes to his foot, or away from an opponent close by.
void Trapping::turn_to_ball() {
  const float later = rate() * 10.0f / 60.0f / rate();
  const Vec3 ball = now.ball_in(1), predicted = plus(ball, later, s.ball.velocity);
  float side = view.left_footed ? -0.15000001f : 0.15000001f;
  if (const int32_t other = nearest_opponent(s, p.facing, 2.0f, 45.0f, 157.5f); other <= 21)
    side = math::turn(p.facing, direction(p.position, s.players[static_cast<size_t>(other)].position)) < 0.0f ? -0.2f : 0.2f;
  const Vec3 target = predicted + math::turned({side, 0.0f, 0.0f}, direction(ball, now.ball_in(2)));
  const float way = direction(p.position, target), off = math::turn(p.facing, way), wide = std::fabs(off);
  if (wide > 90.0f && std::fabs(math::turn(math::direction_degrees(now.last_step()), way)) > 90.0f) return;
  const float most = 450.0f / rate() * 0.5f, usual = most - (most - 0.25f * most) * math::ramp_up(s.kmh, 10.0f, 21.0f);
  result.facing = wide <= 5.0f ? way : math::wrapped_degrees(p.facing + (off >= 0.0f ? 1.0f : -1.0f) * std::min(wide, usual));
}

}  // namespace

void take_trap(const TrapChoice& c, TrapMemory& m) {
  const uint8_t looks_again = m.looks_again, undecided = m.undecided;
  const float aim_at_begin = m.aim_at_begin;
  const TrapStep step = m.step_now, before = m.step_before;
  m = {.kind = c.kind, .row = c.row, .column = c.column, .skipped = c.skipped, .contact = c.contact, .pace = c.pace, .pace_after = c.pace_after, .asked_after = c.asked_after, .height = c.height,
       .comes = c.comes, .facing = c.again ? c.again->facing : c.facing, .turn = c.turn, .wanted_turn = c.wanted_turn, .aim = c.aim, .play_speed = c.play_speed + c.faster, .way_after = c.way_after, .step = c.step,
       .place = c.place.value_or(Vec3{}), .turns_from = c.facing, .touch_way = wrapped_sum(c.facing, c.turn), .aim_at_begin = aim_at_begin, .step_now = step, .step_before = before,
       .left = c.left, .runs_on = c.runs_on, .from_below = c.from_below, .from_above = c.from_above, .placed = c.place.has_value(), .stops = c.stops, .steady = c.steady,
       .touches = c.may_juggle, .looks_again = looks_again, .undecided = undecided};
}

TrapResult trap_frame(TrapMemory& memory, const PlayerMovement& motion, const TrapAround& around, MatchRandom& random) {
  Trapping trapping(memory, motion, around, random);
  trapping.frame();
  return trapping.result;
}

void note_touch(TrapMemory& memory, const Vec3& mistake, float lost, float rate) {
  memory.mistake = mistake, memory.kept = 1.0f - lost;
  memory.bad_touch = memory.runs_on && std::fabs(mistake.x) > per_frame(5.0f, rate);
}

bool may_leave_trap(const TrapMemory& m, int32_t action, const PlayerMovement& motion, const TrapView& view) {
  if (action == kStrikes ? m.kind == 4 : m.row == 2653 || m.row == 3005) return false;
  if (m.step_now != TrapStep::may_look_again && m.step_now != TrapStep::to_touch && m.step_now != TrapStep::going_on) return false;
  const TrapClip now(m, motion, view, motion.clip);
  const TrapConstants::Leaving& waits = view.constants.leaving;
  const int32_t played = now.played(), touch = now.touch_frame(0), lands = now.jump_to();
  int32_t from = now.first_way_out();
  bool may = false, out_early = false;
  const bool in_air = !now.info.jumps.of(now.clip).empty() && played >= now.jump_from() + now.frames(static_cast<float>(view.constants.leaves_jump)) && played <= lands && m.height != 1;
  if (!in_air) {
    if (action != kDodges) {
      const int32_t shortly = now.frames(4.0f) * (action == kFeints && m.height > 1 ? 2 : 1);
      may = played <= touch - shortly || (straight(m.column) && played < touch && m.height == 1);
    }
    out_early = played > from;
    may = may || out_early;
  }
  if (waits.applies) {
    const float seconds = is_open_play_kick(action) ? waits.kicks : waits.others;
    const int32_t wait = static_cast<int32_t>(now.rate() * seconds);
    from = waits.from_touch ? std::max(from, touch + wait) : from + wait;
    if (seconds != 0.0f && out_early) may = false;
  }
  return may || (from <= played && from > 0) || now.blend_out() <= played;
}

int32_t speed_class_after(const TrapMemory& memory, const PlayerMovement& motion, const TrapView& view) { return TrapClip(memory, motion, view, motion.clip).speed_class(); }

}  // namespace pes::match
