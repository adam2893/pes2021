// The phases in which one clip changes the pace: starting, speeding up, slowing down, stopping out of a run and out of steps.
#include <cmath>

#include "match/player_move_rules.h"
#include "math/ramp.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
namespace {
// Clips that turn the body late: until then he follows the target slowly.
bool turns_late(int32_t clip) { return one_of(clip, {2247, 2251, 2895, 3045, 3047, 3049, 3080, 3081, 3085, 3086, 3087, 3089, 3090}); }
// Whether the clip turns him within its steps, so that he stays in it longer.
bool turns_in_steps(int32_t clip) { return one_of(clip, {60, 62, 64, 66, 3182, 3184, 3187, 3190, 3192, 3897}); }

// Between a run and his highest pace, by the speed he already has.
float pace_towards_top(float kmh, float top) {
  if (kmh > 25.0f) return (top + top + 0.6f) / 3.0f;
  if (kmh > 22.0f) return (top + (top + top) + 0.6f + 0.6f) / 5.0f;
  return (top + 0.6f) * 0.5f;
}
}  // namespace

MoveRules::ClipPhases MoveRules::clip_phases() const {
  const auto frame = [&](int32_t clip_frame) { return anim::match_frames(clip_frame, 1.0f, rate()); };
  const anim::BodyTurn body = s.animation.info.turns.at(p.clip);
  ClipPhases c;
  c.now = s.clip_frames;
  c.from = frame(body.from), c.to = frame(body.to);
  c.angle = static_cast<float>(p.mirrored ? -body.angle : body.angle);
  c.out = c.first = c.second = c.third = c.last = blend_out(p.clip);
  const auto leaves = s.animation.info.cancels.of(p.clip);
  if (!leaves.empty()) c.first = frame(leaves[0].frame), c.last = frame(leaves.back().frame);
  if (leaves.size() > 1) c.second = frame(leaves[1].frame);
  if (leaves.size() > 2) c.third = frame(leaves[2].frame);
  c.play = p.play_speed < 0.85f ? 1.0f : p.play_speed;
  return c;
}

// The clip turns the body to `goal`, corrected by at most `most` degrees towards the present target when that is nearer than
// `near`. A clip that turns by more than `half` may take the long way round when more than `least` degrees are left.
void MoveRules::spin_to_goal(const ClipPhases& c, float most, float near, float half, float least) {
  if (p.spins) return;
  const int32_t left = static_cast<int32_t>(static_cast<float>(c.to - c.now) / c.play + 0.5f);
  float goal = m.goal;
  if (std::fabs(turn_between(goal, to_target)) < near) goal = turned_towards(goal, to_target, most);
  const float side = turn_between(facing, goal);
  if (!(std::fabs(side) / static_cast<float>(left) < 45.0f)) return;
  result.spin = MoveResult::Spin{goal, left, std::fabs(c.angle) > half && !same_side(c.angle, side) && std::fabs(side) > least};
  m.goal = goal;
  result.way = goal;
}

// The body follows the target itself, so many degrees per second.
void MoveRules::face_target(float per_second) {
  const float most = per_second / rate();
  result.facing = result.way = math::wrapped_degrees(math::wrapped_degrees(p.facing) + limited(turn_between(p.facing, to_target), -most, most));
}

void MoveRules::take_pace(float pace) {
  m.pace = pace;
  m.now.speed_class = pace < 0.29000002f ? 0 : pace < 0.59000003f ? 1 : pace < 0.7f ? 2 : 3;
  m.now.speed = speed_of_pace(pace, s.runner.body) * 3.6f;
}

// Runs on out of the clip at the speed he has.
void MoveRules::run_on(float jogs, float runs) { run_on_at(last_kmh(), jogs, runs); }

void MoveRules::run_on_at(float kmh, float jogs, float runs) {
  judge_speed(kmh, jogs, runs);
  take_pace(pace_of_class(limited(m.now.speed_class, 0, 2), style));
  start_run(last_foot(), false);
}

// Stops from the speed he has; at 19 km/h and more the class stays as it is.
void MoveRules::stop_at_speed(float kmh) {
  judge_below(kmh, 14.75f, 19.0f);
  stop_run();
}

// How fast he is; the class stays as it is above all three.
void MoveRules::judge_below(float kmh, float jogs, float runs) {
  if (kmh < 8.0f) m.now.speed_class = 0, m.now.speed = 5.0f;
  else if (kmh < jogs) m.now.speed_class = 1, m.now.speed = 11.0f;
  else if (kmh < runs) m.now.speed_class = 2, m.now.speed = 16.0f;
}

// Stops in steps, which go on in the direction he moves in.
void MoveRules::stop_in_steps() {
  m.before.direction = m.now.direction;
  m.now.direction = direction_index(turn_between(facing, running));
  stop_steps();
}

// Hindered by an opponent with the ball, or after it, in front of him.
bool MoveRules::pushed_by_rival(float side) const {
  if (s.player > 21) return false;
  int32_t other = s.match.ball_owner;
  if (other > 21) {
    const int32_t near = nearest_opponent(1.5f, 0.0f, 90.0f);
    if (near <= 21 && s.players[static_cast<size_t>(near)].work == 5) other = near;
  }
  if (other > 21 || !(std::fabs(turn_between(facing, running)) < 45.0f)) return false;
  const MoveNeighbour& o = s.players[static_cast<size_t>(other)];
  if (!(level(p.position, o.position) < 1.5f) || (s.player >= 11) == (other >= 11) || !(std::fabs(from_body(o.position).x) < side)) return false;
  const Vec3& push = s.contact.push;
  return s.contact.pushes && push.x * push.x + push.y * push.y + push.z * push.z > 0.0f && s.contact.player == other;
}

float MoveRules::recent_kmh() const {
  const Vec3& v = s.recent_step;
  return kmh_from(std::sqrt(v.y * v.y + v.x * v.x + v.z * v.z), rate());
}

void MoveRules::starting() {
  ClipPhases c = clip_phases();
  const int32_t end = std::max(c.out, c.last);
  m.pace = 0.3f;
  const bool low = one_of(p.clip, {2204, 2206, 2208, 2210, 2212}), tired = one_of(p.clip, {2235, 2238, 2240}), slow = tired || p.clip == 2257;
  if (m.now.direction == 0 || m.now.direction == 5) {
    c.to = frames(8.0f);
    if (low) c.second = c.first, c.first = c.to;
  }
  if (c.now >= c.from && c.now < (c.from + 2 * c.to) / 3) spin_to_goal(c, 22.5f);

  const float drifts = std::fabs(turn_between(facing, running)), size = std::fabs(turn);
  if (m.now.speed_class < 1 && m.before.speed_class < 1 && want > 1 && c.now < c.to && s.action != 74 && (drifts > 45.0f || size > 45.0f || order.quick_start_3)) return start_moving(false);
  const float bent = std::fabs(turn_between(m.goal, to_target)), look = turn_between(m.goal, to_look);
  bool looks_back = look * look >= 8100.0f && look_elsewhere;
  if (slow && c.now < c.third) looks_back = false;
  if ((m.before.speed_class == 1 || m.before.speed_class == 2) && want > 2 && !look_elsewhere && bent < 45.0f && s.action != 74 && !slow && start_faster()) return;
  if (!slow && !one_of(p.clip, {2236, 2246, 2254, 2255, 2256})) {
    if (m.time < 0.1f && want != -1 && look_elsewhere && m.before.speed_class == 3 && want < 2) {
      m.now.speed_class = 0, m.now.speed = 5.0f;
      return start_moving(false);
    }
    if (p.state_before != MoveState::standing || m.clip_time > m.fade || order.kind == 5) {
      const float share = m.now.direction == 0 || m.now.direction == 5 ? 0.6f : 0.3f;
      if ((static_cast<float>(c.to) * share > static_cast<float>(c.now) || c.now < c.from) && (bent >= 56.25f || looks_back)) {
        m.now.speed_class = 0, m.now.speed = 5.0f;
        return stop_in_steps();
      }
    }
  }
  const float side = std::fabs(turn_between(p.facing, to_target));
  if (c.now < c.first && !low) {
    if (c.now >= c.to) {
      end_spin();
      if (side < 112.5f) face_target(slow ? 135.0f : 180.0f), m.goal = *result.facing;
    }
    return;
  }
  const bool along = c.now >= c.to || drifts < 45.0f;
  if (want == -1) return along && m.before.speed_class >= 1 ? stop_run() : stop_in_steps();
  if (bent < math::ramp_up(route_distance, 2.0f, 4.0f) * 45.0f + 45.0f && !looks_back) {
    int32_t turns = (c.from + 2 * c.to) / 3;
    if (one_of(p.clip, {2217, 2218, 2219, 2222, 2224, 2225, 2231, 2232, 2233, 2239, 2241, 2242, 2243, 2244, 2245, 2248, 2250, 2251, 2252, 2253})) {
      turns = same_side(c.angle, target_side) ? c.to : 75 * c.to / 100;
    }
    if (c.now >= c.to || (c.now >= c.first && c.now >= turns && bent > 16.875f)) {
      end_spin();
      if (side < 112.5f) {
        const float ahead = kmh_from(math::turned(last_step(), math::wrapped_degrees(-1.0f * math::wrapped_degrees(p.facing))).z, rate());
        face_target(low || slow ? 135.0f : ahead > 13.5f ? 112.5f : 157.5f);
        if (c.now >= c.to) m.goal = *result.facing;
      }
    }
    // Whether he may run on before the end of the clip.
    const int32_t was = m.before.speed_class;
    const bool ready = c.now >= c.second && c.now >= c.to;
    bool early = false, tests_sprint = m.now.speed_class == 2 && want == 3;
    if (want > 2 && !slow) {
      early = was < 3 || (c.now >= c.third && p.clip == 3176) || (c.now >= c.second && p.clip == 2248);
    } else {
      if (was > 2 && ready && (!slow || want < 0)) early = true;
      else if (was >= 1 && was <= 2 && want > 1 && ready && !slow) early = true;
      else if (was == 0 && want > 0 && !slow) early = true;
      else if (was > 0 && want == 0 && c.now >= c.first && (c.now >= c.to || (c.now >= 8 * c.to / 10 && size < 45.0f)) && !slow) early = true;
      tests_sprint = tests_sprint || tired;
    }
    if (tests_sprint && c.now >= end && speed_up()) return;
    if (c.now < end && (!early || (c.now < c.second && (!along || c.now < c.first)))) return;
    if (was == 2 || m.now.speed_class == 2) m.pace = 0.5f;
    else if (was == 1) m.pace = 0.3f;
    else m.pace = limited(pace_for(m.now.exact, m.now.speed_class, m.now.speed), 0.0f, highest_pace(s.runner));
    return start_run(last_foot(), false);
  }
  if (!along) {
    judge_speed(last_kmh(), 5.0f, 11.0f);
    if (!side_to_run()) stop_in_steps();
    return;
  }
  if ((look_elsewhere && std::fabs(turn_between(to_target, to_look)) > 45.0f) || (route_distance < 3.0f && size < 112.5f) || route_distance < 1.0f) {
    const float top = highest_pace(s.runner), kmh = last_kmh();
    take_pace(kmh < 8.0f ? 0.15f : kmh < 13.5f ? 0.3f : kmh > 22.0f ? top : 0.6f);
    if (!run_to_side((top - 0.6f) * 0.5f)) start_run(last_foot(), false);
    return;
  }
  const float ahead = kmh_from(math::turned(last_step(), math::wrapped_degrees(-1.0f * math::wrapped_degrees(p.facing))).z, rate());
  judge_speed(ahead, 8.0f, 11.0f);
  if (ahead < 8.0f) return start_moving(false);
  turn_run();
}

// During the first steps of a walk or a jog he is asked to sprint.
bool MoveRules::start_faster() {
  if (want == -1) want = 1;
  if (look_elsewhere || !one_of(p.clip, {2220, 2221, 2222, 2224, 2225})) return false;
  const float play = step_playback_speed(s.runner.body, acceleration_share(s.runner, s.covers));
  bool swapped = choose_start_side(-1.0f), low = false;
  const bool quick = order.quick_start || order.quick_start_2;
  if (!quick && std::fabs(target_side) > 112.5f && want > 1 && (target_index == 3 || target_index == 8)) {
    const float side = math::turn(p.facing, attention(true));
    if (std::fabs(side) > 45.0f && !same_side(target_side, side)) swapped = low = true;
  }
  int32_t row = kWalkStartRows[static_cast<size_t>(want)][static_cast<size_t>(style)], column = kDirectionColumn[static_cast<size_t>(target_index)];
  if (low) row = 1394;
  else if (s.player <= 21 && (row == 1377 || row == 1380) && straight(column) && s.runner.energy < 20 && s.frames_left > rate() * 3.0f) row = 1381;
  anim::Choice clip = choice(row, column);
  if (quick && want > 1) clip = quick_start_clip(swapped, low);
  else if (in_play() && want > 0 && s.player <= 21 && !low && slips_at_start(false, false)) clip = choice(1393, column), m.foot = kFootAfterStart[static_cast<size_t>(target_index)];
  else m.foot = kFootAfterStart[static_cast<size_t>(target_index)];
  begin_start(clip, 0, 0.16666667f, play, static_cast<float>(s.clip_frames + 1) / rate());
  return true;
}

void MoveRules::speeding_up() {
  ClipPhases c = clip_phases();
  if (p.clip == 3040) {
    // The first step of a sprint: the clip of the sprint itself follows with the foot he is on.
    bool mirrored = !p.mirrored;
    float from = 0.25f;
    const float now = static_cast<float>(c.now);
    if (c.now < frames(15.0f)) {
      if (rate() * 0.45f >= now) c.out = static_cast<int32_t>(rate() * 0.45f);
      else c.out = static_cast<int32_t>(rate() * (rate() * 0.65f >= now ? 0.65f : 1.2f)), from = 0.5f, mirrored = p.mirrored;
    }
    if (c.now >= c.out) {
      start({choice(1475, 9).clip, mirrored}, 0, 0.2f, 1.0f, from);
      m.before.speed_class = 2, m.before.speed = 16.0f;
      m.now.speed_class = 3, m.now.speed = 28.0f;
      return end_spin();
    }
  }
  const bool turns = c.angle != 0.0f;
  if (!turns) c.to = c.first, c.from = 0;
  c.to = std::min(c.to, c.out);
  if (turns && c.now >= c.from && c.now <= (c.to + c.from) / 2) spin_to_goal(c, 22.5f);

  const float bent = std::fabs(turn_between(m.goal, to_target)), look = turn_between(m.goal, to_look), size = std::fabs(turn);
  const bool looks_back = look * look >= 8100.0f && look_elsewhere, late = turns_late(p.clip);
  if (order.kind != 17 && (s.action != 74 || order.kind != 114) && !late) {
    const bool early = c.now < frames(6.0f);
    if ((early && (c.now <= c.from + 1 || p.clip == 3050)) || static_cast<float>(c.first) * 0.1f > static_cast<float>(c.now)) {
      if (bent >= 56.25f || looks_back) return run_on(5.0f, 11.0f);
      if (std::fabs(target_side) > 90.0f && m.now.speed_class < 2 && want == 3) {
        judge_speed(last_kmh(), 5.0f, 11.0f);
        return turn_run();
      }
    }
  }
  if (c.now < c.first && !one_of(p.clip, {3038, 3039, 3041})) return;
  const float drifts = std::fabs(turn_between(facing, running));
  const bool along = c.now >= c.to || drifts < 45.0f;
  if (want == -1) {
    if (!along || m.now.speed_class < 1) return stop_in_steps();
    m.now.speed_class = 3, m.now.speed = 28.0f;
    return stop_at_speed(last_kmh());
  }
  const float widest = turns ? math::ramp_up(route_distance, 2.0f, 4.0f) * 22.5f + 45.0f : c.now >= c.third ? 56.25f : 78.75f;
  if (bent < widest && !looks_back) {
    if (m.now.speed_class < 1 && m.before.speed_class < 1 && ((want > 1 && !keeper_style()) || want > 2)) return start_moving(false);
  } else if (!along) {
    judge_speed(last_kmh(), 5.0f, 11.0f);
    if (side_to_run()) return;
    stop_in_steps();  // and goes on with the rule below, as the original does
  } else {
    if (!look_elsewhere || ((route_distance >= 3.0f || size >= 112.5f) && route_distance >= 1.0f)) return run_on(5.0f, 11.0f);
    const float kmh = last_kmh();
    m.pace = kmh < 5.0f ? 0.15f : kmh < 11.0f ? 0.3f : 0.6f;
    if (run_to_side((highest_pace(s.runner) - 0.6f) * 0.5f)) return;
    if (bent >= widest) return stop_at_speed(kmh);
  }

  int32_t from = (c.to + c.from) / 2;
  if (p.clip >= 3044 && p.clip <= 3049) from = same_side(c.angle, target_side) ? c.to : 75 * c.to / 100;
  if (c.now >= c.to || (c.now >= from && bent > 11.25f && drifts < 22.5f) || !turns) {
    end_spin();
    if (std::fabs(turn_between(p.facing, to_target)) < 112.5f) {
      const float kmh = last_kmh();
      float most = turns ? 180.0f : 135.0f;
      if (c.now >= c.third && kmh > 19.0f) most = 67.5f;
      else if (c.now >= c.to && c.now >= c.second && kmh > 14.75f) most = 135.0f;
      if (late && c.now < c.to) most = 22.5f;
      if (c.now < c.second && turns && !same_side(c.angle, target_side)) most = most * 0.25f;
      face_target(most);
      if (c.now >= c.to) m.goal = *result.facing;
    }
  }
  bool early = false;
  if ((c.now >= c.second || ((p.clip == 3038 || p.clip == 3041) && c.now >= c.first)) && drifts < 45.0f) {
    if (want < m.now.speed_class) early = true;
    else if (m.now.speed_class < 1 && want > 1) {
      m.now.speed_class = 0, m.now.speed = 5.0f;
      return start_moving(false);
    } else if (want > m.now.speed_class && !late) {
      early = (m.now.speed_class > 1 ? 22.5f : 45.0f) > size || bent > 67.5f;
    }
  }
  const bool pushed = !early && pushed_by_rival(1.0f);
  if (c.now < c.out && !early && !pushed) return;
  const float kmh = recent_kmh(), top = highest_pace(s.runner);
  if (early || pushed || kmh <= 16.0f) {
    const float less = c.now > c.third ? 3.0f : 0.0f;
    take_pace((turns ? 8.0f : 5.0f) - less > kmh ? 0.15f : (turns ? 13.5f : 11.0f) - less > kmh ? 0.3f : kmh > 22.0f - less ? top * 0.95f : 0.6f);
  }
  start_run(last_foot(), false);
  if (m.now.speed_class == 3 && kmh < 28.0f && kmh > 16.0f) {
    m.pace = limited(p.clip == 3038 || p.clip == 3041 ? pace_towards_top(kmh, top) : (top + 0.6f) * 0.5f, 0.0f, top);
  }
}

void MoveRules::slowing_down() {
  ClipPhases c = clip_phases();
  const bool turns = c.angle != 0.0f, tired = p.clip == 3130 || p.clip == 3131, late = turns_late(p.clip);
  if (!turns) c.to = c.first, c.from = 0;
  c.to = std::min(c.to, c.out);
  if (c.now >= c.from && c.now <= (c.to + c.from) / 2) spin_to_goal(c, 22.5f);

  const float bent = std::fabs(turn_between(m.goal, to_target)), look = turn_between(m.goal, to_look), size = std::fabs(turn), ahead = std::fabs(target_side);
  const bool looks_back = look * look >= 8100.0f && look_elsewhere;
  if (order.kind != 17 && (s.action != 74 || order.kind != 114) && !tired && !late) {
    if ((c.now <= c.from + 1 && c.now < frames(6.0f)) || static_cast<float>(c.first) * 0.1f > static_cast<float>(c.now)) {
      if (bent >= 56.25f || (want == 3 && ahead < 11.25f)) return run_on(5.0f, 11.0f);
      if (ahead > 90.0f && m.now.speed_class < 2 && want == 3) {
        judge_speed(last_kmh(), 5.0f, 11.0f);
        return turn_run();
      }
    }
  }
  const float drifts = std::fabs(turn_between(facing, running));
  const bool along = c.now >= c.to || drifts < 45.0f;
  if (tired && !in_play() && c.now < c.out) return;
  if (want == -1) {
    if (!along || m.now.speed_class < 1) return stop_in_steps();
    m.now.speed_class = 3, m.now.speed = 28.0f;
    return stop_at_speed(last_kmh());
  }
  if (turns && (c.now < c.first || (tired && c.now < c.second))) return;
  if (bent < math::ramp_up(route_distance, 2.0f, 4.0f) * 22.5f + 45.0f && !looks_back) {
    if (!(m.now.speed_class >= 1 || m.before.speed_class >= 1 || ((want <= 1 || keeper_style()) && want <= 2))) return start_moving(false);
    if (c.now >= c.to || (c.now >= (c.to + c.from) / 2 && bent > 11.25f && drifts < 22.5f)) {
      end_spin();
      if (std::fabs(turn_between(p.facing, to_target)) < 90.0f) {
        float most = turns ? 180.0f : 90.0f;
        if (late && c.now < c.to) most = 22.5f;
        if (c.now < c.second && turns && !same_side(c.angle, target_side)) most = most * 0.25f;
        face_target(most);
        if (c.now >= c.to) m.goal = *result.facing;
      }
    }
    bool faster = false;
    if (c.now >= c.first && (drifts < 45.0f || p.clip == 3115)) {
      if (want > 2) faster = true;
      else if (m.now.speed_class >= 1) faster = m.now.speed_class < 2 && want > 1;
      else if (want > 1) {
        m.now.speed_class = 0, m.now.speed = 5.0f;
        return start_moving(false);
      }
    }
    if (c.now < c.out && !faster) return;
    if (faster) {
      const float kmh = last_kmh();
      take_pace(kmh < 11.0f ? 0.15f : kmh < 19.0f ? 0.3f : kmh > 22.0f ? highest_pace(s.runner) * 0.95f : 0.6f);
    }
    return start_run(last_foot(), false);
  }
  if (!along) {
    judge_speed(last_kmh(), 5.0f, 11.0f);
    if (!side_to_run()) stop_in_steps();
    return;
  }
  if (!look_elsewhere || ((route_distance >= 3.0f || size >= 112.5f) && route_distance >= 1.0f)) return run_on(11.0f, 22.0f);
  const float kmh = last_kmh();
  m.pace = kmh < 5.0f ? 0.15f : kmh < 11.0f ? 0.3f : 0.6f;
  if (!run_to_side((highest_pace(s.runner) - 0.6f) * 0.5f)) stop_at_speed(kmh);
}

void MoveRules::stopping_run() {
  const ClipPhases c = clip_phases();
  if (!p.spins && c.now >= c.from && c.now < (c.from + 2 * c.to) / 3) {
    const int32_t left = static_cast<int32_t>(static_cast<float>(c.to - c.now) / c.play + 0.5f);
    if (std::fabs(turn_between(facing, m.goal)) / static_cast<float>(left) < 45.0f) result.spin = MoveResult::Spin{m.goal, left, false};
  }
  m.pace = m.pace * 0.9f;
  const float kmh = last_kmh(), moves = turn_between(facing, math::direction_degrees(last_step())), ahead = std::fabs(turn_between(facing, to_target)), size = std::fabs(turn);
  const bool first = 1.0f / rate() * 10.0f > m.time;
  if (first && (ahead < 22.5f || math::ramp_up(target_distance, 2.0f, 5.0f) * 45.0f + 22.5f > ahead) && std::fabs(moves) < 22.5f && may_start() && !turns_sharply()) {
    take_pace(kmh < 8.0f ? 0.15f : kmh < 13.5f ? 0.3f : kmh > 22.0f ? highest_pace(s.runner) * 0.95f : 0.6f);
    return start_run(last_foot(), false);
  }
  if (first && want > 0 && m.now.speed_class > 0) {
    const float straight_on = kmh_from(math::turned(last_step(), math::wrapped_degrees(-1.0f * math::wrapped_degrees(p.facing))).z, rate());
    if (look_elsewhere && std::fabs(moves) < 28.125f) {
      if (run_to_side((highest_pace(s.runner) - 0.6f) * 0.5f)) return;
    } else if (look_elsewhere || (turn_index != 0 && turn_index != 5)) {
      if (look_elsewhere || std::fabs(moves) >= 22.5f) {
        judge_speed(kmh, 8.0f);
        if (side_to_run()) return;
      } else if (straight_on > 8.0f && target_distance > 0.5f && sharp != 0) {
        if (straight_on < 11.0f && m.now.speed_class > 1) m.now.speed_class = 1, m.now.speed = 11.0f;
        else if (straight_on >= 11.0f && straight_on < 16.0f && m.now.speed_class > 2) m.now.speed_class = 2, m.now.speed = 16.0f;
        return turn_run();
      }
    }
  }
  if (want > 1 && m.now.speed_class < 1 && may_start()) return start_moving(false);
  if (want > -1 && look_elsewhere && target_distance > 1.5f && std::fabs(turn_between(facing, to_look)) < 45.0f && std::fabs(turn_between(running, to_target)) < 45.0f) {
    judge_speed(kmh, 5.0f, 11.0f);  // he need not stop
    return walk_in_direction(direction_index(turn_between(facing, running)), style);
  }
  const bool waits = (s.match.phase == 2 && s.match.restart != 1 && !s.match.restart_waits) || s.action == 74;
  if (m.clip_time < m.fade || m.time < m.limit * 0.6f) return;
  const float limit = waits ? static_cast<float>(c.out) / rate() : m.limit;
  const int32_t leave = anim::match_frames(s.animation.info.cancels.at(p.clip).frame, 1.0f, rate());
  const bool early = !waits && (want > 1 || m.now.speed_class < 3 || c.now >= (c.out + leave) / 2);
  if (want > 0 && m.now.speed_class > 0) {
    if (std::fabs(moves) >= 22.5f) {
      judge_speed(kmh, 13.5f, 22.0f);
      if (side_to_run()) return;
    } else if (look_elsewhere && run_to_side((highest_pace(s.runner) - 0.6f) * 0.5f)) {
      return;
    }
  }
  const auto start_again = [&] {
    m.now.speed_class = -1, m.now.speed = 0.0f;
    start_moving(false);
  };
  if (early && may_start()) {
    if (!look_elsewhere && std::fabs(turn_between(facing, to_target)) < 67.5f && std::fabs(turn_between(running, to_target)) < 45.0f) {
      int32_t foot = last_foot();
      if (s.animation.info.steps.of(p.clip).empty()) {
        const float left = from_body(s.left_foot).z, right = from_body(s.right_foot).z;
        if (!(left >= 0.0f || right <= left)) foot = 2;
      }
      start_run(foot, false);
      m.pace = 0.3f;
      return;
    }
    if (m.time < limit && size >= 22.5f) return;
    return start_again();
  }
  if (m.time < limit) return;
  if (may_start()) return start_again();
  if (looks_away()) return turn_on_the_spot();
  if (c.now >= c.out) stand_again(0.2f, 0.2f), end_spin();
}

// Steps in one direction, at the speed he has.
void MoveRules::walk_in_direction(int32_t index, int32_t walk_style) {
  const int32_t speed = limited(m.now.speed_class, 0, 2);
  const float v = limited(m.now.speed, 5.0f, 16.0f);
  const int32_t row = kWalkRows[static_cast<size_t>(speed)][static_cast<size_t>(walk_style)];
  const anim::Choice clip = choice(row == 1326 ? 1328 : row, kDirectionColumn[static_cast<size_t>(index)]);
  m.foot = kWalkFoot[static_cast<size_t>(index)];
  m.now = {m.now.exact, v, walk_style, speed, index};
  m.before = {m.before.exact, v, m.before.style, speed, index};
  start(clip, 0, 0.13333334f, start_playback_speed(s.runner.body), entry_seconds(clip.clip));
  m.time = m.limit = 0.0f;
  enter(MoveState::walking);
  end_spin();
}

void MoveRules::stopping_walk() {
  const ClipPhases c = clip_phases();
  const float moves = math::direction_degrees(last_step()), kmh = last_kmh(), size = std::fabs(turn);
  m.pace = m.pace - 0.05f;
  if (!look_elsewhere && (order.quick_start || order.quick_start_2 || order.quick_start_3) && m.now.speed_class < 3 && kmh < 16.0f && may_start()) return start_moving(false);
  if (c.now < frames(6.0f) && want > 0 && m.now.speed_class > 0 && side_to_run()) return;
  const float bent = std::fabs(turn_between(moves, to_target));
  if (!(m.time < m.limit * math::ramp_up(bent, 67.5f, 135.0f) || bent >= 135.0f)) {
    const float share = bent >= 22.5f ? 0.5f : 0.8f;
    if ((m.limit * share > m.time || (look_elsewhere && std::fabs(look_side) > 67.5f)) && (want == 1 || want == 2) && m.now.speed_class > 0) {
      if (std::fabs(turn_between(facing, moves)) >= 22.5f) {
        if (side_to_run()) return;
      } else if (look_elsewhere) {
        if (run_to_side((highest_pace(s.runner) - 0.6f) * 0.5f)) return;
      } else if (turns_sharply()) {
        return turn_run();
      }
    }
    if (may_start() && !must_turn(false)) {
      if (!look_elsewhere && std::fabs(turn_between(p.facing, to_target)) < 67.5f && std::fabs(turn_between(p.facing, moves)) < 67.5f) {
        run_on(5.0f, 11.0f);
        result.facing = math::wrapped_degrees(m.fade > m.clip_time ? facing + m.drift : facing);
        return;
      }
      if (m.now.speed_class < 2 || m.time >= share * m.limit) {
        if (m.time >= m.limit * 0.3f) m.now.speed_class = 0, m.now.speed = 5.0f;
        return start_moving(false);
      }
    }
  }
  if (m.fade > m.clip_time) result.facing = math::wrapped_degrees(facing + m.drift);
  const float late = (want == -1 ? 0.0f : math::ramp_up(size, 67.5f, 135.0f)) * 0.2f + (m.now.speed_class == 2 ? 0.8f : 0.7f);
  if (!(m.time > late * m.limit && m.clip_time > late * m.fade)) return;
  if (may_start()) {
    m.now.speed_class = -1, m.now.speed = 0.0f;
    return start_moving(false);
  }
  if (looks_away()) return turn_on_the_spot();
  if (c.now >= c.out) stand_again(0.2f, 0.2f), end_spin();
}

// The clip of a turn goes over into a sharper or a faster one.
void MoveRules::turn_goes_over(anim::Choice clip, int32_t frame, int32_t speed_class, float speed, float fade) {
  start(clip, 0, fade, 1.0f, static_cast<float>(frame) / rate());
  m.before.speed_class = m.now.speed_class, m.before.speed = m.now.speed;
  m.now = {m.now.exact, speed, style, speed_class, turn_index};
  m.goal = to_target;
  end_spin();
}

void MoveRules::sharp_turn() {
  ClipPhases c = clip_phases();
  c.to = std::min(c.to, c.out);
  // Two of the clips are played to their end, unless he runs on anyway or the ball has gone for a while.
  const bool held = (p.clip == 3017 || p.clip == 3093) && !s.runs_on && !(order.kind == 5 && static_cast<uint32_t>(s.match.frame - s.match.touch_frame) > static_cast<uint32_t>(frames(12.0f)));
  if (c.now >= c.from && c.now <= (c.to + c.from) / 2) spin_to_goal(c, 22.5f);

  const float bent = std::fabs(turn_between(m.goal, to_target)), look = std::fabs(turn_between(m.goal, to_look)), look_from_facing = std::fabs(turn_between(facing, to_look));
  const float size = std::fabs(turn), ahead = std::fabs(target_side);
  const bool swings = one_of(p.clip, {2247, 2251, 2895, 3045, 3047, 3049, 3080, 3087}), late = turns_late(p.clip);
  bool looks_back = look >= 90.0f && look + 22.5f >= look_from_facing && look_elsewhere;
  if (looks_back && swings && bent < 22.5f) looks_back = c.now >= c.second;
  if (order.kind != 17 && (s.action != 74 || order.kind != 114) && !held && !late &&
      ((c.now <= c.from + 1 && c.now < frames(6.0f)) || static_cast<float>(c.first) * 0.1f > static_cast<float>(c.now))) {
    const float kmh = kmh_from(math::turned(last_step(), math::wrapped_degrees(-1.0f * math::wrapped_degrees(p.facing))).z, rate());
    if (bent >= 56.25f || looks_back || (size < 11.25f && ahead < 11.25f)) return run_on_at(kmh, 5.0f, 11.0f);
    if (ahead > 90.0f && m.now.speed_class < 3 && want == 3) {
      if (bent < 11.25f) {
        if (p.clip == 3015) return turn_goes_over({3048, p.mirrored}, c.now + 1, 3, 28.0f);
        if (p.clip == 3024) return turn_goes_over({3050, p.mirrored}, c.now + 1, 3, 28.0f);
        if (p.clip == 3025) return turn_goes_over({3051, p.mirrored}, c.now + 1, 3, 28.0f);
      }
      judge_speed(kmh, 5.0f, 11.0f);
      return turn_run();
    }
    if (p.clip == 3083 && bent > 22.5f && size > 135.0f && ahead > 135.0f) return turn_goes_over({size > 157.5f && ahead > 157.5f ? 3100 : 3088, p.mirrored}, c.now + 1, 2, 16.0f);
  }
  float kmh = last_kmh();
  const float drifts = std::fabs(turn_between(facing, running));
  if (c.now < c.first) {
    if (p.clip != 3050 || want != -1 || !(drifts > 45.0f)) return;
    judge_below(kmh, 14.75f, 19.0f);
    return stop_in_steps();
  }
  if (held && c.now < c.third) return;
  if ((s.action == 74 || order.kind == 114) && late && c.now < c.out) return;
  const bool sideways = m.before.speed_class < 1 && keeper_style() && !swings;
  const float straight_enough = p.clip == 3100 && c.now < c.to ? 22.5f : 45.0f;
  const bool along = c.now >= c.to || drifts < straight_enough;
  if (want == -1 && !held) {
    if (!along || m.now.speed_class < 1) return stop_in_steps();
    m.now.speed_class = 3, m.now.speed = 28.0f;
    return stop_at_speed(kmh);
  }
  float widest = (p.clip == 3048 && ahead < 45.0f ? 67.5f : 45.0f) + math::ramp_up(route_distance, 2.0f, 4.0f) * 22.5f;
  if (p.clip == 3098 && c.now < c.second) widest = 45.0f;
  if (!held && (bent >= widest || looks_back || (look_from_facing > 45.0f && look_elsewhere && c.now >= c.to && c.now >= c.second))) {
    if (sideways) return stop_in_steps();
    if (!along) {
      judge_speed(kmh, 5.0f, 11.0f);
      if (!side_to_run()) stop_in_steps();
      return;
    }
    if (p.clip == 3140 && kmh < 8.0f && c.now < c.second) kmh = 8.0f;
    if (look_elsewhere || (route_distance < 3.0f && size < 112.5f) || route_distance < 1.0f) {
      m.pace = kmh < 5.0f ? 0.15f : kmh < 11.0f ? 0.3f : 0.6f;
      if (run_to_side((highest_pace(s.runner) - 0.6f) * 0.5f)) return;
    } else if (kmh < 8.0f) {
      m.now.speed_class = 0, m.now.speed = 5.0f;
      return start_moving(false);
    }
    return run_on_at(kmh, 5.0f, 11.0f);
  }
  if (m.now.speed_class < 1 && m.before.speed_class < 1 && ((want > 1 && !keeper_style()) || want > 2) && !held) return start_moving(false);

  int32_t from = (c.to + c.from) / 2;
  if (p.clip == 3138) from = c.first;
  else if (one_of(p.clip, {2890, 3013, 3014, 3015, 3044, 3045, 3046, 3047, 3048, 3049, 3067, 3068, 3069, 3083, 3085, 3087, 3088, 3089, 3090, 3091, 3092, 3094, 3113, 3116, 3140})) {
    from = same_side(c.angle, target_side) ? c.to : 75 * c.to / 100;
  }
  if (c.now >= c.to || (c.now >= from && bent > 11.25f && drifts < 22.5f)) {
    end_spin();
    if (std::fabs(turn_between(p.facing, to_target)) < 90.0f) {
      float most = 90.0f;
      if (late && c.now < c.to) most = 22.5f;
      else if (m.now.speed_class < 3 || m.before.speed_class < 3) most = 180.0f;
      else if (kmh < 19.0f && m.now.speed_class == 3 && m.before.speed_class == 3) most = c.now >= c.to ? 135.0f : kmh < 13.5f ? 225.0f : 180.0f;
      if (c.now < c.second && !same_side(c.angle, target_side)) most = most * 0.25f;
      face_target(most);
      if (c.now >= c.to) m.goal = *result.facing;
    }
  }
  bool early = false;
  if (!held) {
    if (m.now.speed_class < 3 && want == 3 && p.clip == 3015 && bent < 56.25f && c.now < c.second) return turn_goes_over({3048, p.mirrored}, c.now, 3, 28.0f);
    if (drifts < straight_enough) {
      const bool long_turn = p.clip == 3138 || p.clip == 3140;
      if (want < m.now.speed_class) early = c.now >= (long_turn ? 9 * c.to / 10 : 4 * c.to / 5) || c.now >= (long_turn ? c.third : c.second);
      else if (p.clip == 3015 && want > 1 && c.now >= c.second) early = true;
      else if (want > m.now.speed_class && !late) {
        early = size < (m.now.speed_class > 1 ? 39.375f : 45.0f) || bent > (p.clip == 3083 ? 45.0f : 67.5f) || (want == 3 && (p.clip == 3013 || (p.clip == 3098 && c.now >= c.second)));
      }
    } else if (m.now.speed_class < 3 && want == 3 && c.now >= c.second) {
      judge_speed(kmh, 5.0f, 11.0f);
      if (side_to_run()) return;
    }
  }
  if (c.now < c.out && !early) return;
  const float top = highest_pace(s.runner);
  if (early) take_pace(kmh < 8.0f ? 0.15f : kmh < 13.5f && (m.now.speed_class < 2 || c.now < c.second) ? 0.3f : kmh > 22.0f ? top * 0.95f : 0.6f);
  start_run(last_foot(), false);
  if (m.now.speed_class == 0 || m.now.speed_class == 1) {
    m.pace = 0.3f;
  } else if (m.now.speed_class == 2 || recent_kmh() < 16.0f || want < 3) {
    m.pace = 0.6f;
  } else {
    m.pace = top * 0.95f;
    if (m.now.speed_class == 3 && recent_kmh() < 26.0f) m.pace = limited(recent_kmh() > 20.0f ? pace_towards_top(recent_kmh(), top) : 0.6f, 0.0f, top);
  }
}

void MoveRules::walk_to_run() {
  ClipPhases c = clip_phases();
  m.pace = 0.3f;
  const bool turns = c.angle != 0.0f;
  if (!turns) c.from = 0, c.to = frames(10.0f);
  c.to = std::min(c.to, c.out);
  if (c.now >= c.from && c.now <= (c.to + c.from) / 2) {
    spin_to_goal(c, 22.5f, !look_elsewhere || std::fabs(turn_between(to_target, to_look)) < 45.0f ? 78.75f : 0.0f, 67.5f, 33.25f);
  }
  const float kmh = last_kmh(), size = std::fabs(turn);
  if (order.kind != 17 && c.now < frames(6.0f) && want > -1 && look_elsewhere) {
    const float look = std::fabs(turn_between(facing, to_look)), look_from_goal = std::fabs(turn_between(m.goal, to_look));
    if ((look_from_goal > look || look < 22.5f) && (std::fabs(turn_between(m.goal, to_target)) > 33.75f || look_from_goal > 78.75f)) {
      judge_speed(kmh, size > 67.5f ? 8.0f : 5.0f, size > 67.5f ? 13.5f : 11.0f);
      return walk_in_direction(m.before.direction, style <= 1 ? 2 : style == 4 ? 5 : style);
    }
  }
  const Gait was = m.now;
  const float bend = turn_between(m.goal, to_target), bent = std::fabs(bend);
  if ((was.speed_class == 1 || was.speed_class == 2) && want > 2 && !look_elsewhere && bent < 45.0f && s.action != 74 && !order.quick_start_3 && start_faster()) return;
  if (p.clip == 3734 && kmh < 5.0f && want > 1) return start_moving(false);
  const auto start_slowly = [&] {
    m.now.speed_class = 0, m.now.speed = 5.0f;
    start_moving(false);
  };
  if (want != -1 && c.now < frames(6.0f) && bent > 67.5f) {
    if (kmh < 2.5f) return start_moving(false);
    judge_speed(kmh, 8.0f);
    if (side_to_run()) return;
    m.now.speed_class = was.speed_class, m.now.speed = was.speed;
  }
  const float widest = !look_elsewhere && m.now.speed_class > 0 ? math::ramp_up(target_distance, 2.0f, 4.0f) * 33.75f + 67.5f : 67.5f;
  const float drifts = std::fabs(turn_between(facing, running));
  if (want == -1 && (look_elsewhere || bent > widest)) {
    if ((c.now >= c.to || drifts < 45.0f) && kmh >= 5.0f) {
      m.now.speed_class = 3, m.now.speed = 28.0f;
      return stop_at_speed(kmh);
    }
    judge_speed(kmh, 5.0f, 11.0f);
    return stop_in_steps();
  }
  if (want != -1 && bent > widest && (c.now < frames(6.0f) || c.now >= c.first)) {
    const bool late = c.now >= c.first;
    if (!look_elsewhere && (m.now.speed_class < 1 || (kmh < 5.0f && c.now < c.second))) return start_moving(false);
    if (late && drifts < 33.75f && want > 0 && m.now.speed_class > 0) {
      const float top = highest_pace(s.runner);
      if (look_elsewhere) {
        take_pace(kmh < (m.now.speed_class > 2 ? 5.0f : 8.0f) ? 0.15f : kmh < 13.5f ? 0.3f : kmh > 22.0f ? top : 0.6f);
        if (run_to_side((top - 0.6f) * 0.5f)) return;
        if (m.now.speed_class == 0) return start_moving(false);
      } else if (turns_sharply()) {
        take_pace(kmh < 8.0f ? 0.15f : kmh < 13.5f ? 0.3f : kmh > 22.0f ? top * 0.95f : 0.6f);
        return turn_run();
      }
    }
    if (m.now.speed_class > 0) {
      const float slow = late ? 8.0f : 5.0f;
      const bool may_restart = !look_elsewhere || std::fabs(look_side) < 90.0f;
      if (kmh < slow && may_restart) return start_slowly();
      m.now.speed_class = 3, m.now.speed = 28.0f;
      judge_below(kmh, 16.0f, 22.0f);
      if (side_to_run()) return;
      if (kmh < slow + 1.0f && may_restart) return start_slowly();
    }
    if (std::fabs(look_side) < 67.5f || bent > 90.0f) return stop_steps();
  }
  if ((c.now >= c.to && (turns || c.now >= c.first)) || (c.now >= (c.from + c.to) / 2 && bent > 11.25f && std::fabs(turn_between(running, to_target)) < 22.5f) ||
      (static_cast<float>(c.now) >= static_cast<float>(c.to) * 0.8f && bent > 11.25f && turns && !same_side(bend, c.angle))) {
    end_spin();
    if (std::fabs(turn_between(p.facing, to_target)) < 90.0f) {
      float most = m.now.speed_class == 3 ? 135.0f : 180.0f;
      if ((c.now < c.to && turns && !same_side(bend, c.angle)) || (p.clip == 3165 && c.now < c.first)) most = 90.0f;
      face_target(most);
      if (c.now >= c.to) m.goal = *result.facing;
    }
  }
  m.now.speed_class = was.speed_class, m.now.speed = was.speed;
  if (c.now >= c.first && m.now.speed_class < 3 && want == 3 && p.clip == 46 && bent < 45.0f && c.now < c.second) return turn_goes_over({59, !p.mirrored}, c.now + 1, 3, 28.0f);

  bool early = false;
  const bool may_leave = !turns_in_steps(p.clip) || c.now >= c.second;
  if ((c.now >= c.to || drifts < 33.75f) && c.now >= c.first) {
    if ((look_elsewhere && std::fabs(look_side) > 45.0f) || (want == 0 && m.now.speed_class != 0) || (size > 56.25f && bent > 56.25f)) {
      early = true;
    } else if (want > 2 && m.now.speed_class < 3 && may_leave) {
      const float ahead = kmh_from(math::turned(last_step(), math::wrapped_degrees(-1.0f * math::wrapped_degrees(p.facing))).z, rate());
      early = (p.clip != 3201 || bent > 45.0f || c.now >= c.to) && ahead > 2.5f;
    } else {
      early = (want < 2 && m.now.speed_class > 1) || (want < 3 && m.now.speed_class > 2);
    }
  } else if ((m.now.speed_class == 1 || m.now.speed_class == 2) && want > 2 && !look_elsewhere && bent < 45.0f && c.now >= c.first && drifts > 45.0f && p.clip != 2866 && p.clip != 3176 && may_leave) {
    m.now.speed_class = 3, m.now.speed = 28.0f;
    judge_below(kmh, 16.0f, 22.0f);
    if (side_to_run()) return;
  }
  if (m.now.speed_class >= 1 && want == 3 && bent < 45.0f && c.now >= c.out && kmh < 22.0f) {
    m.now.speed_class = 2, m.now.speed = 16.0f;
    if (speed_up()) return;
  }
  if (c.now < c.out) {
    if (!early) return;
    const bool sprints = m.now.speed_class == 3 && c.now >= c.second;
    if (kmh < 5.0f && m.now.speed_class != 2 && m.now.speed_class != 3) m.now.speed_class = 0, m.now.speed = 5.0f;
    else if (kmh < 11.0f && !sprints && !(turns_in_steps(p.clip) && c.now >= c.second)) m.now.speed_class = 1, m.now.speed = 11.0f;
    else if (kmh < 22.0f && !sprints) m.now.speed_class = 2, m.now.speed = 16.0f;
    else m.now.speed_class = 3, m.now.speed = 28.0f;
  }
  start_run(last_foot(), false);
  m.now.style = style;
  if (m.now.speed_class == 3 && recent_kmh() < 26.0f) {
    const float top = highest_pace(s.runner);
    m.pace = limited(recent_kmh() > 20.0f ? pace_towards_top(recent_kmh(), top) : 0.6f, 0.0f, top);
  }
}

// Moving sideways or backwards the body turns to where the target lies in that direction from it.
void MoveRules::spin_sideways(const ClipPhases& c) {
  if (p.spins || c.now < c.from || c.now >= (c.from + 2 * c.to) / 3) return;
  const float beside = kDirectionAngle[static_cast<size_t>(m.now.direction)], wanted = to_target - beside;
  const int32_t left = static_cast<int32_t>(static_cast<float>(c.to - c.now) / c.play + 0.5f);
  float to = m.turn_rest;
  if (std::fabs(turn_between(to, wanted)) < 90.0f) to = turned_towards(to, wanted, 22.5f);
  if (to > 360.0f) to = std::fmod(to, 360.0f);
  const float side = turn_between(facing, to);
  if (!(std::fabs(side) / static_cast<float>(left) < 45.0f)) return;
  result.spin = MoveResult::Spin{to, left, std::fabs(c.angle) > 90.0f && !same_side(c.angle, side) && std::fabs(side) > 22.5f};
  m.goal = math::wrapped_degrees(to + beside);
}

// The same without a turn in the clip: faster when he would lose the look point.
void MoveRules::face_beside() {
  end_spin();
  const float to = math::wrapped_degrees(m.now.direction == 7 ? to_target + 90.0f : m.now.direction == 2 ? to_target - 90.0f : to_target - 180.0f);
  const float most = (math::ramp_up(std::fabs(turn_between(to_look, to)), 22.5f, 45.0f) * 90.0f + 90.0f) / rate();
  result.facing = math::wrapped_degrees(limited(turn_between(p.facing, to), -most, most) + p.facing);
}

// Whether he may leave sideways steps before the clip's end.
bool MoveRules::leaves_sideways(bool turned) const {
  if (!look_elsewhere && want == 3) return true;
  if (want < 1 && std::fabs(turn_between(m.goal, running)) < 22.5f) return true;
  return turned && (look_elsewhere ? std::fabs(look_side) > 45.0f : std::fabs(target_side) > 90.0f);
}

// The speed of the steps he goes on in, from what is asked.
std::pair<int32_t, float> MoveRules::steps_asked(bool slowly) const {
  const bool fast = m.now.speed_class >= 2;
  const int32_t kmh = static_cast<int32_t>(slowly ? 11.0f : want_kmh);
  return {std::max(slowly ? 1 : std::min(want, 2), fast ? 1 : 0), static_cast<float>(kmh > 16 ? 16 : std::max(kmh, fast ? 11 : 5))};
}

void MoveRules::steps_on(float way, std::pair<int32_t, float> speed, float fade, std::initializer_list<int32_t> same_foot) {
  const int32_t index = direction_index(way), column = kDirectionColumn[static_cast<size_t>(index)], as = style <= 1 ? 2 : style == 4 ? 5 : style;
  int32_t row = kWalkRows[static_cast<size_t>(speed.first)][static_cast<size_t>(as)];
  if (straight_back(column) && row == 1338) row = random.chance(50) ? 1339 : 1338;
  else if (straight_back(column) && row == 1346) row = random.chance(20) ? 1347 : 1346;
  else if (row == 1326) row = 1328;
  const anim::Choice clip = choice(row, column);
  m.foot = kWalkFoot[static_cast<size_t>(index)];
  m.before = {m.before.exact, m.now.speed, m.before.style, m.now.speed_class, m.now.direction};
  m.now = {m.now.exact, speed.second, as, speed.first, index};
  start(clip, 0, fade, start_playback_speed(s.runner.body), one_of(column, same_foot) ? same_foot_seconds(clip) : entry_seconds(clip.clip));
  m.time = m.limit = 0.0f;
  enter(MoveState::walking);
}

void MoveRules::run_to_side_steps() {
  ClipPhases c = clip_phases();
  c.out = std::max(c.out, c.last);
  const bool turns = c.angle != 0.0f;
  if (!turns) c.from = 0, c.to = frames(10.0f);
  c.to = std::min(c.to, c.out);
  if (p.clip == 2897) c.out = c.to;
  else if (p.clip == 2873) c.out = c.second;
  pace_towards(!order.exact && want == 0 && keeper_style() ? 0.0f : pace_for(order.exact, want, want_kmh));
  spin_sideways(c);

  const float top = highest_pace(s.runner), way = turn_between(facing, running), drifts = std::fabs(way);
  float kmh = last_kmh();
  if (c.now < frames(6.0f) && drifts < 22.5f && order.kind != 17 && !look_elsewhere && want > 2) {
    take_pace(kmh < 8.0f ? 0.15f : kmh < 13.5f ? 0.3f : kmh > 22.0f ? top * 0.95f : 0.6f);
    start_run(last_foot(), false);
    m.now.style = style;
    return;
  }
  const float bent = std::fabs(turn_between(m.goal, to_target)), size = std::fabs(turn), look = std::fabs(look_side);
  float widest = 45.0f;
  if (!look_elsewhere && m.now.speed_class > 0) widest = math::ramp_up(target_distance, 2.0f, 4.0f) * 22.5f + 45.0f;
  else if (look_elsewhere && look > 112.5f && c.now < c.to) widest = 67.5f;
  const bool along = drifts < (p.clip == 3030 ? 40.0f : 45.0f);
  if (s.action != 74) {
    if (want == -1) return !along || kmh < 8.0f ? stop_in_steps() : (m.now.speed_class = 3, m.now.speed = 28.0f, stop_at_speed(kmh));
    const bool stays = (bent <= widest && (look_elsewhere || c.now < c.first)) || (c.now >= frames(6.0f) && c.now < c.first);
    if (!stays && m.now.speed_class <= -1) {
      if (look < 67.5f) return stop_steps();
    } else if (!stays) {
      const auto start_slowly = [&] {
        m.now.speed_class = 0, m.now.speed = 5.0f;
        start_moving(false);
      };
      float slow = 4.0f;
      if (p.clip == 2892 || p.clip == 3075) {
        if (c.now >= c.first && kmh < 4.0f && (p.clip == 3075 || size < 90.0f)) kmh = 5.0f;
      } else if ((p.clip == 3023 && c.now >= c.first && drifts > 135.0f) || (p.clip == 3030 && c.now > (c.first + c.second) / 2) || (p.clip == 3074 && c.now > c.first)) {
        slow = 1.0f;
      }
      if (look > 90.0f && target_distance < 0.3f) {
        judge_speed(kmh, 8.0f);
        return stop_steps();
      }
      if (kmh < slow) return start_slowly();
      judge_speed(kmh, 5.0f, 11.0f);
      if (along) {
        if (look_elsewhere && std::fabs(turn_between(to_look, to_target)) > 50.625f) {
          if (!run_to_side((top - 0.6f) * 0.5f)) stop_run();
          return;
        }
        if (m.now.speed_class < 2 && want == 3 && bent > 45.0f && kmh < 22.0f && c.now >= c.first) {
          m.now.speed_class = 1, m.now.speed = 11.0f;
          m.pace = limited(kmh / 28.0f, 0.15f, 0.7f);
          if (speed_up()) return;
        }
        return turn_run();
      }
      if (side_to_run()) return;
      if (kmh < slow + 3.0f && size > 90.0f) return start_slowly();
      end_spin();
      return steps_on(way_beside(way, c.now >= c.to), steps_asked(want > 1 && kmh < 11.0f), 0.16666667f, {0, 4, 13, 17});
    }
  }
  if (c.now >= c.to && (turns || c.now >= c.first)) face_beside();
  if (c.now < c.out && !(c.now >= c.first && leaves_sideways(c.now >= c.to))) return;
  end_spin();
  const float to = way_beside(way, c.now >= c.to);
  const bool feet_ahead = from_body(s.left_foot).z > 0.2f && from_body(s.right_foot).z > 0.2f;
  steps_on(to, steps_asked(want > 1 && kmh < 11.0f), style == 3 && one_of(direction_index(to), {2, 7}) && feet_ahead ? 0.3f : 0.16666667f, {});
}

// The direction of the steps after the turn: the one they had when he still moves that way, roughly.
float MoveRules::way_beside(float way, bool turned) const {
  const float size = std::fabs(way);
  const bool back = m.now.direction == 9 || m.now.direction == 4, beside = m.now.direction == 7 || m.now.direction == 2;
  if (!turned || !((back && size > 135.0f) || (beside && size > 45.0f && size < 135.0f))) return way;
  return turn_between(facing, facing + kDirectionAngle[static_cast<size_t>(m.now.direction)]);
}

void MoveRules::other_side_steps() {
  ClipPhases c = clip_phases();
  if (c.angle == 0.0f) c.from = 0, c.to = frames(10.0f);
  c.to = std::min(c.to, c.out);
  spin_sideways(c);

  const float bent = std::fabs(turn_between(m.goal, to_target)), way = turn_between(facing, running), kmh = last_kmh(), size = std::fabs(turn);
  if (order.kind != 17 && c.now < frames(6.0f)) {
    if (want == -1) return stop_in_steps();
    if (bent >= 56.25f) {
      judge_speed(kmh, 8.0f);
      if (!side_to_run()) stop_in_steps();
      return;
    }
    if (bent < 11.25f && m.now.speed_class < 3 && want == 3 && one_of(p.clip, {53, 57, 3153})) {
      if (p.clip == 53) turn_goes_over({63, !p.mirrored}, c.now + 1, 3, 28.0f, 0.1f);
      else turn_goes_over({p.clip == 57 ? 78 : 3181, p.mirrored}, c.now + 1, 3, 28.0f, 0.2f);
      return enter(MoveState::walk_to_run);
    }
  }
  if (c.now < c.first) return;
  const float widest = !look_elsewhere && m.now.speed_class > 0 ? math::ramp_up(target_distance, 2.0f, 4.0f) * 22.5f + 45.0f : 45.0f;
  if (s.action != 74 && ((want == -1 && look_elsewhere) || bent > widest)) {
    if (want != -1 && !look_elsewhere && m.now.speed_class < 1) return start_moving(false);
    if (want != -1 && m.now.speed_class > 0) {
      bool slow = (p.clip != 77 && kmh < 2.5f) || (size > 135.0f && kmh < 8.0f);
      if (!slow) {
        judge_speed(kmh, 8.0f);
        if (side_to_run()) return;
        slow = kmh < 5.5f;
      }
      if (slow) {
        m.now.speed_class = 0, m.now.speed = 5.0f;
        return start_moving(false);
      }
    }
    if (std::fabs(look_side) < 67.5f) return stop_in_steps();
  }
  if (c.now >= c.to) face_beside();
  if (c.now < c.out && !leaves_sideways(c.now >= c.to) && !(size > 45.0f && bent > 45.0f)) return;
  end_spin();
  const bool straight_back_on = c.now >= c.to && (m.now.direction == 9 || m.now.direction == 4) && std::fabs(way) > 135.0f;
  const float to = straight_back_on ? kDirectionAngle[static_cast<size_t>(m.now.direction)] : way_beside(way, c.now >= c.to);
  std::pair<int32_t, float> speed = steps_asked(false);
  if (std::fabs(turn_between(running, to_target)) > 45.0f) {
    speed = kmh < 8.0f ? std::pair{0, 5.0f} : kmh < 13.5f ? std::pair{1, 11.0f} : std::pair{2, 16.0f};
  } else if (kmh < 8.0f && speed.first > 1) {
    speed = {1, 11.0f};
  }
  steps_on(to, speed, 0.16666667f, {0, 17});
}

}  // namespace pes::match
