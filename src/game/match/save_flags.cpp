#include <cmath>
#include <cstring>

#include "match/player_move_rules.h"
#include "match/save_choice.h"

namespace pes::match {
namespace {

using math::turn;
using math::wrapped_degrees;

constexpr int32_t kDown = 2013, kSidewaysRun = 2233;  // clips; what they show is not established
constexpr float sign(float v) { return 0.0f > v ? -1.0f : 1.0f; }

struct Rules {
  const SaveSituation& s;

  bool is(SaveKind kind) const { return s.kind == kind; }
  int32_t whole_rate() const { return static_cast<int32_t>(s.rate); }
  float kmh() const { return kmh_from(level({}, s.step), s.rate); }
  float to_ball() const { return direction(s.begins, s.meets); }

  // 0x1407554D0
  bool still_down() const {
    if (is(SaveKind::punches) || is(SaveKind::snaps_under) || !is_down_clip(s.clip)) return false;
    const int32_t ends = anim::match_frames(s.animation.info.cancels.at(s.clip, 0).frame, 1.0f, s.rate);
    if (ends == 0 && s.clip >= 1978 && s.clip <= 1980 && s.near_ground) return true;
    return s.frame < ends - static_cast<int32_t>(s.rate * 0.1f + 0.5f) && s.near_ground;
  }
  // 0x140753030
  bool opponent_near() const {
    if (!s.rival) return false;
    const float frames = static_cast<float>(s.until + 1);
    const Vec3 there = plus(s.rival->place, frames, s.rival->step);
    return std::fmax(1.0f, s.constants.near_metres) > level(s.meets, there);
  }
  // 0x140771C50: a quick ball at the body, no higher than the hips.
  bool hard_to_catch(const SaveClass& wanted, float ball) const { return is(SaveKind::catches) && wanted.reach <= 0 && wanted.height < 5 && s.constants.given && ball >= s.constants.quick_ball; }
  // 0x140755600
  bool slow_aside(float from_step) const {
    if (s.restart == 6) return false;
    const float aside = kmh_from(std::fabs(math::turned(s.step, -s.facing).x), s.rate);
    return aside < 10.0f || from_step > 90.0f;
  }
  // 0x140755480
  bool across(bool runs_out, float from_step) const { return kmh() <= 8.0f ? runs_out : from_step > 135.0f || runs_out; }

  uint64_t standing_up(const SaveLook& look) const;
};

// How he can move into the save when he is on his feet.
uint64_t Rules::standing_up(const SaveLook& look) const {
  uint64_t flags = 0;
  const float to = to_ball(), from_step = angle(to, math::direction_degrees(s.step));
  const float wanted = wrapped_degrees(save_facing(s));
  const float front = kmh() < 13.5f ? s.begins_facing : turned_towards(s.begins_facing, math::direction_degrees(s.step), 20.0f);
  const float by = turn(front, wanted), size = std::fabs(by), until = static_cast<float>(s.until);
  const bool little_time = s.rate * 0.3f > until;
  bool turns = false;
  if (by > 22.5f || size >= 60.0f || (size >= 45.0f && angle(to, s.begins_facing) > 135.0f)) turns = !is(SaveKind::punches) && (!little_time || size >= 45.0f);
  if (s.late_block && little_time && size < 45.0f) turns = false;
  bool on_his_way = size <= 45.0f;
  if (across(look.runs_out, from_step) && std::fabs(look.aside_kmh) >= 11.0f) {
    flags |= bit(SaveFlag::runs_across), on_his_way = false;
  } else if (turns && (look.from_flight < 135.0f || until > s.rate * 0.4f)) {
    flags |= bit(SaveFlag::turns_first), on_his_way = false;
  }
  if (slow_aside(from_step)) flags |= bit(SaveFlag::slow_aside);
  if (on_his_way) flags |= bit(SaveFlag::on_his_way);
  return flags;
}

}  // namespace

SaveConstants decode_save_constants(std::span<const uint8_t> gk) {
  SaveConstants c;
  if (gk.size() < 128) return c;
  const auto number = [&](size_t i) {
    float v;
    std::memcpy(&v, gk.data() + 4 * i, sizeof v);
    return v;
  };
  c.given = true, c.quick_ball = number(20), c.near_angle = number(23), c.near_metres = number(24), c.slow_shot = number(21), c.reacts_after = number(22), c.quickest_reaction = number(13), c.slowest_reaction = number(12);
  c.turn_reacts = number(16), c.turn_catches = number(18), c.turn_dives = number(26), c.turn_runs_out = number(28), c.turn_parries = number(29), c.turn_parries_near = number(30), c.turn_falls = number(31);
  return c;
}

float ball_kmh(const SaveSituation& s, int32_t frame) {
  if (frame > 248) frame = 248;
  return kmh_from(frame ? level({}, s.ball.step(frame + 1, s.rate)) : math::length(s.ball.step(0, s.rate)), s.rate);
}

uint64_t save_flags(const SaveSituation& s, const SaveClass& wanted, const SaveLook& look) {
  using enum SaveFlag;
  const Rules r{s};
  uint64_t flags = 0;
  const auto set = [&](SaveFlag f, bool on = true) { flags = on ? flags | bit(f) : flags & ~bit(f); };
  const Vec3 &ball = look.place, &next = s.seen.place;
  const int32_t rate = r.whole_rate();
  if (std::fabs(turn(s.facing, s.body_facing)) > 60.0f) set(looks_away);
  if (angle(s.facing, wrapped_degrees(s.from_own_goal + 180.0f)) < 60.0f) set(faces_own_goal);
  const bool low = s.head_at.y * s.body <= 1.0f;
  if (r.still_down()) {
    set(from_ground);
    if (wanted.height <= 1 && s.low_parry && s.kind == SaveKind::scoops_out) set(parries_low);
    set(close, s.close);
    const bool time = s.until >= 6 * rate / 10;
    if (time && (s.other_close || (s.kind != SaveKind::catches && s.kind != SaveKind::blocks))) set(turns_away);
  } else if (is_down_clip(s.clip) && low) {
    set(close, s.close);
  } else {
    if (look.runs_out) {
      set(out_of_run);
      if (s.kind == SaveKind::deflects && square(next.z) + square(next.x) <= s.body * 0.9f && s.reach >= 85) set(at_feet);
    } else if (s.close && !s.saving) {
      set(close);
    }
    if (!s.late_block && r.opponent_near()) set(opponent_near);
    if (!low) flags |= r.standing_up(look);
    // Out of a run he keeps nothing of that but the run itself, unless he runs across it.
    if ((has(flags, out_of_run) || has(flags, at_feet)) && !(has(flags, out_of_run) && !has(flags, at_feet) && has(flags, runs_across)))
      for (const SaveFlag f : {on_his_way, sidesteps, runs_across, turns_first, slow_aside}) set(f, false);
  }
  if (s.late_block) set(SaveFlag::late_block);
  if (wanted.height <= 0 && !has(flags, turns_first) && !has(flags, runs_across) && ball.z > 0.3f && std::fabs(turn(s.begins_facing, wrapped_sum(s.ball_flight, 180.0f))) > 35.0f) {
    const float off = angle(s.begins_facing, r.to_ball());
    if (off < 60.0f && off > 30.0f) set(slanting);
  }
  if (r.hard_to_catch(wanted, look.ball_kmh)) set(quick_ball);
  if (look.ball_kmh < 20.0f) set(very_slow_ball);
  if (look.ball_kmh < 40.0f) set(slow_ball);
  if (s.seen.marked) set(marked);
  if (s.on_list) set(on_list);
  if (s.special || (static_cast<double>(s.body) * 2.1 > static_cast<double>(ball.z) && look.ball_kmh < 10.0f && s.match_frames / 100 <= 20)) set(special);
  if (r.kmh() > 8.0f) set(moves);
  const bool just_played = s.since_touch + s.now <= rate / 8, soon = s.until <= rate / 4;
  if (!has(flags, on_his_way) && !has(flags, turns_first) && std::fabs(ball.x) < 0.3f && wanted.height <= 0 && just_played && soon) {
    set(at_his_feet);
    return flags;
  }
  if (soon && (just_played || (s.touch_kind == 10 && s.since_touch + s.now <= rate / 5))) set(no_time);
  return flags;
}

// 0x140752220
float save_facing(const SaveSituation& s) {
  const Rules r{s};
  const float front = s.clip == kSidewaysRun ? s.body_facing : s.begins_facing;
  if (s.clip == kDown) return front;
  const float to = r.to_ball();
  if (s.other_close || s.close) return to;
  const float kmh = ball_kmh(s, s.until + 1);
  const Vec3 goal{s.own_goal, 0.0f, 0.0f};
  if (level(s.ball.point(0).position, goal) > level(s.place, goal) && (s.kind == SaveKind::blocks || kmh < 15.0f)) return wrapped_degrees(direction(goal, s.ball.point(s.until / 2 + 1).position));

  const float heads = math::direction_degrees(s.ball.step(0, s.rate)), to_step = turn_between(to, math::direction_degrees(s.step));
  const bool one_of_these = one_of(static_cast<int32_t>(s.kind), {56, 58, 60});
  float facing;
  if (angle(s.facing, to) < 45.0f && std::fabs(to_step) < 45.0f && one_of_these && (std::fabs(turn(s.facing, heads)) < 45.0f || kmh < 10.0f) &&
      std::fabs(turn_between(to, wrapped_degrees(s.from_ball + 180.0f))) < 30.0f) {
    // The ball is ahead of him and he runs after it: sideways to it.
    facing = wrapped_degrees(kmh < 10.0f ? sign(to_step) * 60.0f + to : to - sign(turn_between(to, heads)) * 60.0f);
  } else {
    // Towards where the ball comes from, but never so far that the post on his side would be ahead of him.
    facing = wrapped_sum(s.ball_flight, 180.0f);
    const Vec3 post = math::turned({sign(s.begins.x) * s.half_length - s.begins.x, 0.0f - s.begins.y, sign(s.begins.z) * s.goal_half - s.begins.z}, against(facing));
    if (post.z > 0.0f) facing = wrapped_sum(facing, turn_between(post.x < 0.0f ? 270.0f : 90.0f, math::direction_degrees(post)));
  }
  if (!s.own_touch) return facing;
  // The ball comes from himself: he stays within a quarter turn of it.
  const float off = angle(to, front), most = off <= 90.0f ? std::fmax(45.0f, off) : 90.0f;
  if (off < 30.0f) return wrapped_degrees(to);
  return wrapped_degrees(sign(turn(wrapped_degrees(to), front)) * most + to);
}

// 0x140751C70
SaveTurn save_turn(const SaveSituation& s, const Vec3& ball, uint64_t flags, bool at_ball) {
  if (at_ball) {
    const float by = turn(0.0f, math::direction_degrees(ball));
    return {wrapped_degrees(by + s.begins_facing), by};
  }
  if (has(flags, SaveFlag::from_ground) && (!has(flags, SaveFlag::turns_away) || s.kind == SaveKind::catches)) return {wrapped_degrees(s.begins_facing), 0.0f};
  float facing = wrapped_degrees(save_facing(s));
  if (s.late_block) {
    const float to = direction(s.begins, s.meets), off = std::fabs(turn(facing, to)) - 90.0f;
    if (off > 0.0f && std::fabs(ball.x) > 1.0f) facing = turned_towards(facing, to, off > 30.0f ? 30.0f : off);
  }
  return {facing, turn(s.begins_facing, facing)};
}

}  // namespace pes::match
