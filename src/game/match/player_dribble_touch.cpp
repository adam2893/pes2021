// What a dribbling player's touch does to the ball: how far ahead, how exactly and how high. The touch asks for a place that the ball reaches when his next
// step begins; the kick itself is solve_kick's work.
#include <cmath>

#include "match/kick_solver.h"
#include "match/player_dribble_rules.h"
#include "math/ramp.h"

namespace pes::match {
using math::ramp_up;
namespace {
constexpr int32_t kRunRow = 851, kSprintRow = 897, kAheadColumn = 9;  // the step that will follow
constexpr int32_t kLeftFoot = 3, kRightFoot = 6;
constexpr int32_t kOwnRunRecord = 6;                                  // KickRecord::kind of a player who keeps the ball

struct ClipLength { int32_t clip; float metres; };
// Lengths of touches that were set by hand for single clips; the first list that names the clip counts.
std::optional<float> of_clip(std::initializer_list<ClipLength> list, int32_t clip) {
  for (const ClipLength& v : list)
    if (v.clip == clip) return v.metres;
  return {};
}
Vec3 metres(const anim::Point& p) { return {p.x * 0.01f, p.y * 0.01f, p.z * 0.01f}; }
Vec3 sided(Vec3 v, bool mirrored) { return mirrored ? Vec3{v.x * -1.0f, v.y, v.z} : v; }
float curve(float ability, float most) {
  const float share = ramp_up(ability, 40.0f, 100.0f);
  return share * share * most;
}
}  // namespace

// Metres beyond the clip's own way: less control, more metres. 0x1407B4510
float DribbleRules::touch_length(int32_t pace, float at_best) const {
  const DribbleAbilities& a = s.abilities;
  int32_t ability = a.dribbling;
  const uint8_t part = animation.info.touches.at(p.clip, static_cast<size_t>(s.touch)).part;
  const int32_t foot = p.mirrored ? anim::mirrored_part(part) : part;
  if (foot == (a.left_footed ? kRightFoot : kLeftFoot)) {
    const float use = static_cast<float>(a.weak_foot);
    ability += static_cast<int32_t>((use <= 0.0f ? 1.0f : use >= 3.0f ? 0.0f : (use - 3.0f) / -3.0f) * -20.0f);
  }
  const float most = pace == 2 ? 0.35f : 0.2f;
  return most - curve(static_cast<float>(ability), most) + at_best;
}

// The centimetres a touch may be too long. 0x1407B46A0
int32_t DribbleRules::touch_spread(int32_t at_best) const { return at_best - static_cast<int32_t>(curve(s.abilities.dribbling, 2.5f) + -2.5f); }

// The length asked for before ability and chance, for a step in the middle of a run.
float DribbleRules::running_length(int32_t level, bool room, bool turns) const {
  const bool wide = d.turn_class < 5 || d.turn_class > 12, ahead = straight(d.turn_class);
  const auto by_clip = [&](std::initializer_list<ClipLength> list, float else_) { return of_clip(list, p.clip).value_or(else_); };
  const bool full = level == 2;
  const auto at = [&](float metres, int32_t pace) { return touch_length(pace, metres); };
  const bool goes_on = w.pace == 2 && d.pace < 2 && angle(w.way, d.goal_way) < 22.5f;
  if (turns || order.chases) {
    if (goes_on) return at(1.05f, d.pace);
    if (d.pace == 2 && w.pace == 1 && !wide) return 0.8f;
    if (d.pace == 2 && angle(w.way, d.goal_way) < 22.5f) return at(1.0f, d.pace);
    const float usual = wide ? 0.5f : d.turn_class > 7 || full ? 1.0f : 1.1f;
    return at(by_clip({{536, 0.85f}, {641, 0.7f}, {622, 1.0f}, {618, 0.95f}, {537, 1.0f}, {584, 1.0f}, {634, 1.1f}, {651, 1.1f}, {610, 1.1f}, {733, 0.4f}, {637, 1.0f}}, usual), d.pace);
  }
  if (ahead && d.pace < 2) {
    if (room && full) return at(by_clip({{750, 1.05f}, {727, 1.1f}}, 1.15f), d.pace);
    if (room) return at(by_clip({{750, 1.2f}, {727, 1.4f}, {533, 1.3f}, {752, 1.2f}, {599, 1.25f}, {588, 1.35f}, {601, 1.35f}, {3773, 1.0f}, {592, 1.4f}, {593, 1.1f}}, 1.45f), d.pace);
    if (full) return at(by_clip({{750, 1.0f}, {727, 1.05f}}, 1.1f), d.pace);
    return at(by_clip({{750, 1.1f}, {727, 1.35f}, {533, 1.2f}, {752, 1.1f}, {599, 1.15f}, {588, 1.3f}, {601, 1.3f}, {3773, 0.95f}, {592, 1.35f}, {593, 1.05f}}, 1.4f), d.pace);
  }
  if (d.pace == 2) {
    if (!wide && w.pace == 1) return at(0.8f, 1);
    return at(s.abilities.style == 1 ? 1.0f : s.abilities.style == 2 ? 1.15f : 1.1f, 2);
  }
  if (room)
    return at(by_clip({{536, 1.15f}, {641, 1.05f}, {622, 1.15f}, {618, 1.3f}, {537, 1.05f}, {584, 1.05f}, {634, 1.3f}, {651, 1.2f}, {610, 1.3f}, {733, 0.4f}, {637, 1.15f}},
                      wide ? 0.55f : full ? 1.0f : 1.6f), d.pace);
  return at(by_clip({{536, 1.1f}, {641, 1.0f}, {622, 1.1f}, {618, 1.25f}, {537, 1.0f}, {584, 1.0f}, {634, 1.2f}, {651, 1.15f}, {610, 1.25f}, {733, 0.4f}, {637, 1.1f}},
                    wide ? 0.5f : full ? 1.0f : 1.55f), d.pace);
}

// An opponent close on the way he goes: the ball is lifted. 0x1407B8060
bool DribbleRules::opponent_at_feet() const {
  if (d.pace != 2 && order.manner != 1) return false;
  const int32_t other = opponent(2.5f, 0.0f, 90.0f);
  if (other > 21) return false;
  const MoveNeighbour& him = s.around.players[static_cast<size_t>(other)];
  if (level(p.position, him.position) > 2.25f) return false;
  const float side = angle(d.goal_way, direction(p.position, him.position));
  if (him.lunges) return side < 112.5f;
  return side > 16.875f && side < 45.0f && angle(d.goal_way, him.way) > 67.5f;
}

// The touch of a step. 0x1407BC050
void DribbleRules::kick_ahead() {
  const bool wide = d.turn_class < 5 || d.turn_class > 12, ahead = straight(d.turn_class);
  const auto right = [](float turn) { return !(turn < 0.0f); };
  int32_t level = 0;                  // as a pace: how hard
  if ((d.pace == 2 && w.pace == 2) || order.manner == 1) level = 2;
  else if (d.pace < 2 && w.pace == 2 &&
           (angle(w.way, d.asked_way) < 22.5f || right(turn_between(d.way_before_step, d.asked_way)) == right(turn_between(d.way_before_step, w.way))) &&
           angle(w.way, d.goal_way) < 22.5f) level = 2;
  else if (d.pace == 1 || w.pace == 1) level = 1;
  static constexpr int32_t kRise[] = {100, 500, 1000};
  const float more = d.turn_class == 6 || d.turn_class == 11 ? 1.5f : d.turn_class == 7 || d.turn_class == 10 ? 1.25f : ahead ? 1.0f : 1.75f;
  int32_t rise_spread = static_cast<int32_t>(static_cast<float>(kRise[level]) * more);
  const bool turns = !order.long_touch && wants_new_step();

  // Free ground ahead.
  bool room = false;
  if (nearest_distance() > (d.pace == 2 ? 10.0f : 7.5f)) {
    Vec3 there = p.position;
    go(there, math::wrapped_degrees(w.way), d.pace == 2 ? 8.0f : 4.0f);
    room = std::fabs(there.x) < s.around.match.pitch.goal.line && std::fabs(there.z) < s.around.match.pitch.half_width;
  }

  const uint8_t style = s.abilities.style;
  const bool once = animation.info.cancels.of(p.clip).size() < 2;
  float length = 0;
  int32_t spread = 5;
  switch (static_cast<int32_t>(d.series)) {
    case 0: case 9:
      length = running_length(level, room, turns);
      spread = turns ? 0 : touch_spread(!ahead ? 3 : d.pace == 2 ? 8 : 5);
      break;
    case 1: case 11: length = touch_length(d.pace, turns ? 0.8f : 1.0f); break;
    case 2: case 7: case 12: length = touch_length(d.pace, style == 1 ? once ? 0.7f : 0.2f : style == 2 ? 0.9f : 0.8f); break;
    case 3: case 4: case 8:
      length = touch_length(d.pace, wide ? 0.7f : style == 2 ? 1.0f : style != 1 ? 0.9f : once ? 1.0f : !ahead ? 0.8f : p.clip == 553 ? 0.6f : p.clip == 665 ? 0.7f : 0.8f);
      break;
    case 14: length = touch_length(d.pace, 1.1f); break;
    default: length = touch_length(d.pace, 1.0f); break;
  }
  if (!series_is(d.series, {0, 9})) spread = touch_spread(5);
  float rise = 0;
  if (order.manner == 1) length = length + (d.turn_class >= 4 && d.turn_class <= 13 ? 0.45f : 0.1f), rise_spread += 250, rise = 1.0f;
  length = length + static_cast<float>(random.below(spread)) / 100.0f;
  rise = rise + static_cast<float>(random.below(rise_spread)) / 100.0f;
  if (ball_in(0).y > 0.15f && kmh_from(s.around.ball.step(0, rate()).y, rate()) < -0.5f) rise = -(rise * 0.5f);   // it comes down: pressed

  bool lifted = false;
  if (order.long_touch && !series_is(d.series, {5, 10})) {
    lifted = true, length = length + 0.25f;
    float most = 22.0f;
    if (d.turn_class == 0 || d.turn_class == 17) length = length + 0.05f, most = 4.0f;
    else if (d.pace == 2 || d.step == DribbleStep::first_step) most = 17.0f;
    rise = most + rise;
    if (d.long_touch_rest) {
      length = length + 0.3f, rise = rise - 12.0f;
      if (static_cast<float>(d.long_touch_rest) > rate()) lifted = false;
    } else {
      const float rest = s.abilities.tight_possession > 90 || s.abilities.lifts ? rate() : rate() * 1.5f;
      d.long_touch_rest = std::min(static_cast<uint16_t>(rest), static_cast<uint16_t>(rate() * 3.0f));
    }
  } else if (opponent_at_feet()) {
    rise = rise + 15.0f;
  }
  d.strength = series_is(d.series, {0, 9}) ? length : 1.0f;
  kick_to({.level = level, .from = d.step_way, .length = length, .rise = rise, .way = w.stops ? d.asked_way : w.way, .lifted = lifted});
}

// Turns a touch into a kick to the place where his next step meets the ball. 0x1407BD430
void DribbleRules::kick_to(const BallTouch& touch) {
  KickRecord kick;
  const int32_t out = blend_out(p.clip), meets = touch_frame(p.clip, s.touch), rest_of_clip = meets >= out ? 1 : out - meets;
  kick.frames = static_cast<int32_t>(static_cast<float>(rest_of_clip) / d.play_speed + 0.5f);
  kick.method = KickMethod::ReachInTime;
  kick.rise = touch.rise;
  if (touch.lifted) kick.final_rise = touch.rise;
  if (touch.stops) {
    kick.note.aim = d.touch_place + math::turned({0.0f, 0.0f, touch.length * 0.3f}, d.asked_way);
    kick.has_roll = kick.has_side_spin = true, kick.contact.spin_transfer = 0.1f, kick.contact.real_kick_only = false;
  } else {
    const anim::Choice next = choice(touch.level == 2 ? kSprintRow : kRunRow, kAheadColumn);
    kick.frames += frames_to_touch(play_speed(s.abilities.acceleration, touch.level), 0, next.clip);
    const Vec3 from_start = ball_from_start(animation, next.clip, next.mirrored, 0, body()), from_body = ball_from_body(animation, next.clip, next.mirrored, 0, body());
    const auto long_ = [](const Vec3& v) { return std::sqrt(v.z * v.z + v.x * v.x); };
    float step = long_(from_start);
    step = step - (step - long_(from_body)) * 0.0625f * 5.0f;
    if (touch.level == 0) step = step * 0.8f;

    // The way: as asked, a little or half way towards the one he wants now.
    float way = d.asked_way;
    const auto right = [](float turn) { return !(turn < 0.0f); };
    const float turn = turn_between(d.way_before_step, d.asked_way);
    if ((std::fabs(turn) < 11.25f || right(turn) == right(turn_between(d.way_before_step, touch.way))) && d.turn_class != 12 && d.turn_class != 5) {
      const float off = angle(d.asked_way, touch.way);
      if (off < 22.5f) way = touch.way;
      else if (off < 90.0f) way = turned_towards(d.asked_way, touch.way, 22.5f);
    }
    const anim::Touch last = animation.info.touches.at(p.clip, animation.info.touches.of(p.clip).size() - 1);
    const Vec3 rest = sided(scaled(metres(animation.info.ends.at(p.clip).way_at_blend_out) - metres(last.way), clip_stride(body())), p.mirrored);
    const Vec3 there = math::turned({0.0f, 0.0f, step * touch.length + 0.0f}, way);
    kick.note.aim = math::turned(rest, touch.from) + d.touch_place + there + math::turned({from_body.x, from_body.y, 0.0f}, way);
  }
  d.touched = 0;
  result.kick = kick;
}

// The first of two touches: only to where the second one meets it.
void DribbleRules::kick_to_second_touch() {
  KickRecord kick;
  const float frame = 1.0f / rate(), played = frame * d.play_speed;
  const Vec3 step = metres(animation.info.touches.at(p.clip, 1).ball) - metres(animation.info.touches.at(p.clip, 0).ball);
  kick.method = KickMethod::ReachInTime;
  kick.rise = 2.0f;
  kick.frames = static_cast<int32_t>((frame * static_cast<float>(touch_frame(p.clip, 1)) - (played + s.clip_seconds)) / played + 0.5f);
  kick.note.aim = ball_in(1) + math::turned(sided(scaled(step, clip_stride(body())), p.mirrored), d.step_way);
  result.kick = kick;
}

// The touch that stops the ball. 0x1407C4890
void DribbleRules::kick_to_stop() {
  const float stride = clip_stride(body());
  if ((d.pace != 2 && d.turn_class >= 7 && d.turn_class <= 10 && !one_of(p.clip, {694, 573})) || d.step == DribbleStep::waiting) {
    KickRecord kick;                  // rolls it a little ahead of him
    const float metres = p.clip == 3513 ? 0.0f : 864.0f / (rate() * 3600.0f);
    kick.method = KickMethod::Given;
    kick.given_velocity = math::turned({0.0f, 0.0f, metres * stride}, p.facing);
    kick.has_roll = kick.has_side_spin = true, kick.contact.spin_transfer = 0.1f, kick.contact.real_kick_only = false;
    result.kick = kick;
  } else if (one_of(p.clip, {694, 695})) {      // drawn back under the body
    KickRecord kick;
    const bool behind = p.clip == 695;
    Vec3 to{(behind ? 0.175f : 0.15f) * stride, 0.0f, (behind ? -0.15f : 0.125f) * stride};
    if (p.mirrored) to.x = -to.x;
    const float angle = behind ? 90.0f : 45.0f, speed = ramp_up(ball_kmh(), 10.0f, 30.0f);
    kick.method = KickMethod::ReachInTime;
    kick.note.aim = math::turned(to, (p.mirrored ? angle : -angle) + p.facing) + d.touch_place;
    kick.frames = static_cast<int32_t>(rate() * 12.0f / 60.0f + 0.5f);
    kick.rise = speed * 45.0f;
    kick.has_roll = true, kick.roll = speed * 3.0f;
    result.kick = kick;
  } else {
    int32_t level = 1;
    float length = 1.0f;
    if (d.pace != 2) length = of_clip({{562, 0.05f}, {565, 0.4f}, {567, 0.00001f}, {570, 0.00001f}, {578, 0.00001f}, {581, 0.00001f}, {573, 1.3f}}, p.clip).value_or(0.35f);
    else if (d.turn_class < 3 || d.turn_class > 14) length = -1.0f, level = 0;
    if (d.pace == 2 && p.clip == 689) length = -0.5f, level = 0;
    kick_to({.level = level, .from = p.facing, .length = length, .rise = 0.0f, .way = d.asked_way, .stops = true});
  }
  d.pace = 0, d.touched = 0;
}

float spin_share(float off, float from, float full, float until, float to) {
  if (off <= from || off >= to) return 0.0f;
  if (off >= full && off <= until) return 1.0f;
  return off < full ? (off - from) / (full - from) : (off - to) / (until - to);
}

KickRecord dribbled_kick(const KickRecord& planned, DribbleSeries series, int32_t player, const Vec3& place, const BallPath& ball, float ball_way, float rate) {
  KickRecord kick;
  kick.kind = kOwnRunRecord, kick.receiver = player;
  kick.contact.spin_transfer = planned.contact.spin_transfer, kick.contact.real_kick_only = false;
  kick.method = planned.method;
  if (planned.method == KickMethod::Given) {
    kick.given_velocity = planned.given_velocity;
    if (planned.has_side_spin) kick.has_side_spin = true, kick.side_spin = planned.side_spin;
    if (planned.has_roll) kick.has_roll = true, kick.roll = planned.roll;
    return kick;
  }
  if (planned.method == KickMethod::ArriveWithSpeed) {   // out of a dribble by the table: the spin is left to the kind
    kick.note.aim = planned.note.aim;
    kick.least_start_speed = planned.least_start_speed, kick.most_start_speed = planned.most_start_speed, kick.arrival_speed = planned.arrival_speed;
    kick.least_rise = planned.least_rise, kick.most_rise = planned.most_rise;
    return kick;
  }
  kick.method = KickMethod::ReachInTime;
  kick.rise = planned.rise, kick.frames = planned.frames, kick.final_rise = planned.final_rise, kick.note.aim = planned.note.aim;

  // The spin follows from how far he turns the ball's way.
  const float turn = turn_between(ball_way, direction(place, planned.note.aim)), off = std::fabs(turn), side = turn >= 0.0f ? 1.0f : -1.0f;
  const Vec3 step = ball.point(2).position - ball.point(1).position;
  const float fast = ramp_up(kmh_from(std::sqrt(step.z * step.z + step.x * step.x), rate), 5.0f, 16.0f), loft = ramp_up(kick.rise, 1.0f, 20.0f);
  kick.has_roll = kick.has_side_spin = true;
  kick.roll = planned.has_roll ? planned.roll : off >= 112.5f ? -1.5f - loft : 3.2f - loft * 3.0f;
  if (planned.has_side_spin) {
    kick.side_spin = planned.side_spin;
  } else {
    const float share = spin_share(off);
    kick.side_spin = (share * (fast + 2.0f)) * side;
    kick.spin_about_flight = (((series == DribbleSeries::short_touches ? spin_share(off, 5.625f, 11.25f, 135.0f, 174.375f) : share) * (fast * 1.5f + 1.5f)) * side) * -1.0f;
  }
  return kick;
}

}  // namespace pes::match
